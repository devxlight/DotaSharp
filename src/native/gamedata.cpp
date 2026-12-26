#define NOMINMAX
#include <windows.h>
#include "gamedata.h"
#include <algorithm>
#include <charconv>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <sstream>
#include <vector>

namespace gamedata
{
bool ReadMemory(Address address, void *out, std::size_t bytes)
{
    SIZE_T copied = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void *>(address),
                             out, bytes, &copied) && copied == bytes;
}

bool Inspect(Address base, const Reader &read, Module &module)
{
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    if (!base || !read(base, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE ||
        dos.e_lfanew < static_cast<LONG>(sizeof(dos)) || dos.e_lfanew > 1024 * 1024 ||
        !read(base + dos.e_lfanew, &nt, sizeof(nt)) || nt.Signature != IMAGE_NT_SIGNATURE ||
        nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
        nt.FileHeader.SizeOfOptionalHeader != sizeof(IMAGE_OPTIONAL_HEADER64) ||
        nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC)
        return false;

    const auto count = nt.FileHeader.NumberOfSections;
    const auto headers = nt.OptionalHeader.SizeOfHeaders;
    const auto start = dos.e_lfanew + sizeof(nt);
    Module image{base, nt.FileHeader.TimeDateStamp, nt.OptionalHeader.SizeOfImage};
    if (!count || count > 96 || start + count * sizeof(IMAGE_SECTION_HEADER) > headers ||
        headers >= image.size || base + image.size < base) return false;

    Address end = headers;
    for (unsigned i = 0; i < count; ++i)
    {
        IMAGE_SECTION_HEADER s{};
        if (!read(base + start + i * sizeof(s), &s, sizeof(s))) return false;
        Section range{s.VirtualAddress, s.Misc.VirtualSize};
        if (range.rva < end || !range.size || range.rva >= image.size ||
            range.size > image.size - range.rva) return false;
        end = Address(range.rva) + range.size;
        const auto flags = s.Characteristics;
        const bool readable = (flags & IMAGE_SCN_MEM_READ) != 0;
        const bool executable = (flags & IMAGE_SCN_MEM_EXECUTE) != 0;
        const bool writable = (flags & IMAGE_SCN_MEM_WRITE) != 0;
        char name[9]{};
        std::memcpy(name, s.Name, sizeof(s.Name));
        if (std::strcmp(name, ".text") == 0)
        {
            if (image.code.size || !readable || !executable || !(flags & IMAGE_SCN_CNT_CODE))
                return false;
            image.code = range;
        }
        else if (std::strcmp(name, ".data") == 0 && readable && writable && !executable)
        {
            if (image.data.size) return false;
            image.data = range;
        }
        else if (std::strcmp(name, ".rdata") == 0 && readable && !writable && !executable)
        {
            if (image.constants.size) return false;
            image.constants = range;
        }
    }
    if (!image.code.size) return false;
    module = image;
    return true;
}

namespace
{
constexpr std::size_t MaxFile = 64 * 1024;
using Words = std::vector<std::string>;
using Records = std::map<std::string, Words>;
constexpr const char *numbers[] = {"frame_slot", "frame_rva", "globals_rva", "default_rva",
                                   "curtime", "tickcount", "interval"};
constexpr const char *signatures[] = {"GameFrame", "GlobalsAccess", "SetGlobals"};

Result Pending(const char *error = "")
{
    Result result;
    result.error = error;
    result.eventError = error;
    result.entityError = error;
    result.schemaError = error;
    result.wearableError = error;
    result.mapNameError = error;
    for (auto name : numbers) result.entries.try_emplace(name);
    for (auto name : signatures) result.entries.try_emplace(name);
    return result;
}

bool Hex(std::string_view word, std::uint32_t &out, bool byte = false)
{
    if (!byte)
    {
        if (!word.starts_with("0x")) return false;
        word.remove_prefix(2);
    }
    if (word.empty() || word.size() > 8 || (byte && word.size() != 2)) return false;
    auto end = word.data() + word.size();
    auto result = std::from_chars(word.data(), end, out, 16);
    return result.ec == std::errc{} && result.ptr == end;
}

bool Identifier(const std::string &name)
{
    return !name.empty() && name.size() <= 48 &&
           name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") == std::string::npos;
}

enum class Group { Timers, Events, Map, Entities, Schema, Wearables };

// Only the selected profile contributes entries. A duplicate key never overrides.
std::string Select(std::string_view text, const Module &engine, const Module &server,
                   Records &records, Result &out, Group group = Group::Timers)
{
    if (text.empty() || text.size() > MaxFile) return "empty or oversized game data";

    std::istringstream input{std::string(text)};
    bool version = false, profile = false, active = false, matched = false;
    for (std::string line; std::getline(input, line);)
    {
        std::istringstream row(line);
        Words w;
        for (std::string token; row >> token;) w.push_back(token);
        if (w.empty()) continue;
        const auto owner = w[0].starts_with("wearable_") ? Group::Wearables :
                           w[0].starts_with("schema_") ? Group::Schema :
                           w[0].starts_with("entity_") ? Group::Entities :
                           w[0].starts_with("event_") ? Group::Events :
                           w[0].starts_with("map_") ? Group::Map : Group::Timers;
        if (version && profile && w[0] != "build" && owner != group) continue;
        for (unsigned char c : line)
            if ((c < 32 && c != '\t' && c != '\r') || c > 126) return "non-ASCII game data";
        if (w.front()[0] == '#') continue;
        if (!version)
        {
            if (w != Words{"dotasharp", "1"}) return "invalid game data version";
            version = true;
            continue;
        }
        if (w[0] == "build")
        {
            std::uint32_t et, es, st, ss;
            if (w.size() != 8 || !Identifier(w[1]) || w[2] != "engine2.dll" || w[5] != "server.dll" ||
                !Hex(w[3], et) || !Hex(w[4], es) || !Hex(w[6], st) || !Hex(w[7], ss))
                return "malformed game data build key";
            profile = true;
            active = w[1] == "win64" && et == engine.stamp && es == engine.size &&
                     st == server.stamp && ss == server.size;
            if (active && matched) return "ambiguous game data build key";
            matched |= active;
            continue;
        }
        if (!profile) return "entry outside game data profile";
        if (!active) continue;
        if (group == Group::Map)
        {
            if (w[0] != "map_name" || !records.emplace("map_name", std::move(w)).second)
                return "duplicate or unknown map record";
            continue;
        }
        if (group == Group::Wearables)
        {
            auto key = w.front();
            if (records.size() >= 2 || !records.emplace(key, std::move(w)).second)
                return "duplicate or extra wearable record";
            continue;
        }
        if (group == Group::Schema)
        {
            auto key = w.front();
            if (records.size() >= 3 || !records.emplace(key, std::move(w)).second)
                return "duplicate or extra schema record";
            continue;
        }
        if (group == Group::Entities)
        {
            auto key = w.front();
            if (records.size() >= 8 || !records.emplace(key, std::move(w)).second)
                return "duplicate or extra entity record";
            continue;
        }
        if (group == Group::Events)
        {
            auto key = w.front();
            if (records.size() >= 4 || !records.emplace(key, std::move(w)).second)
                return "duplicate or extra event entry";
            continue;
        }
        const bool signature = w[0] == "signature";
        if (signature && w.size() < 2) return "unnamed signature";
        const std::string name = w[signature ? 1 : 0];
        if (!Identifier(name)) return "invalid game data entry name";
        if (!signature && std::find(std::begin(numbers), std::end(numbers), name) == std::end(numbers))
            return "unknown game data entry " + name;
        if (signature && std::find(std::begin(numbers), std::end(numbers), name) != std::end(numbers))
            return "reserved signature name " + name;
        if (records.size() >= 40) return "too many game data entries";
        auto &entry = out.entries[name];
        entry.independent = signature &&
            std::find(std::begin(signatures), std::end(signatures), name) == std::end(signatures);
        if (!records.emplace(name, std::move(w)).second) entry.error = "duplicate entry";
    }
    if (!matched) return "no matching win64 engine2.dll/server.dll build";
    return {};
}

struct Code
{
    const Module &module;
    std::vector<unsigned char> bytes;
    bool attempted = false;

    bool Fetch(const Reader &read)
    {
        if (!attempted)
        {
            attempted = true;
            const auto &s = module.code;
            if (!s.size || s.size > 256 * 1024 * 1024) return false;
            bytes.resize(s.size);
            if (!read(module.base + s.rva, bytes.data(), bytes.size())) bytes.clear();
        }
        return !bytes.empty();
    }
};

void Scan(const Words &words, Code &code, const Reader &read, Entry &entry)
{
    if (words.size() <= 3 || words.size() > 3 + 128)
    {
        entry.error = "invalid signature length";
        return;
    }
    std::vector<int> pattern;
    std::size_t anchor = 0;
    for (std::size_t i = 3; i < words.size(); ++i)
    {
        if (words[i] == "??") pattern.push_back(-1);
        else
        {
            std::uint32_t byte;
            if (!Hex(words[i], byte, true))
            {
                entry.error = "malformed signature byte";
                return;
            }
            anchor = pattern.size();
            pattern.push_back(static_cast<int>(byte));
        }
    }
    if (pattern[anchor] < 0) { entry.error = "all-wildcard signature"; return; }
    if (!code.Fetch(read)) { entry.error = "unreadable code section"; return; }

    const auto &bytes = code.bytes;
    for (std::size_t i = 0; i + pattern.size() <= bytes.size(); ++i)
    {
        if (bytes[i + anchor] != pattern[anchor]) continue;
        std::size_t j = 0;
        while (j < pattern.size() && (pattern[j] < 0 || bytes[i + j] == pattern[j])) ++j;
        if (j != pattern.size()) continue;
        if (entry.address)
        {
            entry.error = "ambiguous signature";
            entry.address = 0;
            return;
        }
        entry.address = code.module.base + code.module.code.rva + i;
    }
    if (!entry.address) entry.error = "signature not found";
}

// The two pointer operands are signed disp32 values ending the instruction.
// The three field operands are nonnegative disp8 values in the same snapshot.
void CheckOperand(const std::string &name, const Words &record, const Records &records,
                  const Code &code, Result &out)
{
    auto &entry = out.entries.at(name);
    const auto &module = code.module;
    const bool pointer = name == "globals_rva" || name == "default_rva";
    const auto *source = name == "default_rva" ? "SetGlobals" : "GlobalsAccess";
    const auto &signature = out.entries.at(source);
    if (!signature.address || !signature.error.empty())
    {
        entry.error = std::string("requires ") + source;
        return;
    }
    const auto &words = records.at(source);
    std::uint32_t operand;
    const unsigned width = pointer ? 4 : 1;
    if (!Hex(record[2], operand) || operand > words.size() || 3 + operand + width > words.size())
    {
        entry.error = "operand outside signature";
        return;
    }
    for (unsigned i = 0; i < width; ++i)
        if (words[3 + operand + i] != "??") { entry.error = "expected wildcard operand"; return; }

    const auto rva = signature.address - module.base + operand;
    const auto *bytes = code.bytes.data() + (rva - module.code.rva);
    if (pointer)
    {
        std::int32_t displacement;
        std::memcpy(&displacement, bytes, sizeof(displacement));
        if (entry.value % sizeof(Address) || !module.data.Contains(entry.value, sizeof(Address)))
            entry.error = "unaligned or outside writable server data";
        else if (static_cast<std::int64_t>(rva) + 4 + displacement != entry.value)
            entry.error = "RIP-relative address mismatch";
        else entry.address = module.base + entry.value;
    }
    else
    {
        entry.field = true;
        if (entry.value > 127 || entry.value % 4) entry.error = "invalid field offset";
        else if (*bytes != entry.value) entry.error = "field displacement mismatch";
    }
}

bool PointsTo(const Reader &read, Address cell, Address expected)
{
    Address value;
    return read(cell, &value, sizeof(value)) && value == expected;
}

bool TableType(const Module &m, Address table, const char *name, const Reader &read)
{
    Address locator;
    std::uint32_t col[6];
    char type[64]{};
    const auto length = std::strlen(name) + 1;
    return read(table - 8, &locator, 8) && locator >= m.base &&
           m.constants.Contains(locator - m.base, sizeof(col)) &&
           read(locator, col, sizeof(col)) && col[0] == 1 && !col[1] && !col[2] &&
           col[5] == locator - m.base && m.data.Contains(col[3], 16 + length) &&
           read(m.base + col[3] + 16, type, length) && !std::strcmp(type, name);
}

std::string ResolveWearables(std::string_view text, const Module &engine, const Module &server, Result &out)
{
    Records records;
    auto error = Select(text, engine, server, records, out, Group::Wearables);
    if (!error.empty()) return error;
    Wearables w;
    const auto &types = records["wearable_types"];
    const auto &vector = records["wearable_vector"];
    if (types.size() != 6 || vector.size() != 3 ||
        !Hex(types[1], w.declared) || !Hex(types[2], w.handle) || !Hex(types[3], w.collection) ||
        !Hex(types[4], w.declaredSize) || !Hex(types[5], w.atomicSize) ||
        !Hex(vector[1], w.manipulator) || !Hex(vector[2], w.grow) ||
        !server.code.Contains(w.manipulator, 0x138) || !server.code.Contains(w.grow, 0x80))
        return "missing or invalid wearable records";
    out.wearables = w;
    return {};
}

std::string ResolveSchema(std::string_view text, const Module &engine, const Module &server, Result &out)
{
    Records records;
    auto error = Select(text, engine, server, records, out, Group::Schema);
    if (!error.empty()) return error;
    Schema s{server};
    auto parse = [&](const char *key, std::initializer_list<std::uint32_t *> fields) {
        const auto &words = records[key];
        if (words.size() != fields.size() + 1) return false;
        size_t i = 1;
        for (auto field : fields)
            if (!Hex(words[i++], *field) || !*field) return false;
        return true;
    };
    if (!parse("schema_module", {&s.stamp, &s.size, &s.factory, &s.system, &s.systemTable,
                                 &s.global, &s.scopeTable, &s.builtinTable}) ||
        !parse("schema_methods", {&s.globalMethod, &s.findScope, &s.ready, &s.findClass,
                                  &s.byId, &s.byName, &s.sizeMethod}) ||
        !parse("schema_binding", {&s.cell, &s.baseEntity, &s.bindingSlot, &s.helper, &s.baseRtti}))
        return "missing or invalid schema records";
    if (s.cell % 8 || s.baseEntity % 8 || s.bindingSlot != 48 ||
        !server.data.Contains(s.cell, 8) || !server.data.Contains(s.baseEntity, 112) ||
        !server.code.Contains(s.helper, 10) || !server.constants.Contains(s.baseRtti, 28))
        return "invalid schema binding";
    out.schema = s;
    return {};
}

std::string ResolveEntities(std::string_view text, const Module &engine, Code &code,
                            const Reader &read, Result &out)
{
    const auto &m = code.module;
    Records records;
    auto error = Select(text, engine, m, records, out, Group::Entities);
    if (!error.empty()) return error;
    const auto &layout = records["entity_layout"];
    using E = Entities;
    constexpr unsigned supported[]{E::listOffset, E::shift, E::mask, E::stride, E::instance,
                                   E::handle, E::backlink, E::designer, E::flags, E::reject};
    if (layout.size() != std::size(supported) + 1) return "missing or invalid entity_layout";
    for (size_t i = 0; i < std::size(supported); ++i)
    {
        std::uint32_t value;
        if (!Hex(layout[i + 1], value) || value != supported[i]) return "unsupported entity_layout";
    }
    const auto &root = records["entity_root"];
    std::uint32_t rva[6];
    if (root.size() != 7) return "missing or invalid entity_root";
    for (int i = 0; i < 6; ++i)
        if (!Hex(root[i + 1], rva[i]) || (i < 5 && rva[i] % 8)) return "invalid entity RVA";
    for (int i = 0; i < 3; ++i)
        if (!m.data.Contains(rva[i], 8)) return "entity cell outside server data";
    if (rva[0] == rva[1] || rva[0] == rva[2] || rva[1] == rva[2] ||
        rva[3] < 8 || !m.constants.Contains(rva[3] - 8, 16) ||
        !m.constants.Contains(rva[4], 24) || !m.code.Contains(rva[5], 1))
        return "invalid entity root layout";
    Entities e{m.base + rva[0], m.base + rva[1], m.base + rva[2], m.base + rva[3]};
    if (!PointsTo(read, e.table - 8, m.base + rva[4]) ||
        !TableType(m, e.table, ".?AVCGameEntitySystem@@", read)) return "entity RTTI mismatch";

    struct Site { const char *name; size_t length; };
    constexpr Site sites[]{{"entity_victim",22}, {"entity_attacker",22}, {"entity_init",43},
                           {"entity_publish",28}, {"entity_helper",86}, {"entity_name",19}};
    Address victimSite = 0;
    for (const auto &[name, length] : sites)
    {
        auto &w = records[name];
        if (w.size() != length + 2 || w[1] != "server.dll")
            return std::string(name) + " missing or invalid";
        w.insert(w.begin(), "signature");
        Entry match;
        Scan(w, code, read, match);
        if (!match.error.empty()) return std::string(name) + " " + match.error;
        const auto start = match.address - m.base;
        const auto *bytes = code.bytes.data() + (start - m.code.rva);
        auto points = [&](unsigned pos, unsigned index) {
            std::int32_t disp;
            std::memcpy(&disp, bytes + pos, sizeof(disp));
            return std::int64_t(start) + pos + 4 + disp == rva[index];
        };
        std::string_view key(name);
        if (key == "entity_victim" || key == "entity_attacker")
        {
            if (victimSite == match.address || std::memcmp(bytes, "\x48\x8B\x0D", 3) ||
                bytes[9] != 0xE8 || !points(3, 0) || !points(10, 5))
                return "entity consumer mismatch";
            victimSite = match.address;
        }
        else if (key == "entity_init" && (!points(18, 1) || !points(25, 0)))
            return "entity initialization mismatch";
        else if (key == "entity_publish" && (bytes[3] != E::listOffset || !points(24, 2)))
            return "entity list mismatch";
        else if (key == "entity_helper" && (start != rva[5] || bytes[3] != E::listOffset ||
                 bytes[16] != E::shift || bytes[44] != E::stride || bytes[52] != E::handle))
            return "entity helper mismatch";
        else if (key == "entity_name" && (bytes[3] != E::backlink || bytes[7] != E::designer))
            return "entity name mismatch";
    }
    out.entities = e;
    return {};
}

std::string ResolveMapName(std::string_view text, Code &engine, const Module &server,
                           const Reader &read, Result &out)
{
    Records records;
    auto error = Select(text, engine.module, server, records, out, Group::Map);
    if (!error.empty()) return error;
    const auto &w = records["map_name"];
    if (w.empty()) return "missing map_name";
    std::uint32_t offset, site, operand;
    if (w.size() < 6 || !Hex(w[1], offset) || !offset || offset > 127 || offset % sizeof(Address) ||
        !Hex(w[2], site) || !Hex(w[3], operand) || w[4] != "engine2.dll" ||
        operand < 3 || operand >= w.size() - 5 || w[5 + operand] != "??")
        return "invalid map_name";
    Words signature{"signature", "map_name", w[4]};
    signature.insert(signature.end(), w.begin() + 5, w.end());
    Entry match;
    Scan(signature, engine, read, match);
    if (!match.error.empty()) return match.error;
    if (match.address != engine.module.base + site) return "map getter RVA mismatch";
    const auto *field = engine.bytes.data() + (site - engine.module.code.rva) + operand;
    // mov rax, [rax + disp8] after fetching the live globals.
    if (std::memcmp(field - 3, "\x48\x8B\x40", 3) || *field != offset)
        return "map pointer displacement mismatch";
    out.mapNameOffset = offset;
    return {};
}

std::string ResolveEvents(std::string_view text, const Module &engine, Code &code,
                          const Reader &read, Result &out)
{
    const auto &m = code.module;
    Records records;
    auto error = Select(text, engine, m, records, out, Group::Events);
    if (!error.empty()) return error;
    auto parse = [&](const char *key, std::span<std::uint32_t> values) {
        auto &w = records[key];
        if (w.size() != values.size() + 1) return false;
        for (size_t i = 0; i < values.size(); ++i)
            if (!Hex(w[i + 1], values[i])) return false;
        return true;
    };
    std::uint32_t layout[4], methods[7], site[3];
    if (!parse("event_layout", layout) || !parse("event_methods", methods) ||
        !parse("event_site", site)) return "missing or invalid event layout, methods or site";
    auto words = records["event_signature"];
    if (words.size() != 35 || words[1] != "server.dll" || site[1] != 3 || site[2] != 26)
        return "invalid event signature or operands";
    words.insert(words.begin(), "signature");
    Entry match;
    Scan(words, code, read, match);
    if (!match.error.empty()) return match.error;
    if (match.address != m.base + site[0] || !m.code.Contains(site[0], 33))
        return "event signature site mismatch";
    const auto *bytes = code.bytes.data() + (site[0] - m.code.rva);
    if (std::memcmp(bytes, "\x48\x8d\x0d", 3) ||
        std::memcmp(bytes + 23, "\x48\x8b\x05", 3) ||
        std::memcmp(bytes + 30, "\xff\x50\x08", 3)) return "unexpected event instructions";
    for (auto position : {site[1], site[2]})
    {
        std::int32_t displacement;
        std::memcpy(&displacement, bytes + position, 4);
        if (std::int64_t(site[0]) + position + 4 + displacement != layout[0])
            return "event object RIP mismatch";
    }
    for (auto rva : layout)
        if (rva % 8) return "unaligned event layout";
    if (!m.data.Contains(layout[0], 8) || !m.data.Contains(layout[1], 8) ||
        layout[2] < 8 || layout[3] < 8 || !m.constants.Contains(layout[2] - 8, 17 * 8) ||
        !m.constants.Contains(layout[3] - 8, 35 * 8)) return "event layout outside server sections";
    Events e{m.base + layout[0], m.base + layout[1], m.base + layout[2], m.base + layout[3]};
    for (int i = 0; i < 7; ++i)
    {
        if (!m.code.Contains(methods[i], 1)) return "event method outside code";
        e.methods[i] = m.base + methods[i];
    }
    if (!TableType(m, e.managerTable, ".?AVCGameEventManager@@", read) ||
        !TableType(m, e.eventTable, ".?AVCGameEvent@@", read)) return "event RTTI mismatch";
    if (!e.Valid(read)) return "event singleton or method mismatch";
    out.events = e;
    return {};
}
} // namespace

std::string ReadMapName(Address globals, std::uint32_t offset, const Reader &read)
{
    Address text = 0;
    if (!globals || !offset || globals > UINTPTR_MAX - offset - sizeof(text) ||
        !read(globals + offset, &text, sizeof(text)) || !text) return {};

    // Only on a late start. Stop at NUL even when the next page is unreadable.
    char name[256];
    if (text > UINTPTR_MAX - sizeof(name)) return {};
    for (int i = 0; i < int(sizeof(name)); ++i)
    {
        if (!read(text + i, name + i, 1)) return {};
        const auto c = static_cast<unsigned char>(name[i]);
        if (!c)
        {
            if (!i || !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name, i, nullptr, 0))
                return {};
            return std::string(name, i);
        }
        if (c < 32 || c == 127 || c == '"' || (!i && c == ' ')) return {};
    }
    return {};
}

bool Events::Valid(const Reader &read) const
{
    if (!object || !PointsTo(read, pointer, object) || !PointsTo(read, object, managerTable))
        return false;
    constexpr int slots[]{3, 4, 5, 1, 7, 10, 31};
    for (int i = 0; i < 7; ++i)
        if (!PointsTo(read, (i < 3 ? managerTable : eventTable) + slots[i] * 8, methods[i]))
            return false;
    return true;
}

bool Events::Accepts(Address event, const Reader &read) const
{
    return event && Valid(read) && PointsTo(read, event, eventTable);
}

Result Resolve(std::string_view text, const Module &engine, const Module &server,
               Address table, const Reader &read)
{
    Result out = Pending();
    Records records;
    Code engineCode{engine}, serverCode{server};
    out.schemaError = ResolveSchema(text, engine, server, out);
    out.wearableError = ResolveWearables(text, engine, server, out);
    out.entityError = ResolveEntities(text, engine, serverCode, read, out);
    out.mapNameError = ResolveMapName(text, engineCode, server, read, out);
    out.eventError = ResolveEvents(text, engine, serverCode, read, out);
    out.error = Select(text, engine, server, records, out);
    if (!out.error.empty()) return out;

    for (auto &[name, entry] : out.entries)
    {
        if (!entry.error.empty()) continue;
        auto found = records.find(name);
        if (found == records.end()) { entry.error = "missing entry"; continue; }
        const auto &w = found->second;
        if (w[0] == "signature")
        {
            if (w.size() < 3) entry.error = "missing signature module";
            else if (w[2] == "server.dll") Scan(w, serverCode, read, entry);
            else if (w[2] == "engine2.dll" && entry.independent) Scan(w, engineCode, read, entry);
            else entry.error = "invalid signature module";
        }
        else if (w.size() != (name == "frame_slot" || name == "frame_rva" ? 2 : 3) ||
                 !Hex(w[1], entry.value))
            entry.error = "malformed numeric record";
    }

    auto &entries = out.entries;
    auto &slot = entries.at("frame_slot");
    if (slot.error.empty())
    {
        const auto bytes = (Address(slot.value) + 1) * sizeof(Address);
        if (table < server.base || table % sizeof(Address) || slot.value > 1023 ||
            !server.constants.Contains(table - server.base, bytes))
            slot.error = "vtable slot outside server constants";
        else slot.address = table + bytes - sizeof(Address);
    }
    auto &frame = entries.at("frame_rva");
    if (frame.error.empty())
    {
        if (!server.code.Contains(frame.value, 1)) frame.error = "outside server code";
        else if (entries.at("GameFrame").address != server.base + frame.value)
            frame.error = "GameFrame signature mismatch";
        else frame.address = server.base + frame.value;
    }
    for (auto name : {"globals_rva", "default_rva", "curtime", "tickcount", "interval"})
        if (entries.at(name).error.empty())
            CheckOperand(name, records.at(name), records, serverCode, out);

    auto &cell = entries.at("globals_rva");
    auto &fallback = entries.at("default_rva");
    auto &time = entries.at("curtime");
    auto &tick = entries.at("tickcount");
    auto &interval = entries.at("interval");
    if (time.error.empty() && tick.error.empty() && interval.error.empty())
    {
        if (time.value == tick.value || time.value == interval.value || tick.value == interval.value)
            time.error = "overlapping clock fields";
        const auto length = std::max({time.value, tick.value, interval.value}) + 4;
        if (fallback.error.empty() && !server.data.Contains(fallback.value, length))
            fallback.error = "placeholder outside server data";
        if (cell.address && fallback.address && cell.address < fallback.address + length &&
            fallback.address < cell.address + sizeof(Address))
            cell.error = "pointer overlaps placeholder";
    }

    // Report the root signature error before its dependent numeric checks.
    for (const auto &list : {std::span<const char *const>(signatures), std::span<const char *const>(numbers)})
        for (auto name : list)
            if (!entries.at(name).error.empty())
            {
                out.error = std::string(name) + " " + entries.at(name).error;
                return out;
            }
    out.timers = {slot.value, frame.address, cell.address, fallback.address,
                  time.value, tick.value, interval.value};
    return out;
}

Result ResolveFile(const wchar_t *path, const Module &engine, const Module &server,
                   Address table, const Reader &read)
{
    std::ifstream input(std::filesystem::path(path), std::ios::binary);
    if (!input) return Pending("missing or unreadable dota.gamedata");
    std::string text(MaxFile + 1, '\0');
    input.read(text.data(), text.size());
    if (input.bad()) return Pending("cannot read dota.gamedata");
    text.resize(static_cast<std::size_t>(input.gcount()));
    return Resolve(text, engine, server, table, read);
}

Result Load(Address plugin, Address server, Address table)
{
    try
    {
        Module engineImage, serverImage;
        if (!Inspect(reinterpret_cast<Address>(GetModuleHandleW(L"engine2.dll")), ReadMemory, engineImage))
            return Pending("cannot verify engine2.dll x64 PE sections");
        if (!Inspect(server, ReadMemory, serverImage))
            return Pending("cannot verify server.dll x64 PE sections");
        wchar_t path[1024];
        DWORD length = GetModuleFileNameW(reinterpret_cast<HMODULE>(plugin), path, 1024);
        if (!length || length >= 1024) return Pending("cannot locate dota.gamedata");
        auto file = std::filesystem::path(path).parent_path() / L"dota.gamedata";
        auto result = ResolveFile(file.c_str(), engineImage, serverImage, table, ReadMemory);
        result.entries["engine2.dll"].address = engineImage.base;
        result.entries["server.dll"].address = serverImage.base;
        return result;
    }
    catch (const std::exception &)
    {
        return {{}, "game data loading failed"};
    }
}
}

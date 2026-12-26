#pragma once
#include "gamedata.h"
#include <windows.h>
#include <array>
#include <cstring>
#include <iterator>

namespace entities
{
using gamedata::Address;
using gamedata::Reader;
using Layout = gamedata::Entities;

enum class Reason : unsigned
{
    Ok, Missing, Disabled, Range, Read, Root, Chunk, Empty, Handle, Flags,
    Backlink, Name, Changed, Count
};
inline constexpr const char *labels[]{
    "ok", "missing", "disabled", "range", "read", "root", "chunk", "empty",
    "handle", "flags", "backlink", "name", "changed"
};
static_assert(std::size(labels) == static_cast<unsigned>(Reason::Count));

struct Snapshot
{
    Reason reason = Reason::Missing;
    std::uint32_t handle = 0, flags = 0;
    char name[256]{};
    const char *ClassName() const { return reason == Reason::Ok ? name : nullptr; }
};

struct Counts
{
    std::array<unsigned long long, std::size(labels)> values{};
    void Record(Reason reason)
    {
        auto &n = values[static_cast<unsigned>(reason)];
        if (n != UINT64_MAX) ++n;
    }
};

namespace detail
{
struct Sample
{
    Address root{}, chunk{}, instance{}, name{};
    std::uint32_t handle{}, flags{};
    bool operator==(const Sample &) const = default;
};

template<typename T>
bool Field(const Reader &read, Address base, Address offset, T &value)
{
    if (!base || base % sizeof(Address) || offset > UINTPTR_MAX - sizeof(T) ||
        base > UINTPTR_MAX - offset - sizeof(T)) return false;
    return read(base + offset, &value, sizeof(value));
}

inline Reason Root(const Layout &e, const Reader &read, Address &root)
{
    Address owner, list, table;
    if (!Field(read, e.consumer, 0, root) || !Field(read, e.owner, 0, owner) ||
        !Field(read, e.list, 0, list)) return Reason::Read;
    if (!owner || owner != root || owner > UINTPTR_MAX - Layout::listOffset ||
        list != owner + Layout::listOffset) return Reason::Root;
    if (!Field(read, owner, 0, table)) return Reason::Read;
    return table == e.table ? Reason::Ok : Reason::Root;
}

inline Reason Capture(const Layout &e, unsigned index, const Reader &read, Sample &sample)
{
    auto reason = Root(e, read, sample.root);
    if (reason != Reason::Ok) { sample.root = 0; return reason; }
    const Address list = sample.root + Layout::listOffset;
    if (!Field(read, list, sizeof(Address) * (index >> Layout::shift), sample.chunk))
        return Reason::Read;
    if (!sample.chunk) return Reason::Chunk;
    const Address delta = (index & ((1u << Layout::shift) - 1)) * Layout::stride;
    if (sample.chunk > UINTPTR_MAX - delta) return Reason::Read;
    const Address identity = sample.chunk + delta;
    if (!Field(read, identity, Layout::instance, sample.instance) ||
        !Field(read, identity, Layout::handle, sample.handle) ||
        !Field(read, identity, Layout::flags, sample.flags)) return Reason::Read;
    if (!sample.instance) return Reason::Empty;
    if (sample.handle >= UINT32_MAX - 1 || (sample.handle & Layout::mask) != index)
        return Reason::Handle;
    if (sample.flags & Layout::reject) return Reason::Flags;
    Address back;
    if (!Field(read, sample.instance, Layout::backlink, back)) return Reason::Read;
    if (back != identity) return Reason::Backlink;
    if (!Field(read, identity, Layout::designer, sample.name)) return Reason::Read;
    return sample.name ? Reason::Ok : Reason::Name;
}

inline Reason CopyName(Address address, const Reader &read, char (&name)[256])
{
    if (address > UINTPTR_MAX - sizeof(name)) return Reason::Read;
    for (size_t i = 0; i < sizeof(name); ++i)
    {
        if (!read(address + i, name + i, 1)) return Reason::Read;
        const auto c = static_cast<unsigned char>(name[i]);
        if (!c)
            return i && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name, int(i), nullptr, 0)
                   ? Reason::Ok : Reason::Name;
        if (c <= 32 || c == 127 || c == '"') return Reason::Name;
    }
    return Reason::Name;
}
} // namespace detail

inline Snapshot Lookup(const Layout &e, int index, const Reader &read, Address *system = nullptr,
                       Address *instance = nullptr) noexcept
{
    if (index < 0 || unsigned(index) >= Layout::mask) return {Reason::Range};
    if (!e.consumer) return {Reason::Disabled};
    try
    {
        detail::Sample first, last;
        Snapshot result;
        result.reason = detail::Capture(e, unsigned(index), read, first);
        if (system) *system = first.root;
        if (result.reason != Reason::Ok) return result;
        result.reason = detail::CopyName(first.name, read, result.name);
        if (result.reason != Reason::Ok) return result;
        // Never retry on a new occupant. Include the entire serial in the comparison.
        auto reason = detail::Capture(e, unsigned(index), read, last);
        if (system && last.root != first.root) *system = 0;
        if (reason == Reason::Read) return {reason};
        if (reason != Reason::Ok || first != last) return {Reason::Changed};
        result.handle = first.handle;
        result.flags = first.flags;
        if (instance) *instance = first.instance;
        return result;
    }
    catch (...) { return {Reason::Read}; }
}

// ABI 7. Only scalar identity data and copied UTF-8 cross the bridge.
struct Token
{
    std::uint64_t session, map, revision, issued;
    std::uint32_t handle;
    bool operator==(const Token &) const = default;
};

struct Row
{
    Token token;
    char name[256];
};
static_assert(sizeof(Token) == 40 && offsetof(Row, name) == 40 && sizeof(Row) == 296);

// One instance in the process-pinned plugin. Never reset the session counter on reload.
class World
{
    struct Slot
    {
        std::uint64_t revision = 0;
        std::uint32_t handle = UINT32_MAX;
    };
    std::array<Slot, Layout::mask> slots{};
    std::uint64_t session = 0, map = 0;
    Address root = 0;
    bool loaded = false, active = false;

    void Transition(Address next)
    {
        root = next;
        if (map == UINT64_MAX) active = false;
        else ++map;
    }

public:
    static constexpr int batch = 64;
    static constexpr std::uint64_t lifetimeMs = 300000;

    void BeginSession()
    {
        loaded = active = session != UINT64_MAX;
        if (loaded) ++session;
        map = 0;
        root = 0;
    }
    void BeginMap()
    {
        active = loaded;
        Transition(0);
    }
    void EndMap() { active = false; root = 0; }
    void EndSession() { EndMap(); loaded = false; }

    // Sample on frames as well as requests to notice replacement between uses.
    bool Refresh(const Layout &e, const Reader &read)
    {
        if (!active || !e.consumer) return false;
        Address current{};
        if (detail::Root(e, read, current) != Reason::Ok) current = 0;
        if (current != root) Transition(current);
        return active && root;
    }

    Snapshot Inspect(const Layout &e, int index, const Reader &read, Address *instance = nullptr)
    {
        Address current{};
        auto result = Lookup(e, index, read, &current, instance);
        if (!active || result.reason == Reason::Range) return result;
        // A failed root check breaks map continuity. A bad slot only retires that slot.
        if (root != current) Transition(current);
        auto &slot = slots[index];
        auto handle = result.ClassName() ? result.handle : UINT32_MAX;
        if (slot.handle != handle)
        {
            slot.handle = handle;
            if (slot.revision != UINT64_MAX) ++slot.revision;
        }
        return result;
    }

    // Scan at most count indices, even when every slot is empty. A negative
    // result discards the entire page. A check never renews its issue time.
    int Query(const Layout &e, const Reader &read, int first, int count,
              const Token *expected, Row *out, std::uint64_t now, Address *instance = nullptr)
    {
        if (!out || first < 0 || count < 1 || count > batch ||
            first > int(Layout::mask) - count || !Refresh(e, read)) return -1;
        if (expected && (count != 1 || expected->session != session || expected->map != map ||
            now < expected->issued || now - expected->issued >= lifetimeMs)) return -1;
        const auto generation = map;
        int used = 0;
        for (int i = first; i < first + count; ++i)
        {
            auto result = Inspect(e, i, read, instance);
            if (!active || map != generation) return -1;
            if (!result.ClassName() || slots[i].revision == UINT64_MAX) continue;
            Token token{session, map, slots[i].revision, expected ? expected->issued : now, result.handle};
            if (expected && *expected != token) return -1;
            out[used].token = token;
            std::memcpy(out[used].name, result.name, sizeof(result.name));
            ++used;
        }
        return used;
    }
};

struct Participants
{
    Counts victim, attacker;

    static Snapshot Resolve(bool present, int index, Counts &counts, const Layout &layout,
                            const Reader &read, World &world)
    {
        auto result = present ? world.Inspect(layout, index, read) : Snapshot{};
        counts.Record(result.reason);
        return result;
    }
};
}

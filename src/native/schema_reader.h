#pragma once
#include "entities.h"
#include <algorithm>
#include <string_view>

namespace schema_reader
{
using gamedata::Address;
using gamedata::Module;
using gamedata::Reader;
using gamedata::Schema;

// SDK calls are isolated from the metadata walker so fake images need no SDK.
struct Calls
{
    Address (*create)(Address);
    Address (*scope)(Address);
    bool (*find)(Address, const char *, Address &);
    bool (*size)(Address, int &, unsigned char &);
};

struct ClassInfo
{
    Address primary, name, project, cpp;
    unsigned size;
    unsigned short fields, metadata;
    unsigned char alignment, bases;
    short multiDepth, singleDepth;
    Address fieldList, baseList, dataMap, annotations, scope;
};
struct Field
{
    Address name, type;
    unsigned offset;
    unsigned short metadata;
    Address annotations;
};
struct Base { unsigned offset; Address type; };
struct Builtin
{
    Address table, name, scope;
    unsigned char category, atomic;
    unsigned reserved;
    unsigned id;
    unsigned char size;
};
static_assert(sizeof(ClassInfo) == 88 && offsetof(ClassInfo, scope) == 80);
static_assert(sizeof(Field) == 32 && sizeof(Base) == 16 && offsetof(Builtin, id) == 32);

struct Description
{
    std::string declaring, type;
    unsigned offset{}, size{}, alignment{};
    Address field{};
};

// A single positive health entry. Scope, class and generations are identity
// keys only. Recheck the live field and type before using a cached offset.
struct Cache
{
    Address module{}, server{}, scope{}, concrete{};
    std::uint64_t session{}, map{};
    Description health;
};

inline bool Identifier(std::string_view text)
{
    return !text.empty() && text.size() <= 127 &&
           text.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789") == text.npos;
}

class Runtime
{
    friend class WearableReader;
    const Schema &s;
    Module image;
    const Reader &read;
    Calls calls;
    Address scope{}, global{}, baseEntity{};

    template<class T>
    bool Fetch(Address at, T &out) const
    {
        return at && at % alignof(T) == 0 && at <= UINTPTR_MAX - sizeof(T) && read(at, &out, sizeof(T));
    }

    bool Points(Address cell, Address target) const
    {
        Address actual;
        return Fetch(cell, actual) && actual == target;
    }

    bool String(Address at, std::string &out) const
    {
        if (!at || at > UINTPTR_MAX - 128) return false;
        char buf[128];
        for (size_t i = 0; i < sizeof(buf);)
        {
            // Stay in a single page for each bounded copy.
            const size_t n = 16 - ((at + i) & 15);
            const size_t count = std::min(n, sizeof(buf) - i);
            if (!read(at + i, buf + i, count)) return false;
            if (auto end = static_cast<const char *>(std::memchr(buf + i, 0, count)))
            {
                out.assign(buf, end - buf);
                return !out.empty();
            }
            i += count;
        }
        return false;
    }

    bool Method(unsigned table, unsigned slot, unsigned target) const
    {
        return !(table % 8) && image.constants.Contains(table, (slot + 1) * 8) &&
               image.code.Contains(target, 1) && Points(image.base + table + slot * 8, image.base + target);
    }

    bool Declared(const std::string &name, Address expected) const
    {
        Address found{};
        return calls.find(scope, name.c_str(), found) && found == expected;
    }

    bool Local(Address at) const
    {
        return at >= s.server.base && s.server.data.Contains(at - s.server.base, sizeof(ClassInfo));
    }

    bool EntityBase(unsigned hierarchy) const
    {
        const auto &server = s.server;
        unsigned header[4], bases[128], base[7];
        if (!server.constants.Contains(hierarchy, sizeof(header)) ||
            !Fetch(server.base + hierarchy, header) || !header[2] || header[2] > std::size(bases))
            return false;
        const size_t bytes = header[2] * sizeof(unsigned);
        std::string name;
        return server.constants.Contains(header[3], bytes) && read(server.base + header[3], bases, bytes) &&
               std::count(bases, bases + header[2], s.baseRtti) == 1 &&
               Fetch(server.base + s.baseRtti, base) && !base[2] && base[3] == UINT32_MAX &&
               server.data.Contains(base[0], 17) && String(server.base + base[0] + 16, name) &&
               name == ".?AVCBaseEntity@@";
    }

    bool Type(Address at, Description &out, bool allowByte = false) const
    {
        Builtin b{};
        if (!Fetch(at, b) || b.table != image.base + s.builtinTable || b.scope != global ||
            b.category != 0 || b.atomic != 5 || b.id >= 14 ||
            at != global + 0x118 + b.id * 0x28 || !String(b.name, out.type)) return false;
        struct Supported { unsigned id; const char *name; unsigned width; };
        constexpr Supported allowed[]{{4,"uint8",1}, {7,"int32",4}, {8,"uint32",4}, {11,"float32",4}, {13,"bool",1}};
        for (auto t : allowed)
        {
            if (t.id == 4 && !allowByte) continue;
            if (b.id != t.id || out.type != t.name || b.size != t.width) continue;
            int size{};
            unsigned char alignment{};
            if (!calls.size(at, size, alignment) || size != int(t.width) || alignment != t.width)
                return false;
            out.size = t.width;
            out.alignment = alignment;
            return true;
        }
        return false;
    }

public:
    Runtime(const Schema &profile, Module module, const Reader &reader, Calls api)
        : s(profile), image(module), read(reader), calls(api) {}

    const char *Open(Address factory)
    {
        scope = 0;
        if (!image.base || image.stamp != s.stamp || image.size != s.size ||
            !image.code.Contains(s.factory, 1) || factory != image.base + s.factory ||
            !image.data.Contains(s.system, 0x190) || !image.data.Contains(s.global, 0x348))
            return "schema module or export mismatch";
        const Address system = image.base + s.system;
        global = image.base + s.global;
        if (!Points(s.server.base + s.cell, system) || !Points(system, image.base + s.systemTable) ||
            !Method(s.systemTable, 11, s.globalMethod) || !Method(s.systemTable, 13, s.findScope) ||
            !Method(s.systemTable, 26, s.ready) || !Method(s.scopeTable, 2, s.findClass) ||
            !Method(s.scopeTable, 24, s.byId) || !Method(s.scopeTable, 25, s.byName) ||
            !Method(s.builtinTable, 3, s.sizeMethod) ||
            !Points(global, image.base + s.scopeTable) || !Points(global + 0x108, 0))
            return "schema interface or target mismatch";
        if (calls.create(factory) != system) return "SchemaSystem_001 unavailable";
        Address local = calls.scope(system);
        std::string name;
        if (!local || local == global || local > UINTPTR_MAX - 0x3640 ||
            !Points(local, image.base + s.scopeTable) || !Points(local + 0x108, global) ||
            !String(local + 8, name) || name != "server.dll")
            return "server.dll scope unavailable or not ready";
        scope = local;
        baseEntity = s.server.base + s.baseEntity;
        ClassInfo info{};
        if (!Declared("CBaseEntity", baseEntity) || !Declared("DotaSharp_Missing_7052", 0) ||
            !Fetch(baseEntity, info) || info.primary != baseEntity || info.scope != scope ||
            !String(info.name, name) || name != "CBaseEntity")
        {
            scope = 0;
            return "schema class probes failed";
        }
        return nullptr;
    }

    const char *Resolve(const std::string &name, const std::string &field, Description &out,
                        Address expected = 0, Address cachedField = 0) const
    {
        out = {};
        Address current{};
        if (!scope || !Identifier(name) || !Identifier(field) ||
            !calls.find(scope, name.c_str(), current) || !Local(current) ||
            (expected && current != expected)) return "class unavailable";
        Address seen[32]{};
        unsigned adjustment = 0, extent = 0, budget = 8192, alignment = 128;
        for (unsigned depth = 0; ; ++depth)
        {
            if (depth == std::size(seen) || std::find(seen, seen + depth, current) != seen + depth)
                return "cycle or excessive depth";
            seen[depth] = current;
            ClassInfo info{};
            std::string owner;
            if (!Fetch(current, info) || info.primary != current || !String(info.name, owner) ||
                !Identifier(owner) || (!depth && owner != name) || !Declared(owner, current) ||
                !info.size || info.size > 1048576 || info.fields > 2048 || info.fields > budget ||
                info.bases > 1 || (depth && info.size > extent))
                return "invalid class or inheritance";
            // CEntityInstance may be promoted to the shared global scope.
            const bool sharedRoot = depth && !info.bases && info.scope == global && owner == "CEntityInstance";
            if (!sharedRoot && (!Local(current) || info.scope != scope)) return "wrong class scope";
            if (owner == "CBaseEntity" && current != baseEntity) return "wrong declaring class";
            if (info.alignment != 255 && (!info.alignment || (info.alignment & (info.alignment - 1))))
                return "invalid class alignment";
            alignment = std::min(alignment, unsigned(info.alignment));
            budget -= info.fields;
            if (info.fields && (!info.fieldList || info.fieldList > UINTPTR_MAX - sizeof(Field) * info.fields))
                return "invalid field list";
            for (unsigned i = 0; i < info.fields; ++i)
            {
                Address entry = info.fieldList + i * sizeof(Field);
                if (cachedField && (entry != cachedField || current != baseEntity)) continue;
                Field f{};
                std::string key;
                if (!Fetch(entry, f) || !String(f.name, key)) return "unreadable field";
                if (key != field) continue;
                if (out.field) return "ambiguous field";
                if (!Type(f.type, out)) return "unsupported field type";
                if (info.size < out.size || f.offset > info.size - out.size ||
                    f.offset % out.alignment || (adjustment + f.offset) % out.alignment ||
                    alignment < out.alignment || info.alignment == 255) return "invalid field extent or alignment";
                out.offset = adjustment + f.offset;
                out.declaring = owner;
                out.field = entry;
            }
            if (!info.bases) break;
            Base base{};
            if (!Fetch(info.baseList, base) || !base.type || base.offset >= info.size ||
                (expected && base.offset != 0))
                return "invalid base";
            extent = info.size - base.offset;
            adjustment += base.offset;
            current = base.type;
        }
        return out.field ? nullptr : "field unavailable";
    }

    // Decode the verified MSVC hidden-result thunk. Never call an entity vfunc.
    bool Binding(Address instance, Address &descriptor, std::string &name) const
    {
        const auto &server = s.server;
        Address table, locator, target;
        unsigned col[6];
        if (!scope || !Fetch(instance, table) || table < server.base + 8 ||
            !server.constants.Contains(table - server.base - 8, (s.bindingSlot + 2) * 8) ||
            !Fetch(table - 8, locator) || locator < server.base ||
            !server.constants.Contains(locator - server.base, sizeof(col)) ||
            !Fetch(locator, col) || col[0] != 1 || col[1] || col[2] || col[5] != locator - server.base ||
            !EntityBase(col[4]) || !server.data.Contains(col[3], 17) || !Fetch(table + s.bindingSlot * 8, target) ||
            target < server.base || !server.code.Contains(target - server.base, 33)) return false;
        constexpr unsigned char prefix[]{0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xda,0x48,0x8d,0x15};
        constexpr unsigned char call[]{0x48,0x8b,0xcb,0xe8};
        constexpr unsigned char suffix[]{0x48,0x8b,0xc3,0x48,0x83,0xc4,0x20,0x5b,0xc3};
        constexpr unsigned char copy[]{0x48,0x8b,0x02,0x48,0x89,0x01,0x48,0x8b,0xc1,0xc3};
        unsigned char code[33], helper[10];
        if (!Fetch(target, code) || std::memcmp(code, prefix, sizeof(prefix)) ||
            std::memcmp(code + 16, call, sizeof(call)) || std::memcmp(code + 24, suffix, sizeof(suffix)) ||
            !Fetch(server.base + s.helper, helper) || std::memcmp(helper, copy, sizeof(copy))) return false;
        std::int32_t disp, rel;
        std::memcpy(&disp, code + 12, 4);
        std::memcpy(&rel, code + 20, 4);
        const auto rva = std::int64_t(target - server.base);
        if (rva + 24 + rel != s.helper || !server.data.Contains(rva + 16 + disp, sizeof(ClassInfo))) return false;
        descriptor = server.base + (rva + 16 + disp);
        ClassInfo info{};
        std::string rtti;
        return Fetch(descriptor, info) && info.primary == descriptor && info.scope == scope &&
               String(info.name, name) && Identifier(name) &&
               String(server.base + col[3] + 16, rtti) && rtti == ".?AV" + name + "@@" &&
               Declared(name, descriptor);
    }

    bool Health(Address instance, const entities::Token &token, Cache &cache, int &value) const
    {
        Address descriptor{};
        std::string name;
        if (!Binding(instance, descriptor, name)) return false;
        const bool hit = cache.module == image.base && cache.server == s.server.base && cache.scope == scope &&
                         cache.concrete == descriptor && cache.session == token.session && cache.map == token.map;
        Description live;
        if (Resolve(name, "m_iHealth", live, descriptor, hit ? cache.health.field : 0) ||
            live.declaring != "CBaseEntity" || live.type != "int32" || live.size != sizeof(int) ||
            (hit && cache.health.offset != live.offset))
        {
            cache = {};
            return false;
        }
        if (!hit) cache = {image.base, s.server.base, scope, descriptor, token.session, token.map, live};
        return entities::detail::Field(read, instance, cache.health.offset, value);
    }

    // A schema miss (0) leaves a valid entity usable. Only a failed entity
    // check (-1) retires the caller's reference. Publish after the second check.
    template<class Clock>
    int ReadHealth(entities::World &world, const entities::Layout &layout, const entities::Token &token,
                   Cache &cache, int &out, Clock now) const
    {
        entities::Row row{};
        auto validate = [&](Address &instance) {
            return world.Query(layout, read, token.handle & entities::Layout::mask, 1, &token,
                               &row, now(), &instance) == 1;
        };
        Address first{}, last{}, table{};
        if (!validate(first)) return -1;
        int value{};
        if (!Fetch(first, table) || !Health(first, token, cache, value)) return 0;
        if (!validate(last) || first != last || !Points(last, table)) return -1;
        out = value;
        return 1;
    }
};
}

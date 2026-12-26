#pragma once
#include "schema_reader.h"

namespace schema_reader
{
// ABI 9. Rows are copied only after the whole vector and all identities agree.
struct WearableRow
{
    std::uint32_t handle, owner, definition, style;
    char name[256];
    bool operator==(const WearableRow &) const = default;
};
static_assert(sizeof(WearableRow) == 272 && offsetof(WearableRow, name) == 16);

class WearableReader
{
    const Runtime &r;
    const gamedata::Wearables &profile;

    struct DeclaredType
    {
        Address table, name, scope;
        unsigned char category, atomic;
        Address binding;
    };
    struct AtomicType
    {
        DeclaredType type;
        unsigned id;
        unsigned short size;
        unsigned char alignment;
        Address element;
    };
    struct Collection
    {
        AtomicType atomic;
        Address manipulator;
        unsigned short stride;
        Address fixedCount;
    };
    struct Vector
    {
        int count;
        Address data;
        int capacity;
        unsigned grow;
        bool operator==(const Vector &) const = default;
    };
    static_assert(offsetof(DeclaredType, binding) == 0x20 && offsetof(AtomicType, size) == 0x2c &&
                  offsetof(AtomicType, element) == 0x30 && offsetof(Collection, stride) == 0x40 &&
                  offsetof(Collection, fixedCount) == 0x48 && sizeof(Vector) == 24);
    struct Layout
    {
        unsigned vector{}, owner{}, definition{}, style{};
        Address wearable{};
    };

    // The schema supplies the element stride, but not the header offsets. Verify
    // the registered 7052 collection routine and its growth path without calling it.
    bool VectorCode() const
    {
        const auto &s = r.s.server;
        const auto entry = profile.manipulator;
        unsigned char code[0x138], grow[0x30], resize[0x2a];
        if (!s.code.Contains(entry, sizeof(code)) || !s.code.Contains(profile.grow, sizeof(grow)) ||
            !r.Fetch(s.base + entry, code) || !r.Fetch(s.base + profile.grow, grow)) return false;
        auto word = [](const unsigned char *p) {
            std::int32_t n;
            std::memcpy(&n, p, sizeof(n));
            return n;
        };
        // MSVC jump table. Actions 0 and 1 return count and const element.
        if (std::memcmp(code, "\x40\x55\x56\x41\x57\x48\x83\xec\x20\x4d\x63\xf9\x48\x8b\xea\x49\x63\xf0\x83\xf9\x06", 21) ||
            std::memcmp(code + 0x1b, "\x48\x63\xc1\x48\x8d\x15", 6) ||
            std::int64_t(entry) + 0x25 + word(code + 0x21) != 0 ||
            std::memcmp(code + 0x25, "\x8b\x8c\x82", 3) ||
            unsigned(word(code + 0x28)) != entry + 0x11c ||
            std::memcmp(code + 0x2c, "\x48\x03\xca\xff\xe1\x48\x63\x45\x00", 9) ||
            unsigned(word(code + 0x11c)) != entry + 0x31 ||
            unsigned(word(code + 0x120)) != entry + 0x48 ||
            std::memcmp(code + 0x48, "\x48\x8b\x45\x08\x48\x8d\x04\xb0", 8) ||
            unsigned(word(code + 0x134)) != entry + 0xf4 ||
            std::memcmp(code + 0xf4, "\x8b\xd6\x48\x8b\xcd\xe8", 6)) return false;
        const auto target = std::int64_t(entry) + 0xfe + word(code + 0xfa);
        return target > 0 && s.code.Contains(target, sizeof(resize)) && r.Fetch(s.base + target, resize) &&
               resize[0x25] == 0xe8 && target + 0x2a + word(resize + 0x26) == profile.grow &&
               !std::memcmp(grow + 0x1c, "\x8b\x41\x10\x48\x89\x74\x24\x48\x8b\x31\x41\x03\xf7\x3b\xf0", 15);
    }

    bool Class(Address at, ClassInfo &c, std::string &name, bool shared = false) const
    {
        return at && r.Fetch(at, c) && c.primary == at &&
               ((r.Local(at) && c.scope == r.scope) || (shared && c.scope == r.global)) &&
               r.String(c.name, name) && Identifier(name) && r.Declared(name, at) &&
               c.size && c.size <= 1048576 && c.fields <= 2048 &&
               (!c.fields || (c.fieldList && c.fieldList <= UINTPTR_MAX - c.fields * sizeof(Field))) &&
               (c.alignment == 255 || (c.alignment && !(c.alignment & (c.alignment - 1))));
    }

    bool Named(const char *name, Address &at, bool shared = false) const
    {
        ClassInfo c{};
        std::string actual;
        return r.calls.find(r.scope, name, at) && Class(at, c, actual, shared) && actual == name;
    }

    // All supported primary bases have zero adjustment. CEconEntity has a
    // second, fieldless interface. Do not relax the general schema walker.
    bool Chain(Address at, Address required, Address end) const
    {
        unsigned extent = 1048576;
        bool seen = false;
        for (int depth = 0; depth < 32; ++depth)
        {
            ClassInfo c{};
            std::string name;
            if (!Class(at, c, name) || c.size > extent || c.alignment != 8) return false;
            if (at == required) seen = true;
            if (at == end) return seen;
            Base primary{};
            if (!c.bases || !r.Fetch(c.baseList, primary) || primary.offset || !primary.type) return false;
            extent = c.size;
            if (name == "CEconEntity")
            {
                Base other{};
                ClassInfo iface{};
                if (c.bases != 2 || c.baseList > UINTPTR_MAX - sizeof(Base) ||
                    !r.Fetch(c.baseList + sizeof(Base), other) || !other.offset || other.offset % 8 ||
                    !Class(other.type, iface, name, true) || name != "IHasAttributes" ||
                    iface.fields || iface.bases || iface.size != 8 || c.size < 8 || other.offset > c.size - 8) return false;
                extent = other.offset;
            }
            else if (c.bases != 1) return false;
            at = primary.type;
        }
        return false;
    }

    bool Member(Address owner, const char *key, unsigned width, unsigned alignment, Field &field) const
    {
        ClassInfo c{};
        std::string name;
        if (!Class(owner, c, name, true) || c.size < width ||
            (c.alignment != 255 && c.alignment < alignment)) return false;
        // On 7052 these members fill the span to the next registered field
        // or the end of the class. Reject aliasing or reordered descriptors.
        bool found = false;
        unsigned previous = 0, end = c.size;
        for (unsigned i = 0; i < c.fields; ++i)
        {
            Field f{};
            if (!r.Fetch(c.fieldList + i * sizeof(Field), f) || !r.String(f.name, name) ||
                f.offset >= c.size || (i && f.offset <= previous)) return false;
            if (found && previous == field.offset) end = f.offset;
            previous = f.offset;
            if (name != key) continue;
            if (found || !f.type || f.offset > c.size - width || f.offset % alignment) return false;
            field = f;
            found = true;
        }
        return found && end - field.offset == width;
    }

    bool Declared(Address at, Address binding, const char *expected) const
    {
        DeclaredType t{};
        ClassInfo c{};
        std::string name;
        return r.Fetch(at, t) && t.table == r.image.base + profile.declared &&
               t.category == 5 && t.atomic == 5 && t.binding == binding &&
               r.Fetch(binding, c) && t.scope == c.scope &&
               r.String(t.name, name) && name == expected;
    }

    bool Atomic(const AtomicType &a, unsigned table, unsigned category, unsigned width,
                unsigned alignment, const char *expected) const
    {
        std::string name;
        return a.type.table == r.image.base + table && a.type.scope == r.scope &&
               a.type.category == 4 && a.type.atomic == category && a.size == width &&
               a.alignment == alignment && r.String(a.type.name, name) && name == expected;
    }

    bool Handle(Address at, Address target, bool heroOwner) const
    {
        AtomicType a{};
        return r.Fetch(at, a) &&
               Atomic(a, profile.handle, 1, 4, 4, heroOwner ? "CHandle< CBaseEntity >" :
                                                          "CHandle< CEconWearable >") &&
               Declared(a.element, target, heroOwner ? "CBaseEntity" : "CEconWearable");
    }

    bool Embedded(Address parent, const char *key, const char *type, unsigned alignment,
                  Address &child, unsigned &offset) const
    {
        ClassInfo c{};
        Field f{};
        if (!Named(type, child, true) || !r.Fetch(child, c) ||
            (c.alignment != 255 && c.alignment != alignment) || c.size % alignment ||
            !Member(parent, key, c.size, alignment, f) || !Declared(f.type, child, type)) return false;
        offset = f.offset;
        return true;
    }

    bool Value(Address view, const char *key, const char *wrapper, const char *type,
               unsigned width, unsigned &offset) const
    {
        Address child{};
        ClassInfo c{};
        Field f{};
        Description d;
        return Embedded(view, key, wrapper, width, child, offset) && r.Fetch(child, c) &&
               c.size == width && c.fields == 1 && !c.bases &&
               Member(child, "m_Value", width, width, f) && !f.offset &&
               r.Type(f.type, d, true) && d.type == type && d.size == width && d.alignment == width;
    }

    const char *Resolve(Address hero, Layout &out) const
    {
        if (!r.scope || !r.Method(profile.declared, 3, profile.declaredSize) ||
            !r.Method(profile.handle, 3, profile.atomicSize) ||
            !r.Method(profile.collection, 3, profile.atomicSize)) return "wearable schema type tables unavailable";
        Address heroBase{}, combat{}, econ{};
        if (!Named("CDOTA_BaseNPC_Hero", heroBase) || !Named("CBaseCombatCharacter", combat) ||
            !Chain(hero, heroBase, combat)) return "not a verified hero";
        if (!Named("CEconWearable", out.wearable) || !Named("CEconEntity", econ) ||
            !Chain(out.wearable, econ, r.baseEntity)) return "invalid wearable class chain";

        Field f{};
        Collection v{};
        if (!Member(combat, "m_hMyWearables", sizeof(Vector), 8, f) || !r.Fetch(f.type, v) ||
            !Atomic(v.atomic, profile.collection, 2, sizeof(Vector), 8,
                    "CNetworkUtlVectorBase< CHandle< CEconWearable > >") ||
            v.fixedCount || v.stride != sizeof(std::uint32_t) || !Handle(v.atomic.element, out.wearable, false))
            return "invalid m_hMyWearables type or stride";
        if (v.manipulator != r.s.server.base + profile.manipulator || !VectorCode())
            return "unverified wearable vector layout";
        out.vector = f.offset;
        if (!Member(r.baseEntity, "m_hOwnerEntity", 4, 4, f) || !Handle(f.type, r.baseEntity, true))
            return "invalid m_hOwnerEntity";
        out.owner = f.offset;
        Address container{}, view{};
        unsigned managerOffset{}, itemOffset{};
        if (!Embedded(econ, "m_AttributeManager", "CAttributeContainer", 8, container, managerOffset))
            return "invalid m_AttributeManager";
        if (!Embedded(container, "m_Item", "CEconItemView", 8, view, itemOffset)) return "invalid m_Item";
        if (!Value(view, "m_iItemDefinitionIndex", "item_definition_index_t", "uint32", 4, out.definition))
            return "invalid item definition type or offset";
        if (!Value(view, "m_nOverrideStyle", "style_index_t", "uint8", 1, out.style))
            return "invalid style type or offset";
        out.definition += managerOffset + itemOffset;
        out.style += managerOffset + itemOffset;
        return nullptr;
    }

public:
    // A diagnostic budget, not an engine loadout limit. Never truncate.
    static constexpr int limit = 64;
    static constexpr int errorBytes = 128;

    WearableReader(const Runtime &runtime, const gamedata::Wearables &p) : r(runtime), profile(p) {}

    template<class Clock>
    const char *Read(entities::World &world, const entities::Layout &entitiesLayout,
                     const entities::Token &token, WearableRow *out, int &count, Clock now) const
    {
        count = 0;
        auto query = [&](unsigned handle, const entities::Token *expected, entities::Row &row, Address &at) {
            return world.Query(entitiesLayout, r.read, handle & entities::Layout::mask, 1, expected,
                               &row, now(), &at) == 1 && row.token.handle == handle &&
                   row.token.session == token.session && row.token.map == token.map;
        };
        entities::Row heroRow{};
        Address hero{}, binding{}, table{};
        std::string name;
        if (!query(token.handle, &token, heroRow, hero)) return "stale hero";
        if (!r.Fetch(hero, table) || !r.Binding(hero, binding, name)) return "hero binding unavailable";
        Layout layout{};
        if (auto error = Resolve(binding, layout)) return error;

        struct Sample
        {
            Vector vector{};
            std::array<unsigned, limit> handles{};
            bool operator==(const Sample &) const = default;
        };
        auto sample = [&](Sample &snapshot) -> const char * {
            auto &v = snapshot.vector;
            if (!entities::detail::Field(r.read, hero, layout.vector, v)) return "unreadable wearable vector";
            if (v.count < 0 || v.count > limit || v.capacity < v.count || v.capacity > 1024)
                return "invalid wearable count or capacity";
            if (v.data % 4 || (v.data == 0) != (v.capacity == 0) ||
                v.data > UINTPTR_MAX - v.capacity * sizeof(unsigned)) return "invalid wearable storage";
            if (v.count && !r.read(v.data, snapshot.handles.data(), v.count * sizeof(unsigned)))
                return "unreadable wearable handles";
            return nullptr;
        };
        Sample first{}, last{};
        if (auto error = sample(first)) return error;
        std::array<WearableRow, limit> staged{};
        for (int i = 0; i < first.vector.count; ++i)
        {
            const unsigned handle = first.handles[i];
            if (handle >= UINT32_MAX - 1 || (handle & entities::Layout::mask) == entities::Layout::mask)
                return "invalid wearable handle";
            if (std::find(first.handles.begin(), first.handles.begin() + i, handle) != first.handles.begin() + i)
                return "duplicate wearable handle";
            entities::Row row{}, check{};
            Address object{}, after{}, vtable{}, type{};
            if (!query(handle, nullptr, row, object)) return "stale wearable handle";
            if (!r.Fetch(object, vtable) || !r.Binding(object, type, name) ||
                !Chain(type, layout.wearable, layout.wearable)) return "invalid wearable binding";
            auto copy = [&](WearableRow &item) {
                unsigned char style{};
                if (!entities::detail::Field(r.read, object, layout.owner, item.owner) ||
                    !entities::detail::Field(r.read, object, layout.definition, item.definition) ||
                    !entities::detail::Field(r.read, object, layout.style, style)) return false;
                item.handle = handle;
                item.style = style;
                std::memcpy(item.name, row.name, sizeof(item.name));
                return true;
            };
            WearableRow repeat{};
            if (!copy(staged[i]) || !copy(repeat)) return "unreadable wearable fields";
            if (repeat.owner != token.handle) return "wearable owner mismatch";
            if (repeat != staged[i] || !query(handle, &row.token, check, after) ||
                after != object || !r.Points(after, vtable) || std::strcmp(check.name, row.name))
                return "wearable changed during read";
        }
        Address end{};
        if (auto error = sample(last)) return error;
        if (first != last || !query(token.handle, &token, heroRow, end) || end != hero ||
            !r.Points(end, table)) return "hero or wearable vector changed during read";
        count = first.vector.count;
        std::copy_n(staged.data(), count, out);
        return nullptr;
    }
};
}

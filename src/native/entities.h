#pragma once
#include "gamedata.h"
#include <windows.h>
#include <array>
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

inline Reason Capture(const Layout &e, unsigned index, const Reader &read, Sample &sample)
{
    Address owner, list, table;
    if (!Field(read, e.consumer, 0, sample.root) || !Field(read, e.owner, 0, owner) ||
        !Field(read, e.list, 0, list)) return Reason::Read;
    if (!owner || owner != sample.root || owner > UINTPTR_MAX - Layout::listOffset ||
        list != owner + Layout::listOffset) return Reason::Root;
    if (!Field(read, owner, 0, table)) return Reason::Read;
    if (table != e.table) return Reason::Root;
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

inline Snapshot Lookup(const Layout &e, int index, const Reader &read) noexcept
{
    if (index < 0 || unsigned(index) >= Layout::mask) return {Reason::Range};
    if (!e.consumer) return {Reason::Disabled};
    try
    {
        detail::Sample first, last;
        Snapshot result;
        result.reason = detail::Capture(e, unsigned(index), read, first);
        if (result.reason != Reason::Ok) return result;
        result.reason = detail::CopyName(first.name, read, result.name);
        if (result.reason != Reason::Ok) return result;
        // Never retry on a new occupant. Include the entire serial in the comparison.
        auto reason = detail::Capture(e, unsigned(index), read, last);
        if (reason == Reason::Read) return {reason};
        if (reason != Reason::Ok || first != last) return {Reason::Changed};
        result.handle = first.handle;
        result.flags = first.flags;
        return result;
    }
    catch (...) { return {Reason::Read}; }
}

struct Participants
{
    Counts victim, attacker;

    static Snapshot Resolve(bool present, int index, Counts &counts, const Layout &layout, const Reader &read)
    {
        auto result = present ? Lookup(layout, index, read) : Snapshot{};
        counts.Record(result.reason);
        return result;
    }
};
}

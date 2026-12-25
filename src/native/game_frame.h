#pragma once
#include "gamedata.h"
#include <algorithm>
#include <cstring>
#include <optional>

namespace game_frame
{
// The DLL is pinned. Keep only the identity of the verified detour across
// Metamod loads. Each load owns a new callback through its own hook service.
template<typename Hook>
class Registration
{
    std::optional<Hook> hook;
    std::uint32_t savedSlot = 0;
    std::uintptr_t savedTable = 0, savedOriginal = 0, trampoline = 0;

public:
    bool Registered() const { return hook.has_value(); }

    bool Matches(std::uintptr_t table, std::uint32_t slot, std::uintptr_t target, std::uintptr_t original) const
    {
        return trampoline && slot == savedSlot && table == savedTable && target == trampoline && original == savedOriginal;
    }

    template<typename ReadTarget, typename FindOriginal, typename Install>
    const char *Attach(const gamedata::Timers &data, std::uintptr_t table,
                       ReadTarget read, FindOriginal original, Install install)
    {
        if (hook) return "GameFrame callback already registered";
        if (!table || !data.target) return "unresolved GameFrame";
        const auto before = read(table, data.slot);
        if (!before) return "cannot read GameFrame slot";
        const bool reuse = Matches(table, data.slot, before, data.target);
        if (!reuse && before != data.target) return "server.dll GameFrame slot target mismatch";
        if (original(table, data.slot) != data.target) return "KHook GameFrame original mismatch";

        // SetupVirtual patches a fresh slot synchronously. An existing capsule
        // only adds the callback and must leave the recorded target unchanged.
        install(hook);
        const auto after = read(table, data.slot);
        if (!hook || !hook->RegisteredAt(table, data.slot) || !after || after == data.target ||
            (reuse && after != before) || original(table, data.slot) != data.target)
        {
            hook.reset();
            return "cannot verify GameFrame hook after registration";
        }
        savedSlot = data.slot;
        savedTable = table;
        savedOriginal = data.target;
        trampoline = after;
        return nullptr;
    }

    void Detach() { hook.reset(); }
};

struct GlobalsSample
{
    float curtime;
    std::int32_t tickcount;
    float interval;
};

// Re-read the cell on every sample. Copy one bounded snapshot so the fields
// always come from the same process read, including after a map change.
template<typename Reader>
bool ReadGlobals(const gamedata::Timers &data, Reader read,
                 std::optional<std::uintptr_t> &address, GlobalsSample &sample)
{
    address.reset();
    std::uintptr_t candidate = 0;
    if (!data.globals || !read(data.globals, &candidate, sizeof(candidate))) return false;
    address = candidate;
    if (!candidate || candidate == data.placeholder) return false;
    std::byte bytes[128];
    const auto last = std::max({data.timeOffset, data.tickOffset, data.intervalOffset});
    if (last > sizeof(bytes) - 4 || !read(candidate, bytes, last + 4)) return false;
    std::memcpy(&sample.curtime, bytes + data.timeOffset, sizeof(sample.curtime));
    std::memcpy(&sample.tickcount, bytes + data.tickOffset, sizeof(sample.tickcount));
    std::memcpy(&sample.interval, bytes + data.intervalOffset, sizeof(sample.interval));
    return true;
}
}

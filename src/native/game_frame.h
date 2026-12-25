#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>

namespace game_frame
{
inline constexpr std::uint32_t Slot = 20;
inline constexpr std::uintptr_t TargetRva = 0x23D0330;
inline constexpr std::uintptr_t GlobalsSlotRva = 0x597A6C0;
inline constexpr std::uintptr_t DefaultGlobalsRva = 0x597A2E0;

struct Build
{
    std::uint32_t stamp;
    std::uint32_t size;
};

// Return the first reason for refusing this build, or nullptr on an exact match.
constexpr const char *Mismatch(Build engine, Build server,
                               std::uintptr_t base, std::uintptr_t target)
{
    if (engine.stamp != 0x6B25CA1E) return "engine2.dll TimeDateStamp mismatch";
    if (engine.size != 0x972000) return "engine2.dll SizeOfImage mismatch";
    if (server.stamp != 0x6B2C2738) return "server.dll TimeDateStamp mismatch";
    if (server.size != 0x6CFC000) return "server.dll SizeOfImage mismatch";
    if (!base || target < base || target - base != TargetRva)
        return "server.dll GameFrame slot 20 target mismatch";
    return nullptr;
}

// The DLL is pinned. Keep only the identity of the verified detour across
// Metamod loads. Each load owns a new callback through its own hook service.
template<typename Hook>
class Registration
{
    std::optional<Hook> hook;
    std::uintptr_t savedTable = 0, savedOriginal = 0, trampoline = 0;

public:
    bool Registered() const { return hook.has_value(); }

    bool Matches(std::uintptr_t table, std::uintptr_t target, std::uintptr_t original) const
    {
        return trampoline && table == savedTable && target == trampoline && original == savedOriginal;
    }

    template<typename ReadTarget, typename FindOriginal, typename Install>
    const char *Attach(Build engine, Build server, std::uintptr_t base, std::uintptr_t table,
                       ReadTarget read, FindOriginal original, Install install)
    {
        if (hook) return "GameFrame callback already registered";
        const auto before = read(table);
        if (!before) return "cannot read Source2Server001 slot 20";
        const bool reuse = Matches(table, before, base + TargetRva);
        if (auto reason = Mismatch(engine, server, base, reuse ? savedOriginal : before))
            return reason;
        if (original(table) != base + TargetRva) return "KHook GameFrame original mismatch";

        // SetupVirtual patches a fresh slot synchronously. An existing capsule
        // only adds the callback and must leave the recorded target unchanged.
        install(hook);
        const auto after = read(table);
        if (!hook || !hook->RegisteredAt(table) || !after || after == base + TargetRva ||
            (reuse && after != before) || original(table) != base + TargetRva)
        {
            hook.reset();
            return "cannot verify GameFrame hook after registration";
        }
        savedTable = table;
        savedOriginal = base + TargetRva;
        trampoline = after;
        return nullptr;
    }

    void Detach() { hook.reset(); }
};

// Only the prefix used by the inspected engine frame setup and server GameFrame.
struct GlobalsSample
{
    std::byte prefix[0x30];
    float curtime;
    std::byte beforeTick[0x10];
    std::int32_t tickcount;
    std::byte beforeInterval[0x0C];
    float interval;
};
static_assert(offsetof(GlobalsSample, curtime) == 0x30);
static_assert(offsetof(GlobalsSample, tickcount) == 0x44);
static_assert(offsetof(GlobalsSample, interval) == 0x54);
static_assert(sizeof(GlobalsSample) == 0x58);

// SetGlobals can replace the pointer or restore a placeholder between maps.
// Retain the verified module base only. Never reuse a previous sample address.
template<typename Reader>
bool ReadGlobals(std::uintptr_t serverBase, Reader read,
                 std::optional<std::uintptr_t> &address, GlobalsSample &sample)
{
    address.reset();
    std::uintptr_t candidate = 0;
    if (!serverBase || !read(serverBase + GlobalsSlotRva, candidate)) return false;
    address = candidate;
    if (!candidate || candidate == serverBase + DefaultGlobalsRva) return false;
    return read(candidate, sample);
}
}

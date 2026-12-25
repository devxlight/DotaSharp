#pragma once
#include <cstdint>

namespace game_frame
{
inline constexpr std::uint32_t Slot = 20;
inline constexpr std::uintptr_t TargetRva = 0x23D0330;

// Return the first reason for refusing this build, or nullptr on an exact match.
constexpr const char *Mismatch(std::uint32_t stamp, std::uint32_t size,
                               std::uintptr_t base, std::uintptr_t target)
{
    if (stamp != 0x6B2C2738) return "server.dll TimeDateStamp mismatch";
    if (size != 0x6CFC000) return "server.dll SizeOfImage mismatch";
    if (!base || target < base || target - base != TargetRva)
        return "server.dll GameFrame slot 20 target mismatch";
    return nullptr;
}
}

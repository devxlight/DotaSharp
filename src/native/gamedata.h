#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace gamedata
{
using Address = std::uintptr_t;
using Reader = std::function<bool(Address, void *, std::size_t)>;

struct Section
{
    std::uint32_t rva = 0, size = 0;
    bool Contains(Address offset, std::size_t bytes) const
    {
        return offset >= rva && bytes <= size && offset - rva <= size - bytes;
    }
};

struct Module
{
    Address base = 0;
    std::uint32_t stamp = 0, size = 0;
    Section code, data, constants;
};

struct Timers
{
    std::uint32_t slot = 0;
    Address target = 0, globals = 0, placeholder = 0;
    std::uint32_t timeOffset = 0, tickOffset = 0, intervalOffset = 0;
};

struct Entry
{
    std::string error;
    Address address = 0;
    std::uint32_t value = 0;
    bool field = false;
    bool independent = false;
};

struct Events
{
    Address object = 0, pointer = 0, managerTable = 0, eventTable = 0;
    Address methods[7]{};
    bool Valid(const Reader &read) const;
    bool Accepts(Address event, const Reader &read) const;
};

struct Result
{
    std::map<std::string, Entry> entries;
    std::string error;
    Timers timers;
    Events events;
    std::uint32_t mapNameOffset = 0;
    std::string mapNameError = "unresolved";
    std::string eventError = "unresolved";
};

std::string ReadMapName(Address globals, std::uint32_t offset, const Reader &read);
bool ReadMemory(Address address, void *out, std::size_t bytes);
bool Inspect(Address base, const Reader &read, Module &module);
Result Resolve(std::string_view text, const Module &engine, const Module &server,
               Address table, const Reader &read);
Result ResolveFile(const wchar_t *path, const Module &engine, const Module &server,
                   Address table, const Reader &read);
Result Load(Address plugin, Address server, Address table);
}

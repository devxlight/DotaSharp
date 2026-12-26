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

struct Entities
{
    Address consumer = 0, owner = 0, list = 0, table = 0;
    // The supported x64 layout is an ABI constraint. Reject different profiles.
    static constexpr unsigned listOffset = 16, shift = 9, mask = 0x7fff, stride = 112;
    static constexpr unsigned instance = 0, handle = 16, backlink = 16, designer = 32, flags = 48;
    static constexpr unsigned reject = 0x611;
};

struct Schema
{
    Module server;
    std::uint32_t stamp{}, size{}, factory{}, system{}, systemTable{}, global{}, scopeTable{}, builtinTable{};
    std::uint32_t globalMethod{}, findScope{}, ready{}, findClass{}, byId{}, byName{}, sizeMethod{};
    std::uint32_t cell{}, baseEntity{}, bindingSlot{}, helper{}, baseRtti{};
};

struct Wearables
{
    std::uint32_t declared{}, handle{}, collection{}, declaredSize{}, atomicSize{};
    std::uint32_t manipulator{}, grow{};
};

struct Result
{
    std::map<std::string, Entry> entries;
    std::string error;
    Timers timers;
    Events events;
    Entities entities;
    std::string entityError = "unresolved";
    std::uint32_t mapNameOffset = 0;
    std::string mapNameError = "unresolved";
    std::string eventError = "unresolved";
    Schema schema;
    std::string schemaError = "unresolved";
    Wearables wearables;
    std::string wearableError = "unresolved";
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

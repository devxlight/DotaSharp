#define NOMINMAX
#include <windows.h>
#include "gamedata.h"
#include "entities.h"
#include "schema_tests.h"
#include "wearable_tests.h"
#include <fstream>
#include <sstream>
#include <cassert>
#include <climits>
#include <cstring>
#include <initializer_list>
#include <iostream>

using namespace gamedata;

namespace
{
constexpr Module engine{0x200000, 1, 0x500, {0x100, 0x80}};
constexpr Module server{0x100000, 2, 0x400, {0x100, 0x80}, {0x300, 0x100}, {0x200, 0x100}};
constexpr Address table = server.base + 0x200;
const std::string profile = R"(dotasharp 1
build win64 engine2.dll 0x1 0x500 server.dll 0x2 0x400
frame_slot 0x2
frame_rva 0x110
globals_rva 0x300 0x1
default_rva 0x340 0x1
curtime 0xC 0x5
tickcount 0x4 0x6
interval 0x10 0x7
signature GameFrame server.dll 55 ?? 90
signature GlobalsAccess server.dll AF ?? ?? ?? ?? ?? ?? ??
signature SetGlobals server.dll B7 ?? ?? ?? ??
)";

std::string Change(std::string from, std::string to)
{
    auto pos = profile.find(from);
    assert(pos != std::string::npos);
    return std::string(profile).replace(pos, from.size(), to);
}

void TestMapName()
{
    constexpr Address globals = 0x10000, stringAddress = 0x20000;
    Address pointer = stringAddress;
    std::string name = "workshop/123/Dota_Test";
    size_t available = name.size() + 1;
    Reader read = [&](Address source, void *target, size_t count) {
        if (source == globals + 0x60 && count == sizeof(pointer))
        {
            std::memcpy(target, &pointer, count);
            return true;
        }
        if (source < stringAddress || source - stringAddress >= available || count != 1) return false;
        std::memcpy(target, name.c_str() + (source - stringAddress), 1);
        return true;
    };
    auto sample = [&] { return ReadMapName(globals, 0x60, read); };
    auto copy = sample();
    assert(copy == name);
    name[0] = 'W';
    assert(copy != name && sample() == name);
    assert(ReadMapName(globals, 0, read).empty());
    assert(ReadMapName(globals, 0x68, read).empty());
    assert(ReadMapName(UINTPTR_MAX, 0x60, read).empty());
    available = 3;
    assert(sample().empty());
    pointer = 0;
    assert(sample().empty());
    pointer = UINTPTR_MAX;
    assert(sample().empty());
    pointer = stringAddress;
    for (const char *bad : {"", " ", "bad\nname", "bad\xFF", "bad\"name"})
    {
        name = bad;
        available = name.size() + 1;
        assert(sample().empty());
    }
    name.assign(256, 'x');
    available = name.size() + 1;
    assert(sample().empty());
    name = "dota";
    available = name.size() + 1;
    assert(sample() == "dota");
}

void TestParticipants()
{
    using entities::Reason;
    unsigned char memory[0x11000]{};
    constexpr Entities layout{0x100, 0x108, 0x110, 0x180};
    constexpr Address root = 0x200, list = root + 16, chunk = 0x1000;
    constexpr Address instance = 0x500, text = 0x600;
    auto put = [&](Address at, auto value) {
        assert(at + sizeof(value) <= sizeof(memory));
        std::memcpy(memory + at, &value, sizeof(value));
    };
    put(layout.consumer, root);
    put(layout.owner, root);
    put(layout.list, list);
    put(root, layout.table);
    constexpr char hero[] = "npc_dota_hero_axe";
    std::memcpy(memory + text, hero, sizeof(hero));
    Address identity = 0, unreadable = 0, mutate = 0;
    auto setup = [&](unsigned index) {
        put(list + 8 * (index >> 9), chunk);
        identity = chunk + 112 * (index & 511);
        put(identity, instance);
        put(identity + 16, 0x40000000u | index);
        put(identity + 32, text);
        put(identity + 48, 0u);
        put(instance + 16, identity);
    };
    Reader read = [&](Address a, void *target, size_t size) {
        if (a == unreadable || size > sizeof(memory) || a > sizeof(memory) - size) return false;
        std::memcpy(target, memory + a, size);
        if (a == text && mutate) memory[mutate] ^= 1;
        return true;
    };
    auto lookup = [&](int index = 7) { return entities::Lookup(layout, index, read); };
    assert(lookup(-1).reason == Reason::Range && lookup(32767).reason == Reason::Range);
    assert(entities::Lookup({}, 7, read).reason == Reason::Disabled);
    assert(lookup().reason == Reason::Chunk);
    for (unsigned index : {0u, 511u, 512u, 32766u, 7u})
    {
        setup(index);
        auto result = lookup(index);
        assert(result.reason == Reason::Ok && result.handle == (0x40000000u | index));
        assert(!std::strcmp(result.ClassName(), "npc_dota_hero_axe"));
    }
    put(layout.owner, Address{0});
    assert(lookup().reason == Reason::Root);
    put(layout.owner, root);
    put(layout.list, list + 8);
    assert(lookup().reason == Reason::Root);
    put(layout.list, list);
    put(root, Address{0});
    assert(lookup().reason == Reason::Root);
    put(root, layout.table);
    put(identity, Address{0});
    assert(lookup().reason == Reason::Empty);
    setup(7);
    put(instance + 16, identity + 112);
    assert(lookup().reason == Reason::Backlink);
    setup(7);
    for (unsigned mask : {1u, 0x10u, 0x200u, 0x400u})
    {
        put(identity + 48, mask);
        assert(lookup().reason == Reason::Flags);
    }
    setup(7);
    put(identity + 16, 8u);
    assert(lookup().reason == Reason::Handle);
    setup(32766);
    put(identity + 16, 0xfffffffeu);
    assert(lookup(32766).reason == Reason::Handle);
    setup(7);
    for (Address cell : {layout.consumer, list, identity, instance + 16, text + 2})
    {
        unreadable = cell;
        assert(lookup().reason == Reason::Read);
    }
    unreadable = 0;
    // Change the serial only, then other parts of the observation during the string copy.
    for (Address cell : {identity + 18, identity + 32, identity + 48, instance + 16, list + 1, layout.owner})
    {
        mutate = cell;
        auto stale = lookup();
        assert(stale.reason == Reason::Changed && !stale.ClassName());
        memory[cell] ^= 1;
    }
    mutate = 0;
    static entities::World world;
    entities::Row rows[entities::World::batch]{};
    std::uint64_t now = 100;
    auto query = [&](int start, int count, const entities::Token *expected = nullptr) {
        return world.Query(layout, read, start, count, expected, rows, now);
    };
    auto capture = [&] {
        assert(query(7, 1) == 1);
        return rows[0].token;
    };
    auto valid = [&](const entities::Token &token) { return query(7, 1, &token) == 1; };
    assert(query(7, 1) < 0);
    world.BeginSession();
    assert(world.Query({}, read, 7, 1, nullptr, rows, now) < 0);
    assert(query(-1, 1) < 0 && query(32767, 1) < 0 && query(32766, 2) < 0);
    assert(query(0, 0) < 0 && query(0, 65) < 0 && query(0, INT_MAX) < 0);
    assert(query(0, 64) == 1 && rows[0].token.handle == 0x40000007);
    assert(query(64, 64) == 0 && query(1024, 64) == 0);
    memory[text] = 'X';
    assert(!std::strcmp(rows[0].name, hero));
    memory[text] = 'n';
    auto held = capture();
    assert(valid(held) && query(7, 2, &held) < 0);
    put(identity, Address{0});
    assert(!valid(held));
    setup(7);
    assert(!valid(held)); // Observed removal, even with an identical raw handle.
    held = capture();
    put(identity + 16, 0x40008007u);
    assert(!valid(held)); // Same index, name and instance, different serial.
    put(identity + 16, 0xffff8007u);
    held = capture();
    put(identity + 16, 7u); // 17-bit serial rolled over to zero.
    assert(query(0, 64) == 1 && !valid(held));
    put(identity + 16, held.handle);
    assert(!valid(held)); // A wrapped value observed again has a new revision.
    held = capture();
    now += entities::World::lifetimeMs - 1;
    assert(valid(held));
    ++now;
    assert(!valid(held)); // Same bits after an unobserved interval. Reads never extend lifetime.
    held = capture();
    unreadable = text;
    assert(!valid(held));
    unreadable = 0;
    assert(!valid(held));
    held = capture();
    mutate = identity + 18;
    assert(!valid(held));
    memory[mutate] ^= 1;
    mutate = 0;
    assert(!valid(held));
    held = capture();
    // Replace both system cells and the published list, preserving the chunk.
    auto replace = [&](Address system) {
        put(layout.consumer, system);
        put(layout.owner, system);
        put(layout.list, system + 16);
        put(system, layout.table);
        put(system + 16, chunk);
    };
    replace(0x800);
    assert(world.Refresh(layout, read));
    replace(root);
    assert(!valid(held));
    held = capture();
    mutate = layout.owner;
    assert(query(0, 64) < 0);
    memory[mutate] ^= 1;
    mutate = 0;
    assert(!valid(held));
    held = capture();
    world.EndMap();
    assert(query(7, 1) < 0);
    world.BeginMap();
    assert(!valid(held));
    held = capture();
    world.BeginMap();
    assert(!valid(held));
    world.EndSession();
    world.BeginSession();
    held = capture();
    world.EndSession();
    assert(query(7, 1) < 0);
    world.BeginSession();
    auto fresh = capture();
    assert(held.map == fresh.map && held.session != fresh.session && !valid(held) && valid(fresh));
    setup(32766);
    assert(query(32766, 1) == 1 && rows[0].token.handle == (0x40000000u | 32766));
    setup(7);
    entities::Participants p;
    auto victim = p.Resolve(true, 7, p.victim, layout, read, world);
    auto attacker = p.Resolve(false, 0, p.attacker, layout, read, world);
    assert(victim.ClassName() && !attacker.ClassName());
    assert(p.victim.values[0] == 1 && p.victim.values[1] == 0 && p.attacker.values[1] == 1);
    p.victim.values[0] = UINT64_MAX;
    p.victim.Record(Reason::Ok);
    assert(p.victim.values[0] == UINT64_MAX);
    put(identity + 32, Address{0});
    assert(lookup().reason == Reason::Name);
    put(identity + 32, text);
    for (unsigned char c : {0, 10, 255})
    {
        memory[text] = c;
        assert(lookup().reason == Reason::Name);
    }
    std::memset(memory + text, 'x', 256);
    assert(lookup().reason == Reason::Name);
    assert(!std::strcmp(victim.ClassName(), "npc_dota_hero_axe"));
    put(list, UINTPTR_MAX - 7);
    assert(lookup().reason == Reason::Read);
}

void TestEventResolver()
{
    Module image = server;
    image.size = 0x900;
    image.constants = {0x400, 0x400};
    image.data = {0x300, 0x100};
    const Address vtable = image.base + 0x400;
    unsigned char bytes[0x900]{};
    auto put = [&](unsigned at, auto value) { std::memcpy(bytes + at, &value, sizeof(value)); };
    unsigned char frame[]{0x55, 0x48, 0x90};
    unsigned char globals[]{0xAF, 0xCB, 1, 0, 0, 12, 4, 16};
    unsigned char fallback[]{0xB7, 0xEB, 1, 0, 0};
    unsigned char site[]{0x48,0x8D,0x0D,0,0,0,0,0x49,0x8B,4,0x38,0x45,0x8B,0x44,0x38,8,
                         0x48,0x85,0xC0,0x48,0x0F,0x45,0xD0,0x48,0x8B,5,0,0,0,0,0xFF,0x50,8};
    std::memcpy(bytes + 0x110, frame, sizeof(frame));
    std::memcpy(bytes + 0x130, globals, sizeof(globals));
    std::memcpy(bytes + 0x150, fallback, sizeof(fallback));
    std::memcpy(bytes + 0x15F, site, sizeof(site));
    put(0x162, 0x310 - 0x166);
    put(0x179, 0x310 - 0x17D);
    put(0x310, image.base + 0x440);
    put(0x318, image.base + 0x310);
    put(0x320, image.base + 0x500);
    auto type = [&](unsigned tableRva, unsigned locator, unsigned descriptor, const char *name) {
        put(tableRva - 8, image.base + locator);
        put(locator, 1);
        put(locator + 12, descriptor);
        put(locator + 20, locator);
        std::memcpy(bytes + descriptor + 16, name, std::strlen(name) + 1);
    };
    type(0x440, 0x660, 0x380, ".?AVCGameEventManager@@");
    type(0x500, 0x680, 0x3C0, ".?AVCGameEvent@@");
    for (auto slot : {3, 4, 5}) put(0x440 + slot * 8, image.base + 0x120);
    for (auto slot : {1, 7, 10, 31}) put(0x500 + slot * 8, image.base + 0x121);
    const auto timers = Change("0x400", "0x900");
    const std::string events = R"(event_layout 0x310 0x318 0x440 0x500
event_methods 0x120 0x120 0x120 0x121 0x121 0x121 0x121
event_site 0x15F 0x03 0x1A
event_signature server.dll 48 8D 0D ?? ?? ?? ?? 49 8B 04 38 45 8B 44 38 08 48 85 C0 48 0F 45 D0 48 8B 05 ?? ?? ?? ?? FF 50 08
)";
    unsigned char engineCode[0x80]{0x48, 0x8B, 0x40, 0x60, 0xC3};
    bool readable = true;
    Reader read = [&](Address a, void *target, size_t n) {
        if (a == engine.base + engine.code.rva && n == sizeof(engineCode))
        {
            if (!readable) return false;
            std::memcpy(target, engineCode, n);
            return true;
        }
        if (a < image.base || n > sizeof(bytes) || a - image.base > sizeof(bytes) - n) return false;
        std::memcpy(target, bytes + (a - image.base), n);
        return true;
    };
    auto resolve = [&](const std::string &text) { return Resolve(text, engine, image, vtable, read); };
    const std::string map = "map_name 0x60 0x100 0x3 engine2.dll 48 8B 40 ?? C3\n";
    auto checkIsolation = [&](const std::string &record) {
        auto result = resolve(timers + events + record);
        assert(!result.mapNameError.empty() && !result.mapNameOffset);
        assert(result.error.empty() && result.timers.target && result.eventError.empty() && result.events.Valid(read));
    };
    checkIsolation("");
    checkIsolation(map + map);
    checkIsolation("map_name bad");
    checkIsolation("map_name 0x68 0x100 0x3 engine2.dll 48 8B 40 ?? C3");
    checkIsolation("map_name 0x60 0x110 0x3 engine2.dll 48 8B 40 ?? C3");
    checkIsolation("map_name 0x60 0x100 0x4 engine2.dll 48 8B 40 ?? C3");
    readable = false;
    checkIsolation(map);
    readable = true;
    std::memcpy(engineCode + 16, engineCode, 5);
    checkIsolation(map);
    engineCode[16] = 0;
    // Populate a small synthetic server with the shipped signature patterns.
    image.code.size = 0x200;
    type(0x620, 0x6A0, 0x350, ".?AVCGameEntitySystem@@");
    std::ifstream input("gamedata/dota.gamedata");
    assert(input);
    std::string group = "entity_root 0x328 0x330 0x338 0x620 0x6A0 0x220\n";
    std::map<std::string, unsigned> sites{
        {"entity_victim",0x180}, {"entity_attacker",0x198}, {"entity_init",0x1B0},
        {"entity_publish",0x1E0}, {"entity_helper",0x220}, {"entity_name",0x280}};
    for (std::string line; std::getline(input, line);)
    {
        if (!line.starts_with("entity_") || line.starts_with("entity_root ")) continue;
        group += line + "\n";
        std::istringstream row(line);
        std::string key, module, token;
        row >> key >> module;
        if (key == "entity_layout") continue;
        unsigned at = sites.at(key);
        while (row >> token)
        {
            assert(at < 0x300);
            bytes[at++] = token == "??" ? 0 : static_cast<unsigned char>(std::stoul(token, nullptr, 16));
        }
    }
    auto relative = [&](int operand, int target) { put(operand, target - operand - 4); };
    for (int site : {0x180, 0x198})
    {
        relative(site + 3, 0x328);
        relative(site + 10, 0x220);
    }
    relative(0x1B0 + 18, 0x330);
    relative(0x1B0 + 25, 0x328);
    relative(0x1E0 + 24, 0x338);
    const auto all = timers + events + map;
    auto isolated = [&](const std::string &entityRecords) {
        auto result = resolve(all + entityRecords);
        assert(!result.entityError.empty() && !result.entities.consumer);
        assert(result.timers.target && result.events.Valid(read) && result.mapNameOffset == 0x60);
    };
    isolated("");
    isolated(group + group);
    isolated(group.substr(group.find("entity_layout")));
    isolated(group + "entity_unknown bad");
    auto malformed = group;
    malformed.replace(malformed.find("0x611"), 5, "0x610");
    isolated(malformed);
    for (auto offset : {0x183, 0x1A2, 0x1C2, 0x1F8, 0x224, 0x287, 0x618, 0x6A0, 0x360})
    {
        bytes[offset] ^= 1;
        isolated(group);
        bytes[offset] ^= 1;
    }
    std::memcpy(bytes + 0x2A0, bytes + 0x180, 22);
    isolated(group);
    std::memset(bytes + 0x2A0, 0, 22);
    for (const auto &other : {timers + events, timers + map, timers.substr(0, timers.find("frame_slot")) + events + map,
                              all + "map_name bad\n", all + "event_site bad\n", all + "frame_slot bad\n"})
    {
        auto result = resolve(other + group);
        assert(result.entityError.empty() && result.entities.consumer == image.base + 0x328);
    }
    const auto good = resolve(all + group);
    const std::string schemaRecords =
        "schema_module 0x3 0x1000 0x100 0x200 0x300 0x400 0x500 0x600\n"
        "schema_methods 0x110 0x120 0x130 0x140 0x150 0x160 0x170\n"
        "schema_binding 0x340 0x380 0x30 0x140 0x680\n";
    assert(resolve(all + group + schemaRecords).schemaError.empty());
    const std::string wearables =
        "wearable_types 0x800 0x900 0xa00 0x180 0x190\n"
        "wearable_vector 0x100 0x180\n";
    assert(resolve(all + group + schemaRecords + wearables).wearableError.empty());
    for (auto bad : {std::string{}, wearables + wearables, std::string("wearable_types bad\n"),
                     wearables.substr(0, wearables.find("wearable_vector")) + "wearable_vector 0x200 0x180\n"})
    {
        auto result = resolve(all + group + schemaRecords + bad);
        assert(!result.wearableError.empty() && !result.wearables.manipulator);
        assert(result.schemaError.empty() && result.entities.consumer && result.events.Valid(read) &&
               result.timers.target && result.mapNameOffset);
    }
    for (auto bad : {std::string{}, schemaRecords + schemaRecords, std::string("schema_module bad\n"),
                     schemaRecords.substr(0, schemaRecords.find("schema_binding"))})
    {
        auto result = resolve(all + group + bad);
        assert(!result.schemaError.empty() && !result.schema.system);
        assert(result.entities.consumer && result.events.Valid(read) && result.timers.target && result.mapNameOffset);
    }
    assert(resolve(timers + schemaRecords + "entity_root bad\n").schemaError.empty());
    assert(good.entityError.empty() && good.entities.table == image.base + 0x620);
    assert(good.mapNameError.empty() && good.mapNameOffset == 0x60);
    assert(good.error.empty() && good.eventError.empty() && good.timers.target);
    assert(good.events.Accepts(image.base + 0x320, read));
    assert(!good.events.Accepts(image.base + 0x310, read));
    for (auto broken : {timers.substr(0, timers.find("frame_slot")), timers + "frame_slot bad\n"})
    {
        auto result = resolve(broken + events);
        assert(!result.timers.target && result.events.Valid(read) && result.eventError.empty());
    }
    for (auto broken : {std::string{}, events + "event_site bad", events.substr(0, events.find("event_site"))})
    {
        auto result = resolve(timers + broken);
        assert(!result.eventError.empty() && !result.events.object && result.timers.target);
    }
    for (auto offset : {0x162, 0x179, 0x310, 0x318, 0x458, 0x508, 0x5F8, 0x660, 0x390})
    {
        bytes[offset] ^= 1;
        auto result = resolve(timers + events);
        assert(!result.eventError.empty() && !result.events.object && result.timers.target);
        bytes[offset] ^= 1;
    }
}

void TestResolver()
{
    unsigned char game[0x400]{}, host[0x500]{};
    auto put = [&](unsigned offset, std::initializer_list<unsigned char> bytes) {
        std::memcpy(game + offset, bytes.begin(), bytes.size());
    };
    put(0x110, {0x55, 0x48, 0x90});
    put(0x130, {0xAF, 0xCB, 1, 0, 0, 12, 4, 16});
    put(0x150, {0xB7, 0xEB, 1, 0, 0});
    put(0x360, {0x55, 0x48, 0x90}); // Matching bytes outside .text must be ignored.
    put(0x17E, {0x55, 0x48, 0x90}); // A match cannot cross the end of .text.
    put(0x160, {0xAB, 0xAB, 0xAB});
    host[0x17E] = 0xCA;
    host[0x17F] = 0xFE;

    bool readable = true;
    int reads = 0;
    auto read = [&](Address source, void *out, std::size_t n) {
        ++reads;
        assert(n == 0x80 && (source == server.base + 0x100 || source == engine.base + 0x100));
        if (!readable) return false;
        std::memcpy(out, (source == server.base + 0x100 ? game : host) + 0x100, n);
        return true;
    };
    auto resolve = [&](const std::string &text) { return Resolve(text, engine, server, table, read); };
    auto fail = [&](const std::string &text, const char *why) {
        const auto result = resolve(text);
        if (result.error.find(why) == std::string::npos)
            std::cerr << "Expected " << why << ", received " << result.error << std::endl;
        assert(result.error.find(why) != std::string::npos);
        assert(!result.timers.target && !result.timers.globals);
    };
    const auto missing = ResolveFile(L"build/missing/dota.gamedata", engine, server, table, read);
    assert(missing.error.find("missing") != std::string::npos && !missing.timers.target);
    fail("", "empty");
    fail(std::string(65537, 'x'), "oversized");
    fail(profile + '\0', "non-ASCII");
    fail(Change("dotasharp 1", "dotasharp 2"), "version");
    fail(Change("win64", "linux64"), "no matching");
    fail(Change("0x1 0x500", "0x3 0x500"), "no matching");
    fail(Change("0x500", "0x510"), "no matching");
    fail(Change("0x2 0x400", "0x3 0x400"), "no matching");
    fail(Change("0x400", "0x410"), "no matching");
    fail(Change("0x400", "0x100000000"), "malformed");
    fail(profile + profile.substr(profile.find("build")), "ambiguous");
    fail(profile + "bogus 0x2", "unknown");
    assert(reads == 0);

    const auto good = resolve(profile);
    assert(good.error.empty() && reads == 1);
    assert(good.timers.slot == 2 && good.timers.target == server.base + 0x110);
    assert(good.timers.globals == server.base + 0x300 && good.timers.placeholder == server.base + 0x340);
    assert(good.timers.timeOffset == 12 && good.timers.tickOffset == 4 && good.timers.intervalOffset == 16);
    assert(good.entries.at("frame_slot").address == table + 16);
    assert(resolve(Change("build win64", "build linux64 engine2.dll 0x1 0x500 server.dll 0x2 0x400\nbuild win64")).error.empty());

    fail(Change("frame_slot 0x2", ""), "missing");
    fail(profile + "frame_slot 0x2", "duplicate");
    fail(Change("frame_slot 0x2", "frame_slot 0x2z"), "malformed");
    fail(Change("frame_slot 0x2", "frame_slot 0x20"), "slot outside");
    fail(Change("0x110", "0x310"), "outside server code");
    fail(Change("0x110", "0x111"), "signature mismatch");
    fail(Change("0x300", "0x200"), "outside writable");
    fail(Change("0x300", "0x301"), "unaligned");
    fail(Change("0x340", "0x348"), "RIP-relative");
    fail(Change("0x300", "0x308"), "RIP-relative");
    fail(Change("0xC 0x5", "0xC 0x80"), "outside signature");
    fail(Change("0xC 0x5", "0xC 0x0"), "wildcard operand");
    fail(Change("0xC 0x5", "0xB 0x5"), "invalid field");
    fail(Change("0xC 0x5", "0x80 0x5"), "invalid field");
    fail(Change("0xC 0x5", "0x8 0x5"), "displacement mismatch");
    fail(Change("0xC 0x5", "0x4 0x6"), "overlapping");
    put(0x151, {0xAB, 1, 0, 0});
    fail(Change("0x340", "0x300"), "overlaps placeholder");
    put(0x151, {0xA3, 2, 0, 0});
    fail(Change("0x340", "0x3F8"), "placeholder outside");
    put(0x151, {0xEB, 1, 0, 0});
    fail(Change("signature GameFrame server.dll 55 ?? 90", ""), "missing");
    fail(profile + "signature GameFrame server.dll 55", "duplicate");
    fail(Change("GameFrame server.dll", "GameFrame engine2.dll"), "module");
    fail(Change("55 ?? 90", ""), "length");
    fail(Change("55 ?? 90", "55 ?X"), "malformed");
    fail(Change("55 ?? 90", "?? ??"), "all-wildcard");
    fail(Change("55 ?? 90", "55"), "ambiguous");
    fail(Change("55 ?? 90", "CA FE"), "not found");
    fail(Change("55 ?? 90", "AB AB"), "ambiguous"); // Overlapping matches count.
    readable = false;
    fail(profile, "unreadable");
    readable = true;

    auto optional = resolve(profile +
        "signature End engine2.dll CA FE\n"
        "signature Start engine2.dll 00 ??\n"
        "signature Other server.dll CA FE\n"
        "signature Typo missing.dll CA FE\n"
        "signature Bad engine2.dll XA\n"
        "signature Twice engine2.dll CA FE\nsignature Twice engine2.dll CA FE\n");
    assert(optional.error.empty() && optional.timers.target == good.timers.target);
    assert(optional.entries.at("End").address == engine.base + 0x17E);
    for (auto name : {"Start", "Other", "Typo", "Bad", "Twice"})
    {
        const auto &item = optional.entries.at(name);
        assert(item.independent && !item.error.empty() && !item.address);
    }
}

void TestImage()
{
    unsigned char buffer[0x1000]{};
    IMAGE_DOS_HEADER dos{};
    dos.e_magic = IMAGE_DOS_SIGNATURE;
    dos.e_lfanew = 0x80;
    IMAGE_NT_HEADERS64 nt{};
    nt.Signature = IMAGE_NT_SIGNATURE;
    nt.FileHeader.Machine = IMAGE_FILE_MACHINE_AMD64;
    nt.FileHeader.SizeOfOptionalHeader = sizeof(IMAGE_OPTIONAL_HEADER64);
    nt.FileHeader.NumberOfSections = 1;
    nt.OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR64_MAGIC;
    nt.OptionalHeader.SizeOfImage = sizeof(buffer);
    nt.OptionalHeader.SizeOfHeaders = 0x200;
    IMAGE_SECTION_HEADER section{};
    std::memcpy(section.Name, ".text", 5);
    section.VirtualAddress = 0x200;
    section.Misc.VirtualSize = 0x100;
    section.Characteristics = IMAGE_SCN_CNT_CODE | IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_EXECUTE;
    auto inspect = [&] {
        std::memcpy(buffer, &dos, sizeof(dos));
        std::memcpy(buffer + 0x80, &nt, sizeof(nt));
        std::memcpy(buffer + 0x80 + sizeof(nt), &section, sizeof(section));
        Module out;
        return Inspect(reinterpret_cast<Address>(buffer), ReadMemory, out);
    };
    assert(inspect());
    section.Misc.VirtualSize = 0xFFFFFFFF;
    assert(!inspect());
    section.Misc.VirtualSize = 0x100;
    section.Characteristics &= ~IMAGE_SCN_MEM_EXECUTE;
    assert(!inspect());
    section.Characteristics |= IMAGE_SCN_MEM_EXECUTE;
    nt.FileHeader.Machine = IMAGE_FILE_MACHINE_I386;
    assert(!inspect());
    nt.FileHeader.Machine = IMAGE_FILE_MACHINE_AMD64;
    dos.e_magic = 0;
    assert(!inspect());
}
}

int main()
{
    TestSchema();
    TestWearables();
    TestImage();
    TestResolver();
    TestMapName();
    TestParticipants();
    TestEventResolver();
}

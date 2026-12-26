#pragma once
#include "wearables.h"
#include <cassert>
#include <climits>

// No SDK objects or engine calls. The gameplay fields intentionally differ
// from 7052, including both embedded displacements and the vector offset.
inline void TestWearables()
{
    using namespace schema_reader;
    constexpr Module module{0x1000,3,0x3000,{0x100,0x400},{0x1000,0x2000},{0x500,0xb00}};
    constexpr Module game{0x5000,2,0xa000,{0x100,0xf00},{0x2000,0x8000},{0x1000,0x1000}};
    constexpr Schema profile{game,3,0x3000,0x100,0x1000,0x500,0x1800,0x600,0x700,
                             0x110,0x120,0x130,0x140,0x150,0x160,0x170,0x2000,0x2100,48,0x140,0x1860};
    constexpr gamedata::Wearables shapes{0x800,0x900,0xa00,0x180,0x190,0x300,0x600};
    static std::map<std::string, Address> types;
    types.clear();
    unsigned char mem[0x14000]{};
    auto put = [&](Address at, auto value) {
        assert(at + sizeof(value) <= sizeof(mem));
        std::memcpy(mem + at, &value, sizeof(value));
    };
    Address strings = 0xc000;
    auto label = [&](const std::string &name) {
        Address at = strings;
        strings += name.size() + 1;
        assert(strings < 0xf000);
        std::memcpy(mem + at, name.c_str(), name.size() + 1);
        return at;
    };
    Address missing{};
    bool changed = false;
    Reader read = [&](Address at, void *target, size_t length) {
        if (at == missing || length > sizeof(mem) || at > sizeof(mem) - length) return false;
        std::memcpy(target, mem + at, length);
        if (changed && at == 0x13000) put(at, 0x18001u);
        return true;
    };
    Calls api{
        [](Address) -> Address { return 0x2000; },
        [](Address) -> Address { return 0x3000; },
        [](Address, const char *name, Address &out) {
            auto it = types.find(name);
            out = it == types.end() ? 0 : it->second;
            return true;
        },
        [](Address at, int &size, unsigned char &alignment) {
            size = alignment = at == 0x29b8 ? 1 : 4;
            return true;
        }
    };
    put(0x7000, Address{0x2000});
    put(0x2000, Address{0x1500});
    put(0x1500 + 11*8, Address{0x1110});
    put(0x1500 + 13*8, Address{0x1120});
    put(0x1500 + 26*8, Address{0x1130});
    put(0x1600 + 2*8, Address{0x1140});
    put(0x1600 + 24*8, Address{0x1150});
    put(0x1600 + 25*8, Address{0x1160});
    put(0x1718, Address{0x1170});
    put(0x1818, Address{0x1180});
    put(0x1918, Address{0x1190});
    put(0x1a18, Address{0x1190});
    put(0x2800, Address{0x1600});
    put(0x3000, Address{0x1600});
    put(0x3108, Address{0x2800});
    std::memcpy(mem + 0x3008, "server.dll", 11);
    put(0x29b8, Builtin{0x1700,label("uint8"),0x2800,0,5,0,4,1});
    put(0x2a58, Builtin{0x1700,label("uint32"),0x2800,0,5,0,8,4});

    auto declare = [&](Address addr, const char *name, unsigned size, Address parent,
                       std::initializer_list<Field> fields, unsigned char align = 8) {
        ClassInfo c{};
        c.primary = types[name] = addr;
        c.scope = 0x3000;
        c.name = label(name);
        c.size = size;
        c.alignment = align;
        c.bases = parent ? 1 : 0;
        c.baseList = addr + 0x60;
        if (parent) put(c.baseList, Base{0,parent});
        c.fieldList = addr + 0x80;
        for (auto f : fields) put(c.fieldList + sizeof(Field) * c.fields++, f);
        put(addr, c);
    };
    declare(0x7100, "CBaseEntity", 128, 0, {{label("m_hOwnerEntity"),0x9800,64},
                                          {label("m_fEffects"),0x2a58,68}});
    declare(0x7200, "CBaseCombatCharacter", 256, 0x7100, {{label("m_hMyWearables"),0x9700,152},
                                                         {label("next"),0x2a58,176}});
    declare(0x7300, "CDOTA_BaseNPC_Hero", 320, 0x7200, {});
    declare(0x7400, "Axe", 336, 0x7300, {});
    declare(0x7500, "CEconEntity", 384, 0x7100, {{label("m_AttributeManager"),0x9100,160},
                                                {label("next"),0x2a58,288}});
    declare(0x7600, "IHasAttributes", 8, 0, {});
    put(0x7529, static_cast<unsigned char>(2));
    put(0x7570, Base{128,0x7600});
    declare(0x7700, "CEconWearable", 400, 0x7500, {});
    declare(0x7800, "CDOTAWearableItem", 408, 0x7700, {});
    declare(0x7900, "CAttributeContainer", 128, 0, {{label("m_Item"),0x9200,32},
                                                  {label("next"),0x2a58,112}}, 255);
    declare(0x7a00, "CEconItemView", 80, 0,
            {{label("m_iItemDefinitionIndex"),0x9300,16},{label("next"),0x2a58,20},
             {label("m_nOverrideStyle"),0x9400,33},{label("following"),0x29b8,34}}, 255);
    declare(0x7b00, "item_definition_index_t", 4, 0, {{label("m_Value"),0x2a58,0}}, 255);
    declare(0x7c00, "style_index_t", 1, 0, {{label("m_Value"),0x29b8,0}}, 255);
    auto declared = [&](Address addr, const char *name) {
        put(addr, Address{0x1800});
        put(addr+8, label(name));
        put(addr+16, Address{0x3000});
        put(addr+24, 0x505u);
        put(addr+32, types.at(name));
    };
    declared(0x9100, "CAttributeContainer");
    declared(0x9200, "CEconItemView");
    declared(0x9300, "item_definition_index_t");
    declared(0x9400, "style_index_t");
    declared(0x9500, "CEconWearable");
    declared(0x9900, "CBaseEntity");
    auto atomic = [&](Address addr, const char *name, Address element, bool vector) {
        put(addr, Address{0x1900} + (vector ? 0x100 : 0));
        put(addr+8, label(name));
        put(addr+16, Address{0x3000});
        put(addr+24, vector ? 0x204u : 0x104u);
        put(addr+0x2c, vector ? 0x80018u : 0x40004u);
        put(addr+0x30, element);
    };
    atomic(0x9600, "CHandle< CEconWearable >", 0x9500, false);
    atomic(0x9700, "CNetworkUtlVectorBase< CHandle< CEconWearable > >", 0x9600, true);
    atomic(0x9800, "CHandle< CBaseEntity >", 0x9900, false);
    put(0x9738, Address{0x5300});
    put(0x9740, 4u);
    std::memcpy(mem+0x5300, "\x40\x55\x56\x41\x57\x48\x83\xec\x20\x4d\x63\xf9\x48\x8b\xea\x49\x63\xf0\x83\xf9\x06", 21);
    std::memcpy(mem+0x531b, "\x48\x63\xc1\x48\x8d\x15", 6);
    put(0x5321, -0x325);
    std::memcpy(mem+0x5325, "\x8b\x8c\x82", 3);
    put(0x5328, 0x41cu);
    std::memcpy(mem+0x532c, "\x48\x03\xca\xff\xe1\x48\x63\x45\x00", 9);
    std::memcpy(mem+0x5348, "\x48\x8b\x45\x08\x48\x8d\x04\xb0", 8);
    std::memcpy(mem+0x53f4, "\x8b\xd6\x48\x8b\xcd\xe8", 6);
    put(0x53fa, 0x500-0x3fe);
    put(0x541c, 0x331u);
    put(0x5420, 0x348u);
    put(0x5434, 0x3f4u);
    mem[0x5525] = 0xe8;
    put(0x5526, 0x600-0x52a);
    std::memcpy(mem+0x561c, "\x8b\x41\x10\x48\x89\x74\x24\x48\x8b\x31\x41\x03\xf7\x3b\xf0", 15);

    std::memcpy(mem+0x5140, "\x48\x8b\x02\x48\x89\x01\x48\x8b\xc1\xc3", 10);
    auto bind = [&](Address table, Address locator, Address rtti, const char *name, int fn, int desc) {
        put(table-8, locator);
        put(locator, 1u);
        put(locator+12, unsigned(rtti-0x5000));
        put(locator+16, 0x1840u);
        put(locator+20, unsigned(locator-0x5000));
        std::memcpy(mem+rtti+16, name, std::strlen(name)+1);
        put(table+0x180, Address(fn));
        std::memcpy(mem+fn, "\x40\x53\x48\x83\xec\x20\x48\x8b\xda\x48\x8d\x15\0\0\0\0"
                            "\x48\x8b\xcb\xe8\0\0\0\0\x48\x8b\xc3\x48\x83\xc4\x20\x5b\xc3", 33);
        put(fn+12, desc-fn-16);
        put(fn+20, 0x5140-fn-24);
    };
    bind(0x6100,0x6800,0xb000,".?AVAxe@@",0x5100,0x7400);
    bind(0x6400,0x6820,0xb080,".?AVCDOTAWearableItem@@",0x5180,0x7800);
    put(0x6848, 1u);
    put(0x684c, 0x18a0u);
    put(0x68a0, 0x1860u);
    put(0x6860, 0x6100u);
    put(0x686c, UINT32_MAX);
    std::memcpy(mem+0xb110, ".?AVCBaseEntity@@", sizeof(".?AVCBaseEntity@@"));

    constexpr entities::Layout entitiesLayout{0x10000,0x10008,0x10010,0x6000};
    put(0x10000, Address{0x10100});
    put(0x10008, Address{0x10100});
    put(0x10010, Address{0x10110});
    put(0x10100, Address{0x6000});
    put(0x10110, Address{0x10800});
    auto spawn = [&](unsigned index, Address object, Address table, const char *name) {
        Address identity = 0x10800 + index * 112;
        put(identity, object);
        put(identity+16, 0x8000u + index);
        put(identity+32, label(name));
        put(object, table);
        put(object+16, identity);
    };
    spawn(0,0x11000,0x6100,"npc_dota_hero_axe");
    spawn(1,0x12000,0x6400,"dota_item_wearable");
    put(0x11098, 1);
    put(0x110a0, Address{0x13000});
    put(0x110a8, 4);
    put(0x13000, 0x8001u);
    put(0x12040, 0x8000u);
    put(0x120d0, 4133u);
    mem[0x120e1] = 255;

    static entities::World world;
    world.BeginSession();
    entities::Row row{};
    assert(world.Query(entitiesLayout, read, 0, 1, nullptr, &row, 100) == 1);
    Runtime runtime(profile, module, read, api);
    assert(!runtime.Open(0x1100));
    WearableReader reader(runtime, shapes);
    WearableRow rows[WearableReader::limit]{};
    int n = -1;
    auto probe = [&] { return reader.Read(world, entitiesLayout, row.token, rows, n, [] { return 101; }); };
    auto reject = [&](const char *why = nullptr) {
        rows[0] = {};
        const char *error = probe();
        assert(error && *error && n == 0 && !rows[0].handle);
        assert(!why || !std::strcmp(why, error));
    };
    assert(!probe() && n == 1);
    assert(rows[0].handle == 0x8001 && rows[0].owner == 0x8000 && rows[0].definition == 4133 &&
           rows[0].style == 255 && !std::strcmp(rows[0].name,"dota_item_wearable"));
    put(0x11098, 0);
    assert(!probe() && !n);
    for (int bad : {-1,5,65,INT_MAX})
    {
        put(0x11098, bad);
        put(0x110a8, bad == 65 ? 65 : 4);
        reject("invalid wearable count or capacity");
    }
    put(0x11098, 1);
    for (int bad : {-1,0,1025})
    {
        put(0x110a8, bad);
        reject("invalid wearable count or capacity");
    }
    put(0x110a8, 4);
    for (Address bad : std::array<Address,3>{0,0x13001,UINTPTR_MAX-3})
    {
        put(0x110a0, bad);
        reject("invalid wearable storage");
    }
    put(0x110a0, Address{0x13000});
    put(0x11098, 2);
    put(0x13004, 0x8001u);
    reject("duplicate wearable handle");
    put(0x13004, 0x18001u);
    reject("stale wearable handle");
    put(0x13004, UINT32_MAX);
    reject("invalid wearable handle");
    put(0x11098, 1);
    changed = true;
    reject("hero or wearable vector changed during read");
    changed = false;
    reject("stale wearable handle");
    put(0x13000, 0x8001u);
    put(0x12040, 0x18000u);
    reject("wearable owner mismatch");
    put(0x12040, 0x8000u);
    for (Address at : {0x11098,0x13000,0x12040,0x120d0,0x120e1,0x9700,0x7800})
    {
        missing = at;
        reject();
    }
    missing = 0;
    for (Address at : {0x1818,0x1918,0x1a18,0x534f,0x561e,0x541c,0x5525,0x9738,0x9740,0x9748,
                       0x972c,0x972e,0x9630,0x9920,0x9518,0x982c,0x7290,0x7590,0x7990,0x7a90,
                       0x7ab0,0x7ad0,0x7af0,0x7c90,0x9420,0x29b8,0x2a58,0x7529,0x7570,0x5180})
    {
        mem[at] ^= 1;
        reject();
        mem[at] ^= 1;
    }
    types.erase("CEconItemView");
    reject("invalid m_Item");
    types["CEconItemView"] = 0x7a00;
    assert(!probe() && n == 1);
    world.EndMap();
    reject("stale hero");
    world.EndSession();
}

#pragma once
#include "schema_reader.h"
#include <cassert>

inline void TestSchema()
{
    using namespace schema_reader;
    constexpr Module module{0x1000, 3, 0x3000, {0x100,0x400}, {0x1000,0x2000}, {0x500,0xb00}};
    constexpr Module game{0x5000, 2, 0x4000, {0x100,0x400}, {0x2000,0x2000}, {0x500,0xb00}};
    constexpr Schema profile{game, 3,0x3000,0x100,0x1000,0x500,0x1800,0x600,0x700,
                             0x110,0x120,0x130,0x140,0x150,0x160,0x170,0x2000,0x2100,48,0x140,0x860};
    unsigned char mem[0xc000]{};
    auto put = [&](Address at, auto value) {
        assert(at + sizeof(value) <= sizeof(mem));
        std::memcpy(mem + at, &value, sizeof(value));
    };
    auto label = [&](Address at, const char *name) {
        std::memcpy(mem + at, name, std::strlen(name) + 1);
    };
    Address missing = 0;
    bool replace = false;
    Reader read = [&](Address at, void *target, size_t length) {
        if (at == missing || length > sizeof(mem) || at > sizeof(mem) - length) return false;
        std::memcpy(target, mem + at, length);
        if (replace && at == 0xa040) put(0x9810, 0x10000u);
        return true;
    };
    Calls api{
        [](Address factory) -> Address { return factory == 0x1100 ? 0x2000 : 0; },
        [](Address system) -> Address { return system == 0x2000 ? 0x3000 : 0; },
        [](Address scope, const char *name, Address &out) {
            if (scope != 0x3000) return false;
            out = !std::strcmp(name, "CBaseEntity") ? 0x7100 :
                  !std::strcmp(name, "Unit") ? 0x7200 : 0;
            return true;
        },
        [](Address, int &size, unsigned char &align) { size = 4; align = 4; return true; }
    };
    put(0x7000, Address{0x2000});
    put(0x2000, Address{0x1500});
    put(0x1500 + 11*8, Address{0x1110});
    put(0x1500 + 13*8, Address{0x1120});
    put(0x1500 + 26*8, Address{0x1130});
    put(0x1600 + 2*8, Address{0x1140});
    put(0x1600 + 24*8, Address{0x1150});
    put(0x1600 + 25*8, Address{0x1160});
    put(0x1700 + 3*8, Address{0x1170});
    put(0x2800, Address{0x1600});
    put(0x3000, Address{0x1600});
    put(0x3108, Address{0x2800});
    label(0x3008, "server.dll");
    label(0x8000, "CBaseEntity");
    label(0x8040, "Unit");
    label(0x8080, "m_iHealth");
    label(0x80c0, "int32");
    ClassInfo parent{};
    parent.primary = 0x7100;
    parent.name = 0x8000;
    parent.size = 128;
    parent.fields = 1;
    parent.alignment = 8;
    parent.fieldList = 0x7400;
    parent.scope = 0x3000;
    put(0x7100, parent);
    ClassInfo unit{};
    unit.primary = 0x7200;
    unit.name = 0x8040;
    unit.size = 256;
    unit.alignment = 8;
    unit.bases = 1;
    unit.baseList = 0x7300;
    unit.scope = 0x3000;
    put(0x7200, unit);
    put(0x7300, Base{0,0x7100});
    constexpr Address builtin = 0x2800 + 0x118 + 7 * 0x28;
    put(builtin, Builtin{0x1700,0x80c0,0x2800,0,5,0,7,4});
    put(0x7400, Field{0x8080,builtin,64});
    Runtime runtime(profile, module, read, api);
    assert(runtime.Open(0x1101));
    auto wrong = module;
    ++wrong.stamp;
    assert(Runtime(profile, wrong, read, api).Open(0x1100));
    wrong = module;
    ++wrong.size;
    assert(Runtime(profile, wrong, read, api).Open(0x1100));
    for (Address cell : {0x7000,0x2000,0x1568,0x1610,0x16c0,0x16c8,0x1718,0x3108,0x3008,0x7100})
    {
        mem[cell] ^= 1;
        assert(runtime.Open(0x1100));
        mem[cell] ^= 1;
    }
    auto bad = api;
    bad.create = [](Address) -> Address { return 0; };
    assert(Runtime(profile, module, read, bad).Open(0x1100));
    bad = api;
    bad.scope = [](Address) -> Address { return 0x2800; };
    assert(Runtime(profile, module, read, bad).Open(0x1100));
    bad = api;
    bad.find = [](Address, const char *, Address &out) { out = 0x7100; return true; };
    assert(Runtime(profile, module, read, bad).Open(0x1100));
    assert(!runtime.Open(0x1100));
    Description d;
    auto resolve = [&] { return runtime.Resolve("Unit", "m_iHealth", d); };
    assert(!resolve() && d.declaring == "CBaseEntity" && d.offset == 64 && d.size == 4 && d.type == "int32");
    assert(runtime.Resolve("Other", "m_iHealth", d) && runtime.Resolve("Unit", "bad", d));
    assert(runtime.Resolve("Unit", "nested.m_iHealth", d));
    put(0x7300, Base{8,0x7100});
    assert(!resolve() && d.offset == 72);
    put(0x7300, Base{136,0x7100});
    assert(resolve());
    put(0x7300, Base{0,0x7200});
    assert(resolve());
    put(0x7300, Base{0,0x7100});
    put(0x7229, (unsigned char)2);
    assert(resolve());
    put(0x7200, unit);
    put(0x7220, 60u);
    assert(resolve());
    put(0x7200, unit);
    put(0x7238, UINTPTR_MAX);
    assert(resolve());
    put(0x7200, unit);
    std::memset(mem + 0x8080, 'x', 128);
    assert(resolve());
    label(0x8080, "m_iHealth");
    label(0x80c0, "int32");
    put(0x7124, (unsigned short)4096);
    assert(resolve());
    put(0x7100, parent);
    put(0x7224, (unsigned short)1);
    put(0x7230, parent.fieldList);
    assert(resolve());
    put(0x7200, unit);
    for (unsigned offset : {1u,126u,128u,UINT32_MAX})
    {
        put(0x7410, offset);
        assert(resolve());
    }
    put(0x7410, 64u);
    for (unsigned char category : {1,2,3,4,5,6})
    {
        put(builtin + 24, category);
        assert(resolve());
    }
    put(builtin + 24, (unsigned char)0);
    for (Address cell : std::array<Address,10>{0x7250,0x7208,0x7408,0x80c0,builtin,builtin+16,
                                               builtin+24,builtin+25,builtin+32,builtin+36})
    {
        mem[cell] ^= 1;
        assert(resolve());
        mem[cell] ^= 1;
    }
    bad = api;
    bad.size = [](Address, int &size, unsigned char &align) { size = 4; align = 2; return true; };
    Runtime misaligned(profile, module, read, bad);
    assert(!misaligned.Open(0x1100) && misaligned.Resolve("Unit", "m_iHealth", d));

    // Synthetic identity, instance, primary MSVC RTTI and direct binding thunk.
    static entities::World world;
    world.BeginSession();
    constexpr entities::Layout entitiesLayout{0x9000,0x9008,0x9010,0x5500};
    put(0x9000, Address{0x9100});
    put(0x9008, Address{0x9100});
    put(0x9010, Address{0x9110});
    put(0x9100, Address{0x5500});
    put(0x9110, Address{0x9800});
    put(0x9800, Address{0xa000});
    put(0x9810, 0x8000u);
    put(0x9820, Address{0x8040});
    put(0xa010, Address{0x9800});
    put(0xa000, Address{0x5600});
    put(0xa040, 317);
    put(0x55f8, Address{0x5800});
    put(0x5800, 1u);
    put(0x580c, 0x2600u);
    put(0x5810, 0x820u);
    put(0x5828, 2u);
    put(0x582c, 0x840u);
    put(0x5844, 0x860u);
    put(0x5860, 0x2640u);
    put(0x586c, UINT32_MAX);
    label(0x7650, ".?AVCBaseEntity@@");
    put(0x5814, 0x800u);
    label(0x7610, ".?AVUnit@@");
    put(0x5780, Address{0x5100});
    unsigned char thunk[]{0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xda,0x48,0x8d,0x15,0,0,0,0,
                          0x48,0x8b,0xcb,0xe8,0,0,0,0,0x48,0x8b,0xc3,0x48,0x83,0xc4,0x20,0x5b,0xc3};
    unsigned char helper[]{0x48,0x8b,0x02,0x48,0x89,0x01,0x48,0x8b,0xc1,0xc3};
    std::memcpy(mem + 0x5100, thunk, sizeof(thunk));
    put(0x510c, 0x7200 - 0x5110);
    put(0x5114, 0x5140 - 0x5118);
    std::memcpy(mem + 0x5140, helper, sizeof(helper));
    entities::Row row{};
    assert(world.Query(entitiesLayout, read, 0, 1, nullptr, &row, 100) == 1);
    Cache cache;
    int value{};
    auto health = [&] {
        return runtime.ReadHealth(world, entitiesLayout, row.token, cache, value, [] { return 101; });
    };
    assert(health() == 1 && value == 317);
    put(0x7220, 60u);
    assert(health() == 0);
    put(0x7200, unit);
    put(0xa040, 0);
    assert(health() == 1 && value == 0);
    for (Address at : {0x7614,0x5800,0x5844,0x5868,0x5780,0x5100,0x510c,0x5114,0x5140,0x7410})
    {
        mem[at] ^= 1;
        assert(health() == 0);
        mem[at] ^= 1;
    }
    missing = 0xa040;
    assert(health() == 0);
    missing = 0;
    put(0x7229, (unsigned char)0);
    cache = {};
    assert(health() == 0); // Valid named class outside the entity hierarchy.
    put(0x7200, unit);
    label(0x8100, "uint32");
    put(builtin + 40, Builtin{0x1700,0x8100,0x2800,0,5,0,8,4});
    put(0x7408, builtin + 40);
    assert(!resolve() && d.type == "uint32" && health() == 0);
    put(0x7408, builtin);
    assert(health() == 1);
    replace = true;
    value = 77;
    assert(health() == -1 && value == 77 && health() == -1);
}

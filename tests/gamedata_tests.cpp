#define NOMINMAX
#include <windows.h>
#include "gamedata.h"
#include <cassert>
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
    TestImage();
    TestResolver();
}

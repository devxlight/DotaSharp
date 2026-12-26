#include "hosting.h"
#include <cstdio>
#include <cstring>

static int messages, loads, unloads, collections;
static char last[512];
static void Log(const char *line) noexcept
{
    puts(line);
    if (strstr(line, "HelloPlugin 1.0.0 loaded.")) ++loads;
    if (strstr(line, "HelloPlugin 1.0.0 unloaded.")) ++unloads;
    if (strstr(line, "HelloPlugin load context collected.")) ++collections;
    strcpy_s(last, line);
    if (strstr(line, "running on .NET 10."))
        ++messages;
}

static hosting::Dispatch dispatch;
static int registrations;
static const char *ConsoleCall(int op, const char *, const char *, const char *, hosting::Dispatch callback) noexcept
{
    if (op < 5) { ++registrations; dispatch = callback; }
    if (op == 5) --registrations;
    return op == 6 ? "Hello" : "";
}

static int Query(int, int, const entities::Token *, entities::Row *) noexcept { return -1; }
static int Health(const entities::Token *, int *) noexcept { return 0; }
static int Wearables(const entities::Token *, schema_reader::WearableRow *, int, char *, int) noexcept { return -1; }

int main()
{
    hosting::Start(Log, "test", ConsoleCall, Query);
    if (!strstr(hosting::Status(), "ABI mismatch") || registrations) return 15;
    hosting::Start(Log, "test", ConsoleCall, Query, Health);
    if (!strstr(hosting::Status(), "ABI mismatch") || registrations) return 16;
    char large[8192];
    memset(large, 'x', sizeof(large));
    large[sizeof(large) - 1] = 0;
    for (int i = 1; i <= 3; ++i)
    {
        hosting::Start(Log, "test", ConsoleCall, Query, Health, Wearables);
        if (registrations != 2 || !dispatch) return 11;
        const char *args[]{"ds_hello", "Dota server"};
        dispatch(args[0], -1, 2, args);
        if (!strstr(last, "Hello, Dota server!")) return 12;
        if (messages != i || !strstr(hosting::Status(), "ABI 9"))
            return 1;
        if (hosting::GameNotification(1, 3, 0, 7, nullptr, "worldspawn", "npc_dota_hero_axe")) return 14;
        if (hosting::ServerEvent(hosting::Event::MapStart, 0, "dota") ||
            hosting::ServerEvent(hosting::Event::Tick, 0.033) ||
            hosting::ServerEvent(hosting::Event::MapEnd)) return 13;
        if (hosting::Ping("") || strcmp(last, "[Info] pong"))
            return 2;
        if (hosting::Ping("100% \xE7\x95\x8C") || strcmp(last, "[Info] pong 100% \xE7\x95\x8C"))
            return 3;
        if (hosting::Ping(large) || !strstr(last, "[Warning]"))
            return 4;
        if (hosting::Ping("\xFF") != 2 || hosting::Ping("recovered") || !strstr(last, "pong recovered"))
            return 5;
        if (hosting::Plugins("list") || !strstr(last, "HelloPlugin: HelloPlugin") ||
            hosting::Plugins("reload HelloPlugin") || loads != 2 * i)
            return 9;
        if (!hosting::Stop(Log) || strcmp(hosting::Status(), "inactive") || hosting::Ping("") != 3)
            return 6;
        if (hosting::ServerEvent(hosting::Event::Tick, 0.033) != 3 ||
            registrations || unloads != loads || collections != loads || hosting::Plugins("list") != 3)
            return 10;
    }
    if (remove("DotaSharp.Core.runtimeconfig.json"))
        return 7;
    hosting::Start(Log, "test");
    return strstr(hosting::Status(), "cannot access DotaSharp.Core.runtimeconfig.json") ? 0 : 8;
}

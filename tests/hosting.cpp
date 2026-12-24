#include "hosting.h"
#include <cstdio>
#include <cstring>

static int messages;
static char last[512];
static void Log(const char *line) noexcept
{
    puts(line);
    strcpy_s(last, line);
    if (strstr(line, "running on .NET 10."))
        ++messages;
}

int main()
{
    char large[8192];
    memset(large, 'x', sizeof(large));
    large[sizeof(large) - 1] = 0;
    for (int i = 1; i <= 3; ++i)
    {
        hosting::Start(Log, "test");
        if (messages != i || !strstr(hosting::Status(), "ABI 2"))
            return 1;
        if (hosting::Ping("") || strcmp(last, "[Info] pong"))
            return 2;
        if (hosting::Ping("100% \xE7\x95\x8C") || strcmp(last, "[Info] pong 100% \xE7\x95\x8C"))
            return 3;
        if (hosting::Ping(large) || !strstr(last, "[Warning]"))
            return 4;
        if (hosting::Ping("\xFF") != 2 || hosting::Ping("recovered") || !strstr(last, "pong recovered"))
            return 5;
        if (!hosting::Stop(Log) || strcmp(hosting::Status(), "inactive") || hosting::Ping("") != 3)
            return 6;
    }
    if (remove("DotaSharp.Core.runtimeconfig.json"))
        return 7;
    hosting::Start(Log, "test");
    return strstr(hosting::Status(), "cannot access DotaSharp.Core.runtimeconfig.json") ? 0 : 8;
}

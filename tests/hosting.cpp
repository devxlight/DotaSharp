#include "hosting.h"
#include <cstdio>
#include <cstring>

static int messages;
static void Log(const char *line) noexcept
{
    puts(line);
    if (strstr(line, "running on .NET 10."))
        ++messages;
}

int main()
{
    for (int i = 1; i <= 2; ++i)
    {
        hosting::Start(Log);
        if (messages != i || strncmp(hosting::Status(), "active", 6))
            return 1;
        hosting::Stop(Log);
        if (strcmp(hosting::Status(), "inactive"))
            return 2;
    }
    if (remove("DotaSharp.Core.runtimeconfig.json"))
        return 3;
    hosting::Start(Log);
    return strstr(hosting::Status(), "cannot access DotaSharp.Core.runtimeconfig.json") ? 0 : 4;
}

// Adapted from AlliedModders' public domain Source 2 sample.
#include <stdio.h>
#define NOMINMAX
#include <windows.h>
#include <charconv>
#include <map>
#include <string>
#include <ISmmPlugin.h>
#include <icvar.h>
#include "version_gen.h"
#include "hosting.h"
#include "console.h"

static void LogLine(const char *line) noexcept;

class DotaSharp final : public ISmmPlugin
{
public:
    bool Load(PluginId id, ISmmAPI *ismm, char *error, size_t maxlen, bool late) override;
    bool Unload(char *, size_t) override
    {
        // Metamod unregisters commands tracked by META_CONVAR_REGISTER.
        return hosting::Stop(LogLine);
    }

    const char *GetAuthor() override { return "devxlight"; }
    const char *GetName() override { return "dotasharp"; }
    const char *GetDescription() override { return "DotaSharp native plugin for Dota 2"; }
    const char *GetURL() override { return "https://github.com/devxlight/DotaSharp"; }
    const char *GetLicense() override { return "Undecided"; }
    const char *GetVersion() override { return "0.1.0 (git " DS_COMMIT ")"; }
    const char *GetDate() override { return __DATE__; }
    const char *GetLogTag() override { return "DotaSharp"; }
};

DotaSharp g_DotaSharp;
PLUGIN_EXPOSE(DotaSharp, g_DotaSharp);

static void LogLine(const char *line) noexcept
{
    META_CONPRINTF("[DotaSharp] %s\n", line);
}

CON_COMMAND_F(ds_dotnet, "Print the DotaSharp hosting status.", FCVAR_NONE)
{
    LogLine(hosting::Status());
}

CON_COMMAND_F(ds_ping, "Send text to DotaSharp.Core.", FCVAR_NONE)
{
    int result = hosting::Ping(args.ArgS());
    if (result != 0)
        META_CONPRINTF("[DotaSharp] ds_ping failed (status %d). Check ds_dotnet.\n", result);
}

CON_COMMAND_F(ds_plugins, "Manage DotaSharp plugins: list | load | unload | reload", FCVAR_NONE)
{
    int result = hosting::Plugins(args.ArgS());
    if (result != 0)
        META_CONPRINTF("[DotaSharp] ds_plugins failed (status %d). Check ds_dotnet.\n", result);
}

static void PrintVersion()
{
    META_CONPRINTF("[DotaSharp] loaded %s\n", g_DotaSharp.GetVersion());
}

CON_COMMAND_F(ds_version, "Print the DotaSharp version and commit.", FCVAR_NONE)
{
    PrintVersion();
}

bool DotaSharp::Load(PluginId id, ISmmAPI *ismm, char *error, size_t maxlen, bool late)
{
    PLUGIN_SAVEVARS();
    ICvar *cvar = nullptr;
    GET_V_IFACE_CURRENT(GetEngineFactory, cvar, ICvar, CVAR_INTERFACE_VERSION);
    g_pCVar = cvar;
    META_CONVAR_REGISTER(FCVAR_RELEASE | FCVAR_GAMEDLL);
    PrintVersion();
    plugin_console::mainThread = GetCurrentThreadId();
    hosting::Start(LogLine, GetVersion(), plugin_console::Call);
    return true;
}

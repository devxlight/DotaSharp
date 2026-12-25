// Adapted from AlliedModders' public domain Source 2 sample.
#include <stdio.h>
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <optional>
#include "simulation.h"
#include <charconv>
#include <map>
#include <string>
#include <ISmmPlugin.h>
#include <engine2/isource2server.h>
#include <icvar.h>
#include "version_gen.h"
#include "hosting.h"
#include "console.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;

class DotaSharp final : public ISmmPlugin, public IMetamodListener
{
    using FrameHook = KHook::Virtual<ISource2Server, void, bool, bool, bool>;
    std::optional<FrameHook> frame;
    const CGlobalVars *globals = nullptr;
    SimulationClock clock;
    bool active = false, inMap = false, ended = false, warned = false, verified = false;

    void StartMap(const char *name)
    {
        inMap = true;
        ended = warned = verified = false;
        clock = {};
        hosting::ServerEvent(hosting::Event::MapStart, 0, name ? name : "");
    }

    void OnLevelInit(const char *name, const char *, const char *, const char *, bool, bool) override
    {
        if (active && GetCurrentThreadId() == plugin_console::mainThread) StartMap(name);
    }

    void OnLevelShutdown() override
    {
        if (!active || GetCurrentThreadId() != plugin_console::mainThread) return;
        ended = true;
        if (inMap) hosting::ServerEvent(hosting::Event::MapEnd);
        inMap = false;
        clock = {};
    }

    void Tick(bool simulating)
    {
        if (GetCurrentThreadId() != plugin_console::mainThread || !active || ended) return;
        if (!simulating) return;

        // Metamod already cached this pointer. Never invoke IVEngineServer's
        // GetServerGlobals or dereference the candidate pointer directly.
        CGlobalVarsBase sample;
        SIZE_T bytes = 0;
        double delta = -1;
        bool readable = globals && ReadProcessMemory(GetCurrentProcess(), globals, &sample, sizeof(sample), &bytes)
            && bytes == sizeof(sample);
        if (readable)
            delta = clock.Observe(sample.tickcount, sample.curtime, sample.m_flIntervalPerTick);
        if (delta < 0)
        {
            clock = {};
            if (!warned)
            {
                if (!readable) LogLine("Server globals unavailable. Timers suspended.");
                else
                {
                    char line[160];
                    std::snprintf(line, sizeof(line), "Invalid server clock: tick=%d time=%g interval=%g. Timers suspended.",
                                  sample.tickcount, sample.curtime, sample.m_flIntervalPerTick);
                    LogLine(line);
                }
            }
            warned = true;
            return;
        }
        if (delta == 0) return;
        if (!inMap)
        {
            // A late Metamod load missed level init. No map name is available.
            auto previous = clock;
            StartMap("");
            clock = previous;
            return;
        }
        if (!verified)
        {
            LogLine("Server simulation clock advancing.");
            verified = true;
        }
        hosting::ServerEvent(hosting::Event::Tick, delta);
    }

    KHook::Return<void> AfterFrame(ISource2Server *, bool simulating, bool, bool)
    {
        Tick(simulating);
        return { KHook::Action::Ignore };
    }

public:
    bool Load(PluginId id, ISmmAPI *ismm, char *error, size_t maxlen, bool late) override;
    bool Unload(char *, size_t) override
    {
        active = false;
        if (!hosting::Stop(LogLine)) { active = true; return false; }
        frame.reset();
        globals = nullptr;
        plugin_console::DetachAll();
        return true;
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

static void Dotnet(const CCommandContext &, const CCommand &)
{
    LogLine(hosting::Status());
}

static void Ping(const CCommandContext &, const CCommand &args)
{
    int result = hosting::Ping(args.ArgS());
    if (result != 0)
        META_CONPRINTF("[DotaSharp] ds_ping failed (status %d). Check ds_dotnet.\n", result);
}

static void Plugins(const CCommandContext &, const CCommand &args)
{
    int result = hosting::Plugins(args.ArgS());
    if (result != 0)
        META_CONPRINTF("[DotaSharp] ds_plugins failed (status %d). Check ds_dotnet.\n", result);
}

static void PrintVersion()
{
    META_CONPRINTF("[DotaSharp] loaded %s\n", g_DotaSharp.GetVersion());
}

static void Version(const CCommandContext &, const CCommand &)
{
    PrintVersion();
}

bool DotaSharp::Load(PluginId id, ISmmAPI *ismm, char *error, size_t maxlen, bool late)
{
    PLUGIN_SAVEVARS();
    ICvar *cvar = nullptr;
    GET_V_IFACE_CURRENT(GetEngineFactory, cvar, ICvar, CVAR_INTERFACE_VERSION);
    auto factory = ismm->GetServerFactory(false);
    auto server = factory ? static_cast<ISource2Server *>(factory(INTERFACEVERSION_SERVERGAMEDLL, nullptr)) : nullptr;
    if (!server || !KHook::__exported__khook)
    {
        if (error) std::snprintf(error, maxlen, "Missing Source2Server001 or Metamod hook service");
        return false;
    }
    // Keep ownership refs and engine-facing strings alive until process exit.
    // SDK static command registration cannot be replayed after Metamod unload.
    HMODULE pinned = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                            reinterpret_cast<LPCWSTR>(&__ImageBase), &pinned))
    {
        if (error) std::snprintf(error, maxlen, "Cannot pin DotaSharp for console reload");
        return false;
    }
    static const plugin_console::Builtin commands[] = {
        {"ds_dotnet", "Print the DotaSharp hosting status.", Dotnet},
        {"ds_ping", "Send text to DotaSharp.Core.", Ping},
        {"ds_plugins", "Manage DotaSharp plugins: list | load | unload | reload", Plugins},
        {"ds_version", "Print the DotaSharp version and commit.", Version},
    };
    // Parse Windows quoting once per load. Never assume listen mode on parser failure.
    int argc = 0;
    auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv)
    {
        if (error) std::snprintf(error, maxlen, "Cannot parse Dota launch arguments");
        return false;
    }
    const auto mode = plugin_console::DetectMode(argc, argv);
    LocalFree(argv);
    if (!plugin_console::Attach(cvar, mode, commands, _countof(commands), error, maxlen))
        return false;
    PrintVersion();
    hosting::Start(LogLine, GetVersion(), plugin_console::Call);
    globals = ismm->GetCGlobals();
    clock = {};
    inMap = ended = warned = verified = false;
    ismm->AddListener(this, this);
    frame.emplace(&ISource2Server::GameFrame, this, nullptr, &DotaSharp::AfterFrame);
    frame->Add(server);
    active = true;
    return true;
}

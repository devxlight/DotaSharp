// Adapted from AlliedModders' public domain Source 2 sample.
#include <stdio.h>
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <mutex>
#include <optional>
#include "clock_diagnostics.h"
#include "simulation.h"
#include "game_frame.h"
#include <cwchar>
#include <charconv>
#include <map>
#include <string>
#include <utility>
#include <ISmmPlugin.h>
#include <engine2/isource2server.h>
#include <icvar.h>
#include <engine2/ivengineserver2.h>
#include <igameevents.h>
#include "game_events.h"
#include "entities.h"
#include "schema_live.h"
#include "wearables.h"
#include <type_traits>
#include "version_gen.h"
#include "hosting.h"
#include "console.h"

using EventKey = const GameEventKeySymbol_t &;
static_assert(sizeof(GameEventKeySymbol_t) == 16);
static_assert(std::is_same_v<decltype(&IGameEvent::GetName), const char *(IGameEvent::*)() const>);
static_assert(std::is_same_v<decltype(&IGameEvent::HasKey), bool (IGameEvent::*)(EventKey)>);
static_assert(std::is_same_v<decltype(&IGameEvent::GetInt), int (IGameEvent::*)(EventKey, int)>);
static_assert(std::is_same_v<decltype(&IGameEvent::GetString), const char *(IGameEvent::*)(EventKey, const char *)>);

extern "C" IMAGE_DOS_HEADER __ImageBase;

class DotaSharp final : public ISmmPlugin, public IMetamodListener
{
    struct FrameHook final : KHook::Virtual<ISource2Server, void, bool, bool, bool>
    {
        using Virtual::Virtual;

        // Virtual::IsActive only checks the instance filter, even if setup
        // failed. The fork records a slot here only for a valid hook ID.
        bool RegisteredAt(std::uintptr_t table, std::uint32_t slot)
        {
            std::lock_guard guard(_hooks_stored);
            return _addr_hook_ids.contains(reinterpret_cast<void **>(table) + slot);
        }
    };
    game_frame::Registration<FrameHook> frame;
    std::uintptr_t frameTable = 0;
    ClockDiagnostics stats;
    gamedata::Result data;
    SimulationClock clock;
    std::string mapName;
    const char *mapSource = "none";
    game_events::Bridge<IGameEventListener2, IGameEventManager2, IGameEvent, GameEventKeySymbol_t> events;
    IVEngineServer2 *engine = nullptr;
    PluginId pluginId{};
    entities::Participants participants;
    entities::World world;
    schema_reader::Cache healthCache;
    static int ReadHealth(const entities::Token *token, int *out) noexcept;
    static int ReadWearables(const entities::Token *, schema_reader::WearableRow *, int, char *, int) noexcept;
    static int QueryEntities(int first, int count, const entities::Token *expected, entities::Row *out) noexcept;
    static int Deliver(int kind, int fields, int victim, int attacker, const char *ability);
    static bool ValidateEvent(IGameEvent *event);
    bool active = false, inMap = false, ended = false, warned = false, verified = false;

    static std::uintptr_t ReadTarget(std::uintptr_t table, std::uint32_t slot)
    {
        std::uintptr_t target = 0;
        if (!table || !gamedata::ReadMemory(table + slot * sizeof(void *), &target, sizeof(target))) return 0;
        return target;
    }

    static std::uintptr_t OriginalTarget(std::uintptr_t table, std::uint32_t slot)
    {
        auto original = KHook::FindOriginalVirtual(reinterpret_cast<void **>(table), slot);
        return reinterpret_cast<std::uintptr_t>(original);
    }

    const char *InstallFrame(ISmmAPI *ismm)
    {
        auto factory = ismm->GetServerFactory(false);
        auto server = factory ? static_cast<ISource2Server *>(factory("Source2Server001", nullptr)) : nullptr;
        if (!server) return "Source2Server001 unavailable";

        std::uintptr_t table = 0;
        if (!gamedata::ReadMemory(reinterpret_cast<std::uintptr_t>(server), &table, sizeof(table)) || !table)
            return "cannot read Source2Server001 vtable";
        frameTable = table; // Keep diagnostics available even if the guard rejects the slot.

        // The loader and game can both be named server.dll. Use the vtable owner.
        HMODULE module = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                reinterpret_cast<LPCWSTR>(table), &module))
            return "cannot identify server vtable module";
        wchar_t path[MAX_PATH];
        DWORD length = GetModuleFileNameW(module, path, MAX_PATH);
        const wchar_t *name = length && length < MAX_PATH ? std::wcsrchr(path, L'\\') : nullptr;
        if (!name || _wcsicmp(name + 1, L"server.dll") != 0)
            return "cannot verify server.dll as vtable owner";

        data = gamedata::Load(reinterpret_cast<std::uintptr_t>(&__ImageBase),
                              reinterpret_cast<std::uintptr_t>(module), table);
        if (!data.error.empty()) return data.error.c_str();
        if (!KHook::__exported__khook) return "Metamod hook service unavailable";
        return frame.Attach(data.timers, table, ReadTarget, OriginalTarget,
            [&](auto &hook) {
                hook.emplace(data.timers.slot, this, nullptr, &DotaSharp::AfterFrame).Add(server);
            });
    }

    const char *HookInstalled(std::uintptr_t current) const
    {
        if (!frame.Registered()) return "no";
        if (!current || !KHook::__exported__khook) return "unknown";
        if (current == data.timers.target) return "no";
        return frame.Matches(frameTable, data.timers.slot, current, OriginalTarget(frameTable, data.timers.slot)) ? "yes" : "unknown";
    }

    bool ReadGlobals(std::optional<std::uintptr_t> &address, game_frame::GlobalsSample &sample) const
    {
        return frame.Registered() &&
               game_frame::ReadGlobals(data.timers, gamedata::ReadMemory, address, sample);
    }

    void StartMap(std::string name, const char *source)
    {
        world.BeginMap();
        healthCache = {};
        mapName = std::move(name);
        mapSource = source;
        events.Activate();
        inMap = true;
        ended = warned = verified = false;
        clock = {};
        hosting::ServerEvent(hosting::Event::MapStart, 0, mapName.c_str());
    }

    void OnLevelInit(const char *name, const char *, const char *, const char *, bool, bool) override
    {
        stats.levelInit.fetch_add(1, std::memory_order_relaxed);
        if (GetCurrentThreadId() == plugin_console::mainThread && active)
            StartMap(name ? name : "", "OnLevelInit");
    }

    void OnLevelShutdown() override
    {
        stats.levelShutdown.fetch_add(1, std::memory_order_relaxed);
        if (GetCurrentThreadId() != plugin_console::mainThread || !active) return;
        world.EndMap();
        healthCache = {};
        events.Stop();
        ended = true;
        if (inMap) hosting::ServerEvent(hosting::Event::MapEnd);
        inMap = false;
        mapName.clear();
        mapSource = "none";
        clock = {};
    }

    void Tick(bool simulating)
    {
        stats.calls.fetch_add(1, std::memory_order_relaxed);
        if (simulating) stats.simulating.fetch_add(1, std::memory_order_relaxed);
        if (GetCurrentThreadId() != plugin_console::mainThread)
        {
            stats.wrongThread.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        if (!active) { ++stats.inactive; return; }
        if (ended) { ++stats.ended; return; }
        world.Refresh(data.entities, gamedata::ReadMemory);
        if (!simulating) { ++stats.notSimulating; return; }

        game_frame::GlobalsSample sample;
        std::optional<std::uintptr_t> address;
        double delta = -1;
        bool readable = ReadGlobals(address, sample);
        if (readable)
        {
            const int previous = clock.tick;
            delta = clock.Observe(sample.tickcount, sample.curtime, sample.interval);
            stats.Record(previous, sample.tickcount, delta);
        }
        else ++stats.unreadable;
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
                                  sample.tickcount, sample.curtime, sample.interval);
                    LogLine(line);
                }
            }
            warned = true;
            return;
        }
        if (delta == 0) return;
        if (!inMap)
        {
            // Use the globals from this advancing sample, never the fork's cached pointer.
            ++stats.lateStart;
            auto previous = clock;
            auto name = gamedata::ReadMapName(*address, data.mapNameOffset, gamedata::ReadMemory);
            const char *source = !name.empty() ? "CGlobalVars.mapname" :
                                 data.mapNameOffset ? "fallback-read" : "fallback-unresolved";
            StartMap(std::move(name), source);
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
    void PrintEvents()
    {
        events.Refresh();
        if (data.eventError.empty()) LogLine("event resolver: resolved");
        else LogLine(("event resolver disabled: " + data.eventError).c_str());
        if (events.fault) LogLine(events.fault);
        for (auto &s : events.status)
        {
            char line[256];
            std::snprintf(line, sizeof(line), "%s registered=%d native=%llu managed=%llu last_error=%s",
                          s.name, s.registered, s.received, s.delivered, s.error ? s.error : "none");
            LogLine(line);
        }
    }
    void PrintEntities() const;
    void PrintEntity(const CCommand &args);
    void PrintSchema(const CCommand &args) const;
    void PrintClock();
    void PrintData() const;
    bool Load(PluginId id, ISmmAPI *ismm, char *error, size_t maxlen, bool late) override;
    bool Unload(char *error, size_t maxlen) override
    {
        if (GetCurrentThreadId() != plugin_console::mainThread) return false;
        if (!events.PrepareUnload([&] {
                if (!engine) return;
                char command[64];
                std::snprintf(command, sizeof(command), "meta unload %d\n", int(pluginId));
                engine->ServerCommand(command);
            }))
        {
            if (error) std::snprintf(error, maxlen, "%s", events.Busy() ?
                "Deferred unload during game event" : "Cannot confirm game event listener removal");
            return false;
        }
        active = false;
        if (!hosting::Stop(LogLine)) { active = true; if (!ended) events.Activate(); return false; }
        world.EndSession();
        healthCache = {};
        // Destroy the callback synchronously while this load's KHook service is alive.
        frame.Detach();
        frameTable = 0;
        data = {};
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

bool DotaSharp::ValidateEvent(IGameEvent *event)
{
    const auto &layout = g_DotaSharp.data.events;
    if (GetCurrentThreadId() != plugin_console::mainThread) return false;
    return event ? layout.Accepts(reinterpret_cast<std::uintptr_t>(event), gamedata::ReadMemory)
                 : layout.Valid(gamedata::ReadMemory);
}

static void LogLine(const char *line) noexcept
{
    META_CONPRINTF("[DotaSharp] %s\n", line);
}

int DotaSharp::QueryEntities(int first, int count, const entities::Token *expected, entities::Row *out) noexcept
{
    auto &plugin = g_DotaSharp;
    if (GetCurrentThreadId() != plugin_console::mainThread || !plugin.active) return -1;
    try
    {
        return plugin.world.Query(plugin.data.entities, gamedata::ReadMemory,
                                  first, count, expected, out, GetTickCount64());
    }
    catch (...) { return -1; }
}

int DotaSharp::ReadHealth(const entities::Token *token, int *out) noexcept
{
    auto &plugin = g_DotaSharp;
    if (!token || !out || GetCurrentThreadId() != plugin_console::mainThread || !plugin.active) return 0;
    try
    {
        int status = 0;
        auto error = schema_reader::WithSchema(plugin.data, [&](const schema_reader::Runtime &runtime) -> const char * {
            status = runtime.ReadHealth(plugin.world, plugin.data.entities, *token, plugin.healthCache,
                                        *out, [] { return GetTickCount64(); });
            return nullptr;
        });
        if (error) plugin.healthCache = {};
        return status;
    }
    catch (...) { return 0; }
}

int DotaSharp::ReadWearables(const entities::Token *token, schema_reader::WearableRow *out,
                             int capacity, char *reason, int bytes) noexcept
{
    using schema_reader::WearableReader;
    if (!token || !out || capacity != WearableReader::limit || !reason ||
        bytes != WearableReader::errorBytes) return -1;
    auto fail = [&](const char *why) { snprintf(reason, bytes, "%s", why); return -1; };
    auto &plugin = g_DotaSharp;
    if (GetCurrentThreadId() != plugin_console::mainThread || !plugin.active)
        return fail("inactive or wrong thread");
    try
    {
        if (!plugin.data.wearableError.empty()) return fail(plugin.data.wearableError.c_str());
        int count = 0;
        auto error = schema_reader::WithSchema(plugin.data, [&](const schema_reader::Runtime &runtime) {
            return WearableReader(runtime, plugin.data.wearables).Read(
                plugin.world, plugin.data.entities, *token, out, count, [] { return GetTickCount64(); });
        });
        return error ? fail(error) : count;
    }
    catch (...) { return fail("wearable read failed"); }
}

void DotaSharp::PrintSchema(const CCommand &args) const
{
    if (args.ArgC() > 3) return LogLine("Usage: ds_schema [class] [field]");
    try
    {
        const char *name = args.ArgC() > 1 ? args.Arg(1) : "CBaseEntity";
        const char *key = args.ArgC() > 2 ? args.Arg(2) : "m_iHealth";
        schema_reader::Description field;
        auto error = schema_reader::WithSchema(data, [&](const schema_reader::Runtime &runtime) {
            return runtime.Resolve(name, key, field);
        });
        if (error)
        {
            META_CONPRINTF("[DotaSharp] schema unavailable: %s\n", error);
            return;
        }
        META_CONPRINTF("[DotaSharp] scope=server.dll class=%s field=%s offset=0x%X type=%s size=%u alignment=%u declaring=%s\n",
                       name, key, field.offset, field.type.c_str(), field.size, field.alignment, field.declaring.c_str());
    }
    catch (...) { LogLine("schema unavailable"); }
}

int DotaSharp::Deliver(int kind, int fields, int victim, int attacker, const char *ability)
{
    entities::Snapshot killed, source;
    if (kind == 1)
    {
        auto &p = g_DotaSharp.participants;
        const auto &layout = g_DotaSharp.data.entities;
        auto &world = g_DotaSharp.world;
        killed = p.Resolve((fields & 1) != 0, victim, p.victim, layout, gamedata::ReadMemory, world);
        source = p.Resolve((fields & 2) != 0, attacker, p.attacker, layout, gamedata::ReadMemory, world);
    }
    return hosting::GameNotification(kind, fields, victim, attacker, ability, killed.ClassName(), source.ClassName());
}

void DotaSharp::PrintEntities() const
{
    META_CONPRINTF("[DotaSharp] entity resolver: %s\n",
                   data.entityError.empty() ? "resolved" : data.entityError.c_str());
    for (auto counts : {&participants.victim, &participants.attacker})
    {
        char line[512];
        size_t used = std::snprintf(line, sizeof(line), "%s", counts == &participants.victim ? "victim" : "attacker");
        for (size_t i = 0; i < counts->values.size() && used < sizeof(line); ++i)
            used += std::snprintf(line + used, sizeof(line) - used, " %s=%llu", entities::labels[i], counts->values[i]);
        LogLine(line);
    }
}

void DotaSharp::PrintEntity(const CCommand &args)
{
    if (args.ArgC() != 2) return LogLine("Usage: ds_entity <index>");
    const char *arg = args.Arg(1);
    const char *end = arg + std::strlen(arg);
    int index;
    auto parsed = std::from_chars(arg, end, index);
    if (parsed.ec != std::errc{} || parsed.ptr != end) return LogLine("Usage: ds_entity <index>");
    auto s = world.Inspect(data.entities, index, gamedata::ReadMemory);
    if (s.ClassName())
        META_CONPRINTF("[DotaSharp] index=%d handle=0x%08X flags=0x%08X class=%s\n", index, s.handle, s.flags, s.name);
    else
        META_CONPRINTF("[DotaSharp] index=%d reason=%s\n", index, entities::labels[static_cast<unsigned>(s.reason)]);
}

void DotaSharp::PrintData() const
{
    if (!data.error.empty()) META_CONPRINTF("[DotaSharp] timers disabled: %s\n", data.error.c_str());
    std::optional<std::uintptr_t> globals;
    game_frame::GlobalsSample sample;
    const bool live = ReadGlobals(globals, sample);
    for (const auto &[name, entry] : data.entries)
    {
        auto address = entry.address;
        if (entry.field && live && entry.error.empty()) address = *globals + entry.value;
        const char *status = !entry.error.empty() ? entry.error.c_str() :
                             address ? "resolved" : entry.field ? "no live sample" : "unresolved";
        char location[32] = "n/a";
        if (address) std::snprintf(location, sizeof(location), "0x%llX", address);
        META_CONPRINTF("[DotaSharp] %s address=%s status=%s\n", name.c_str(), location, status);
    }
}

void DotaSharp::PrintClock()
{
    META_CONPRINTF("[DotaSharp] map=\"%s\" source=%s late_name_resolver=%s\n",
                   mapName.c_str(), mapSource, data.mapNameError.empty() ? "resolved" : data.mapNameError.c_str());
    const auto target = data.timers.target ? ReadTarget(frameTable, data.timers.slot) : 0;
    if (target)
        META_CONPRINTF("[DotaSharp] GameFrame slot_%u_target=0x%llX\n", data.timers.slot, target);
    else
        LogLine("GameFrame slot_target=unavailable");
    META_CONPRINTF("[DotaSharp] GameFrame installed=%s registered=%d calls=%llu simulating_true=%llu\n",
                   HookInstalled(target), frame.Registered(), stats.calls.load(), stats.simulating.load());
    META_CONPRINTF("[DotaSharp] Tick returns wrong_thread=%llu inactive=%llu ended=%llu not_simulating=%llu unreadable=%llu late_start=%llu\n",
                   stats.wrongThread.load(), stats.inactive, stats.ended, stats.notSimulating,
                   stats.unreadable, stats.lateStart);
    META_CONPRINTF("[DotaSharp] OnLevelInit=%llu OnLevelShutdown=%llu inMap=%d ended=%d\n",
                   stats.levelInit.load(), stats.levelShutdown.load(), inMap, ended);

    // A fresh snapshot must never become an extra clock observation.
    game_frame::GlobalsSample sample;
    std::optional<std::uintptr_t> address;
    const bool readable = ReadGlobals(address, sample);
    if (!frame.Registered())
        LogLine("globals source=disabled address=n/a");
    else if (!address)
        META_CONPRINTF("[DotaSharp] globals source=server.dll+0x%llX address=unreadable\n",
                       static_cast<unsigned long long>(data.entries.at("globals_rva").value));
    else
        META_CONPRINTF("[DotaSharp] globals source=server.dll+0x%llX address=0x%llX%s\n",
                       static_cast<unsigned long long>(data.entries.at("globals_rva").value), *address,
                       *address == data.timers.placeholder ? " (placeholder)" : "");
    if (readable)
        META_CONPRINTF("[DotaSharp] globals readable=1 tickcount=%d curtime=%.9g interval_per_tick=%.9g\n",
                       sample.tickcount, sample.curtime, sample.interval);
    else
        LogLine("globals readable=0 tickcount=n/a curtime=n/a interval_per_tick=n/a");

    char step[32] = "n/a", result[32] = "n/a";
    if (stats.lastTickStep) std::snprintf(step, sizeof(step), "%lld", *stats.lastTickStep);
    if (stats.lastResult) std::snprintf(result, sizeof(result), "%.9g", *stats.lastResult);
    META_CONPRINTF("[DotaSharp] SimulationClock advanced=%llu unchanged_or_non_consecutive=%llu invalid=%llu last_tick_step=%s last_result=%s\n",
                   stats.advanced, stats.unchangedOrNonConsecutive, stats.invalid, step, result);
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
        {"ds_schema", "Resolve a server schema class and builtin field.",
         [](const CCommandContext &, const CCommand &args) { g_DotaSharp.PrintSchema(args); }},
        {"ds_dotnet", "Print the DotaSharp hosting status.", Dotnet},
        {"ds_ping", "Send text to DotaSharp.Core.", Ping},
        {"ds_plugins", "Manage DotaSharp plugins: list | load | unload | reload", Plugins},
        {"ds_version", "Print the DotaSharp version and commit.", Version},
        {"ds_gamedata", "List game data addresses and validation results.",
         [](const CCommandContext &, const CCommand &) { g_DotaSharp.PrintData(); }},
        {"ds_entities", "Print entity resolver and kill participant counters.",
         [](const CCommandContext &, const CCommand &) { g_DotaSharp.PrintEntities(); }},
        {"ds_entity", "Inspect a current entity by index.",
         [](const CCommandContext &, const CCommand &args) { g_DotaSharp.PrintEntity(args); }},
        {"ds_events", "Print game event registration and delivery diagnostics.",
         [](const CCommandContext &, const CCommand &) { g_DotaSharp.PrintEvents(); }},
        {"ds_clock", "Print GameFrame, level and simulation clock diagnostics.",
         [](const CCommandContext &, const CCommand &) { g_DotaSharp.PrintClock(); }},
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
    mapName.clear();
    mapSource = "none";
    participants = {};
    stats.Reset();
    PrintVersion();
    world.BeginSession();
    hosting::Start(LogLine, GetVersion(), plugin_console::Call, QueryEntities, ReadHealth, ReadWearables);
    clock = {};
    inMap = ended = warned = verified = false;
    ismm->AddListener(this, this);
    if (auto reason = InstallFrame(ismm))
    {
        if (data.error.empty())
        {
            data.error = reason;
            if (data.timers.target) data.entries.at("frame_slot").error = reason;
        }
        META_CONPRINTF("[DotaSharp] Timers suspended. %s.\n", data.error.c_str());
    }
    for (const auto &[name, entry] : data.entries)
        if (entry.independent && !entry.error.empty())
            META_CONPRINTF("[DotaSharp] Signature %s disabled. %s.\n", name.c_str(), entry.error.c_str());
    pluginId = id;
    auto factory = ismm->GetEngineFactory(false);
    engine = factory ? static_cast<IVEngineServer2 *>(factory(INTERFACEVERSION_VENGINESERVER, nullptr)) : nullptr;
    if (!engine && data.eventError.empty()) data.eventError = "server command queue unavailable";
    events.Initialize(data.eventError.empty() ? reinterpret_cast<IGameEventManager2 *>(data.events.object) : nullptr,
                      ValidateEvent, Deliver,
                      [] { return GetCurrentThreadId() == plugin_console::mainThread; });
    active = true;
    if (data.eventError.empty()) events.Activate();
    else META_CONPRINTF("[DotaSharp] Events disabled: %s\n", data.eventError.c_str());
    return true;
}

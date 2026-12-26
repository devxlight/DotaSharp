#include "hosting.h"
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <nethost.h>
#include <hostfxr.h>
#include <coreclr_delegates.h>

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace hosting
{
namespace
{
    struct NativeApi
    {
        uint32_t version;
        uint32_t size;
        Log log;
        const char *frameworkVersion;
        uint32_t versionLength;
        uint32_t mainThreadId;
        Console console;
        Query query;
        Health health;
        Wearables wearables;
    };
    static_assert(sizeof(NativeApi) == 64);
    using ManagedCommand = int (*)(const char *, uint32_t);
    ManagedCommand pingCore = nullptr;
    ManagedCommand pluginsCore = nullptr;
    using ManagedEvent = int (*)(Event, double, const char *);
    ManagedEvent eventCore = nullptr;
    using Notification = int (*)(int, int, int, int, const char *, const char *, const char *);
    Notification notifyCore = nullptr;
    using Initialize = int (*)(const NativeApi *);
    using Shutdown = int (*)();
    Shutdown shutdownCore = nullptr;
    char status[256] = "inactive";

    struct Module
    {
        HMODULE handle;
        ~Module() { if (handle) FreeLibrary(handle); }

        template<typename T>
        T Get(const char *name) const
        {
            return reinterpret_cast<T>(GetProcAddress(handle, name));
        }
    };

    void Fail(Log log, const char *stage, int code) noexcept
    {
        snprintf(status, sizeof(status), "hosting failed: %s (0x%08X)", stage, unsigned(code));
        log(status);
    }
}

const char *Status() noexcept { return status; }

int ServerEvent(Event kind, double delta, const char *map) noexcept
{
    return eventCore ? eventCore(kind, delta, map) : 3;
}

int GameNotification(int kind, int fields, int victim, int attacker, const char *ability,
                     const char *victimClass, const char *attackerClass) noexcept
{
    return notifyCore ? notifyCore(kind, fields, victim, attacker, ability, victimClass, attackerClass) : 3;
}

int Ping(const char *text) noexcept
{
    if (!pingCore)
        return 3;
    // One byte beyond the limit signals oversize without scanning the full input.
    return pingCore(text, text ? static_cast<uint32_t>(strnlen_s(text, 4097)) : 0);
}

int Plugins(const char *text) noexcept
{
    if (!pluginsCore)
        return 3;
    return pluginsCore(text, text ? static_cast<uint32_t>(strnlen_s(text, 4097)) : 0);
}

void Start(Log log, const char *version, Console console, Query query, Health health, Wearables wearables) noexcept
{
    if (shutdownCore)
        return;

    constexpr DWORD capacity = 1024;
    wchar_t directory[capacity], path[capacity], config[capacity], assembly[capacity];
    DWORD length = GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase), directory, capacity);
    if (!length || length >= capacity)
        return Fail(log, "plugin path unavailable or too long", GetLastError());
    wchar_t *slash = wcsrchr(directory, L'\\');
    if (!slash || length + 64 >= capacity)
        return Fail(log, "invalid or too long plugin path", ERROR_BAD_PATHNAME);
    slash[1] = 0;
    swprintf_s(config, L"%lsDotaSharp.Core.runtimeconfig.json", directory);
    swprintf_s(assembly, L"%lsDotaSharp.Core.dll", directory);
    swprintf_s(path, L"%lsDotaSharp.Core.deps.json", directory);
    if (GetFileAttributesW(config) == INVALID_FILE_ATTRIBUTES)
        return Fail(log, "cannot access DotaSharp.Core.runtimeconfig.json", GetLastError());
    if (GetFileAttributesW(assembly) == INVALID_FILE_ATTRIBUTES)
        return Fail(log, "cannot access DotaSharp.Core.dll", GetLastError());
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES)
        return Fail(log, "cannot access DotaSharp.Core.deps.json", GetLastError());

    swprintf_s(path, L"%lsDotaSharp.API.dll", directory);
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES)
        return Fail(log, "cannot access DotaSharp.API.dll", GetLastError());

    // Resolve dynamically so missing hosting files cannot block Metamod loading.
    swprintf_s(path, L"%lsnethost.dll", directory);
    Module net{LoadLibraryW(path)};
    if (!net.handle)
        return Fail(log, "cannot load nethost.dll", GetLastError());
    auto locate = net.Get<decltype(&get_hostfxr_path)>("get_hostfxr_path");
    if (!locate)
        return Fail(log, "missing get_hostfxr_path", GetLastError());
    size_t size = capacity;
    int rc = locate(path, &size, nullptr);
    if (rc != 0)
        return Fail(log, "cannot locate hostfxr, install .NET 10 x64", rc);

    Module fxr{LoadLibraryW(path)};
    if (!fxr.handle)
        return Fail(log, "cannot load hostfxr.dll", GetLastError());
    auto open = fxr.Get<hostfxr_initialize_for_runtime_config_fn>("hostfxr_initialize_for_runtime_config");
    auto get = fxr.Get<hostfxr_get_runtime_delegate_fn>("hostfxr_get_runtime_delegate");
    auto close = fxr.Get<hostfxr_close_fn>("hostfxr_close");
    if (!open || !get || !close)
        return Fail(log, "missing hostfxr exports", ERROR_PROC_NOT_FOUND);

    hostfxr_handle context = nullptr;
    rc = open(config, nullptr, &context);
    // Positive success codes include reuse of an already running runtime.
    if (rc < 0 || !context)
    {
        if (context) close(context);
        return Fail(log, "check runtimeconfig and compatible .NET 10 x64 runtime", rc);
    }
    // hostfxr tracks the active runtime in module globals. Preserve them even
    // when Metamod unloads this plugin. The temporary LoadLibrary ref is balanced.
    HMODULE pinned = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                            reinterpret_cast<LPCWSTR>(fxr.handle), &pinned))
    {
        DWORD error = GetLastError();
        close(context);
        return Fail(log, "cannot pin hostfxr for reload", error);
    }
    void *delegate = nullptr;
    rc = get(context, hdt_load_assembly_and_get_function_pointer, &delegate);
    close(context);
    if (rc != 0 || !delegate)
        return Fail(log, "cannot get assembly loader", rc);

    auto load = reinterpret_cast<load_assembly_and_get_function_pointer_fn>(delegate);
    constexpr auto type = L"DotaSharp.Core.Bootstrap, DotaSharp.Core";
    void *init = nullptr, *stop = nullptr;
    rc = load(assembly, type, L"Shutdown", UNMANAGEDCALLERSONLY_METHOD, nullptr, &stop);
    if (rc != 0 || !stop)
        return Fail(log, "cannot bind DotaSharp.Core.Shutdown", rc);
    rc = load(assembly, type, L"Initialize", UNMANAGEDCALLERSONLY_METHOD, nullptr, &init);
    if (rc != 0 || !init)
        return Fail(log, "cannot bind DotaSharp.Core.Initialize", rc);

    void *ping = nullptr;
    rc = load(assembly, type, L"Ping", UNMANAGEDCALLERSONLY_METHOD, nullptr, &ping);
    if (rc != 0 || !ping)
        return Fail(log, "cannot bind DotaSharp.Core.Ping", rc);

    void *plugins = nullptr;
    rc = load(assembly, type, L"Plugins", UNMANAGEDCALLERSONLY_METHOD, nullptr, &plugins);
    if (rc != 0 || !plugins)
        return Fail(log, "cannot bind DotaSharp.Core.Plugins", rc);

    void *serverEvent = nullptr;
    rc = load(assembly, type, L"ServerEvent", UNMANAGEDCALLERSONLY_METHOD, nullptr, &serverEvent);
    if (rc != 0 || !serverEvent)
        return Fail(log, "cannot bind DotaSharp.Core.ServerEvent", rc);

    void *notification = nullptr;
    rc = load(assembly, type, L"GameNotification", UNMANAGEDCALLERSONLY_METHOD, nullptr, &notification);
    if (rc != 0 || !notification)
        return Fail(log, "ABI mismatch: cannot bind GameNotification", rc);

    const NativeApi api{9, sizeof(NativeApi), log, version,
                        static_cast<uint32_t>(strlen(version)), GetCurrentThreadId(), console, query, health, wearables};
    rc = reinterpret_cast<Initialize>(init)(&api);
    if (rc != 0)
        return Fail(log, rc == 1 ? "native/managed ABI mismatch" : "managed Initialize failed", rc);
    shutdownCore = reinterpret_cast<Shutdown>(stop);
    pluginsCore = reinterpret_cast<ManagedCommand>(plugins);
    pingCore = reinterpret_cast<ManagedCommand>(ping);
    notifyCore = reinterpret_cast<Notification>(notification);
    eventCore = reinterpret_cast<ManagedEvent>(serverEvent);
    strcpy_s(status, "active (DotaSharp.Core, ABI 9)");
}

bool Stop(Log log) noexcept
{
    auto stop = shutdownCore;
    if (stop)
    {
        int rc = stop();
        if (rc != 0)
        {
            Fail(log, "managed Shutdown failed", rc);
            return false;
        }
    }
    pingCore = nullptr;
    notifyCore = nullptr;
    eventCore = nullptr;
    pluginsCore = nullptr;
    shutdownCore = nullptr;
    strcpy_s(status, "inactive");
    return true;
}
}

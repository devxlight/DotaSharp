#pragma once
#include <atomic>
#include <charconv>
#include <cstdio>
#include <cwchar>
#include <map>
#include <string>
#include <icvar.h>
#include "hosting.h"

static void LogLine(const char *line) noexcept;

namespace plugin_console
{
enum class ServerMode { Listen, Dedicated };

static ServerMode DetectMode(int argc, const wchar_t *const *argv) noexcept
{
    for (int i = 1; i < argc; ++i)
        if (_wcsicmp(argv[i], L"-dedicated") == 0) return ServerMode::Dedicated;
    return ServerMode::Listen;
}

struct IgnoreCase
{
    using is_transparent = void;
    static const char *Text(const std::string &s) { return s.c_str(); }
    static const char *Text(const char *s) { return s; }
    template<class A, class B> bool operator()(const A &a, const B &b) const
    {
        return _stricmp(Text(a), Text(b)) < 0;
    }
};

// ICvar keeps both names and access indices after callback removal.
// Keep the original registration refs (including registered indices) for removal.
struct Entry
{
    int kind;
    std::string help;
    hosting::Dispatch dispatch = nullptr;
    FnCommandCallback_t builtin = nullptr;
    bool attached = false;
    ConCommandRef command;
    ConVarRef variable;
    std::string result;
};
static std::map<std::string, Entry, IgnoreCase> entries;
static std::atomic<DWORD> mainThread{0};
static ServerMode mode;

static const char *CallerRejection(ServerMode server, int slot, int target) noexcept
{
    if (slot == -1)
    {
        if (target == CT_NO_TARGET ||
            (server == ServerMode::Dedicated && target == CT_FIRST_SPLITSCREEN_CLIENT))
            return nullptr;
        return "rejected: target";
    }
    if (server == ServerMode::Dedicated || slot != 0) return "rejected: slot";
    return target == CT_FIRST_SPLITSCREEN_CLIENT ? nullptr : "rejected: target";
}

static void Command(const CCommandContext &context, const CCommand &args) noexcept
{
    const int slot = context.GetPlayerSlot().Get();
    const auto target = context.GetTarget();
    const int argc = args.ArgC();
    const char *name = argc > 0 ? args.Arg(0) : "<missing>";
    auto log = [&](const char *result) {
        char line[256];
        std::snprintf(line, sizeof(line), "Command %.63s slot=%d target=%d argc=%d: %s",
                      name, slot, static_cast<int>(target), argc, result);
        LogLine(line);
    };

    if (GetCurrentThreadId() != mainThread) return log("rejected: wrong thread");
    if (auto reason = CallerRejection(mode, slot, target)) return log(reason);
    if (argc < 1) return log("rejected: missing command name");
    auto it = entries.find(name);
    if (it == entries.end() || it->second.kind) return log("rejected: unknown entry");
    if (it->second.builtin) return it->second.builtin(context, args);
    if (!it->second.dispatch) return log("rejected: no dispatch");

    it->second.dispatch(it->first.c_str(), -1, argc, args.ArgV());
}

template<class T> static std::string Format(const T &value)
{
    if constexpr (std::is_same_v<T, CUtlString>) return value.Get();
    else if constexpr (std::is_same_v<T, bool>) return value ? "1" : "0";
    else
    {
        char buf[64];
        auto out = std::to_chars(buf, buf + sizeof(buf), value);
        return std::string(buf, out.ptr);
    }
}

template<class T> static void Changed(CConVar<T> *var, CSplitScreenSlot,
                                      const T *after, const T *before) noexcept
{
    if (GetCurrentThreadId() != mainThread) return;
    try
    {
        auto it = entries.find(var->GetName());
        if (it == entries.end() || !it->second.dispatch ||
            var->GetAccessIndex() != it->second.variable.GetAccessIndex()) return;
        auto oldText = Format(*before), newText = Format(*after);
        const char *args[]{oldText.c_str(), newText.c_str()};
        it->second.dispatch(it->first.c_str(), -1, 2, args);
    }
    catch (...) { }
}

constexpr uint64 Flags = FCVAR_RELEASE | FCVAR_GAMEDLL;

template<class T> static const char *Variable(Entry &entry, int op, const char *name, const char *text)
{
    T value{};
    if (op != 6)
    {
        if constexpr (std::is_same_v<T, CUtlString>) value = text;
        else if constexpr (std::is_same_v<T, bool>) value = *text == '1';
        else
        {
            auto end = text + strlen(text);
            auto parsed = std::from_chars(text, end, value);
            if (parsed.ec != std::errc{} || parsed.ptr != end) return "Invalid numeric value";
        }
    }
    if (op < 5)
    {
        ConVarCreation_t info;
        info.m_pszName = name;
        info.m_pszHelpString = entry.help.c_str();
        info.m_valueInfo = ConVarValueInfo_t(TranslateConVarType<T>());
        info.m_valueInfo.SetDefaultValue(value);
        info.m_valueInfo.SetCallback<T>(&Changed<T>);
        ConVarData *data = nullptr;
        g_pCVar->RegisterConVar(info, Flags, &entry.variable, &data);
        if (!entry.variable.IsValidRef()) return "Convar registration failed";
        if (!data || data->GetType() != TranslateConVarType<T>())
        {
            g_pCVar->UnregisterConVarCallbacks(entry.variable);
            return "Unexpected engine convar type";
        }
        return "";
    }
    CConVarRef<T> ref(entry.variable);
    if (!ref.IsConVarDataAvailable()) return nullptr;
    if (op == 6)
    {
        entry.result = Format(ref.Get());
        return entry.result.c_str();
    }
    ref.Set(value);
    return "";
}

static void Detach(Entry &entry) noexcept
{
    if (!entry.attached) return;
    entry.attached = false;
    entry.dispatch = nullptr;
    entry.builtin = nullptr;
    if (entry.kind) g_pCVar->UnregisterConVarCallbacks(entry.variable);
    else g_pCVar->UnregisterConCommandCallbacks(entry.command);
}

static void DetachAll() noexcept
{
    for (auto &item : entries) Detach(item.second);
    mainThread = 0;
}

static const char *Execute(int op, const char *name, const char *help, const char *text,
                           hosting::Dispatch dispatch, FnCommandCallback_t builtin) noexcept
{
    try
    {
        if (GetCurrentThreadId() != mainThread) return nullptr;
        auto it = entries.find(name);
        if (op < 5)
        {
            auto cmd = g_pCVar->FindConCommand(name, true);
            auto var = g_pCVar->FindConVar(name, true);
            if (it == entries.end())
            {
                if (cmd.IsValidRef() || var.IsValidRef()) return "Engine console name already exists";
                it = entries.emplace(name, Entry{op, help}).first;
            }
            else
            {
                const auto &prior = it->second;
                if (prior.attached || prior.kind != op ||
                    cmd.GetAccessIndex() != prior.command.GetAccessIndex() ||
                    var.GetAccessIndex() != prior.variable.GetAccessIndex() ||
                    (cmd.IsValidRef() && (cmd.HasCallback() || cmd.HasCompletionCallback())))
                    return "Console name in use or incompatible with previous registration";
            }
        }
        else if (it == entries.end() || !it->second.dispatch) return nullptr;

        auto &entry = it->second;
        if (op == 5)
        {
            Detach(entry);
            return "";
        }

        const char *key = it->first.c_str();
        const char *result = "";
        switch (entry.kind)
        {
            case 0:
            {
                if (op != 0) return nullptr;
                ConCommandCreation_t info;
                info.m_pszName = key;
                info.m_pszHelpString = entry.help.c_str();
                info.m_CBInfo = ConCommandCallbackInfo_t(&Command);
                entry.command = g_pCVar->RegisterConCommand(info, Flags);
                if (!entry.command.IsValidRef()) return "Command registration failed";
                break;
            }
            case 1: result = Variable<bool>(entry, op, key, text); break;
            case 2: result = Variable<int32>(entry, op, key, text); break;
            case 3: result = Variable<float32>(entry, op, key, text); break;
            case 4: result = Variable<CUtlString>(entry, op, key, text); break;
            default: return nullptr;
        }
        if (op < 5 && result && !*result)
        {
            entry.dispatch = dispatch;
            entry.builtin = builtin;
            entry.attached = true;
        }
        return result;
    }
    catch (...) { return nullptr; }
}

static const char *Call(int op, const char *name, const char *help, const char *text,
                        hosting::Dispatch dispatch) noexcept
{
    return Execute(op, name, help, text, dispatch, nullptr);
}

struct Builtin
{
    const char *name;
    const char *help;
    FnCommandCallback_t callback;
};

static bool Attach(ICvar *registry, ServerMode server, const Builtin *commands, size_t count,
                   char *error, size_t maxlen) noexcept
{
    static ICvar *owner = nullptr;
    if (mainThread || (owner && owner != registry))
    {
        if (error) std::snprintf(error, maxlen, "DotaSharp already active or ICvar changed");
        return false;
    }
    owner = g_pCVar = registry;
    mode = server;
    mainThread = GetCurrentThreadId();
    for (size_t i = 0; i < count; ++i)
    {
        const auto &cmd = commands[i];
        auto result = Execute(0, cmd.name, cmd.help, "", nullptr, cmd.callback);
        if (!result || *result)
        {
            if (error) std::snprintf(error, maxlen, "%s: %s", cmd.name, result ? result : "registration failed");
            DetachAll();
            return false;
        }
    }
    return true;
}
}

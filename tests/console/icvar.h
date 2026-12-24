#pragma once
// Minimal SDK stand-in for the native console lifecycle test.
#include <cassert>
#include <cstring>
#include <map>
#include <string>

using DWORD = unsigned long;
using uint64 = unsigned long long;
using int32 = int;
using float32 = float;
constexpr int FCVAR_RELEASE = 1, FCVAR_GAMEDLL = 2;
constexpr int CT_NO_TARGET = -1, CT_FIRST_SPLITSCREEN_CLIENT = 0;
inline DWORD GetCurrentThreadId() { return 1; }
struct CCommandContext
{
    int slot = -1, target = CT_NO_TARGET;
    CCommandContext GetPlayerSlot() const { return *this; }
    int Get() const { return slot; }
    int GetTarget() const { return target; }
};
struct CCommand
{
    mutable const char *name;
    int ArgC() const { return 1; }
    const char *Arg(int) const { return name; }
    const char **ArgV() const { return &name; }
};
using FnCommandCallback_t = void (*)(const CCommandContext &, const CCommand &);
using ConCommandCallbackInfo_t = FnCommandCallback_t;
struct ConCommandCreation_t
{
    const char *m_pszName, *m_pszHelpString;
    FnCommandCallback_t m_CBInfo;
};
struct CUtlString
{
    void operator=(const char *) {}
    const char *Get() const { return ""; }
};
template<class T> struct CConVar
{
    const char *GetName() { return ""; }
    int GetAccessIndex() { return 0; }
};
using CSplitScreenSlot = int;
template<class T> int TranslateConVarType() { return sizeof(T); }
struct ConVarValueInfo_t
{
    int type;
    template<class T> void SetDefaultValue(T) {}
    template<class T, class F> void SetCallback(F) {}
};
struct ConVarCreation_t
{
    const char *m_pszName, *m_pszHelpString;
    ConVarValueInfo_t m_valueInfo;
};
struct ConVarData { int type; int GetType() const { return type; } };
struct Ref
{
    int index = 0, registration = 0;
    FnCommandCallback_t callback = nullptr;
    bool IsValidRef() const { return index != 0; }
    int GetAccessIndex() const { return index; }
    bool HasCallback() const { return callback != nullptr; }
    bool HasCompletionCallback() const { return false; }
};
using ConCommandRef = Ref;
using ConVarRef = Ref;
template<class T> struct CConVarRef
{
    explicit CConVarRef(Ref) {}
    bool IsConVarDataAvailable() const { return true; }
    T Get() const { return {}; }
    void Set(T) {}
};
struct ICvar
{
    std::map<std::string, Ref> commands, variables;
    ConVarData data{};
    int serial = 0;
    Ref FindConCommand(const char *name, bool) { return commands[name]; }
    Ref FindConVar(const char *name, bool) { return variables[name]; }
    Ref Register(Ref &ref)
    {
        assert(!ref.registration);
        ref.registration = ++serial;
        if (!ref.index) ref.index = serial;
        return ref;
    }
    Ref RegisterConCommand(ConCommandCreation_t info, uint64)
    {
        auto &ref = commands[info.m_pszName];
        ref.callback = info.m_CBInfo;
        return Register(ref);
    }
    void RegisterConVar(ConVarCreation_t info, uint64, Ref *ref, ConVarData **out)
    {
        *ref = Register(variables[info.m_pszName]);
        data.type = info.m_valueInfo.type;
        *out = &data;
    }
    void Remove(std::map<std::string, Ref> &table, Ref ref)
    {
        for (auto &[name, current] : table)
            if (current.index == ref.index && ref.registration && current.registration == ref.registration)
            {
                current = Ref{ref.index};
                return;
            }
        assert(false);
    }
    void UnregisterConCommandCallbacks(Ref ref) { Remove(commands, ref); }
    void UnregisterConVarCallbacks(Ref ref) { Remove(variables, ref); }
};
inline ICvar *g_pCVar;

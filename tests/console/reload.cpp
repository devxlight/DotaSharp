#include "console.h"

static void LogLine(const char *) noexcept { assert(false); }
static int builtinCalls, managedCalls;
static void BuiltinCommand(const CCommandContext &, const CCommand &) { ++builtinCalls; }
static void Dispatch(const char *, int slot, int, const char **)
{
    assert(slot == -1);
    ++managedCalls;
}

int main()
{
    using namespace plugin_console;
    ICvar registry, other;
    char error[128];
    Builtin commands[] = {
        {"ds_dotnet", "", BuiltinCommand}, {"ds_ping", "", BuiltinCommand},
        {"ds_plugins", "", BuiltinCommand}, {"ds_version", "", BuiltinCommand}
    };
    auto attach = [&] { return Attach(&registry, commands, 4, error, sizeof(error)); };
    auto add = [](int kind, const char *name) {
        auto result = Call(kind, name, "", "1", Dispatch);
        assert(result);
        return *result == 0;
    };

    // A foreign name halfway through startup must roll back earlier callbacks.
    registry.variables["ds_plugins"] = Ref{100};
    assert(!attach());
    assert(!registry.commands["ds_dotnet"].callback && !registry.commands["ds_ping"].callback);
    registry.variables.erase("ds_plugins");
    registry.commands["foreign"] = Ref{101};
    registry.variables["foreign_var"] = Ref{102};
    for (int cycle = 1; cycle <= 3; ++cycle)
    {
        assert(attach());
        assert(!attach());
        for (auto &cmd : commands)
            registry.commands.at(cmd.name).callback({}, {cmd.name});
        assert(builtinCalls == 4 * cycle);
        assert(!add(0, "foreign") && !add(4, "foreign_var"));
        assert(!add(0, "ds_version"));
        assert(add(4, "ds_greeting") && add(0, "ds_hello"));
        registry.commands.at("ds_hello").callback({}, {"ds_hello"});
        assert(managedCalls == cycle);
        assert(add(5, "ds_greeting"));
        assert(!add(2, "ds_greeting"));
        DetachAll();
        for (auto &[name, ref] : registry.commands) assert(!ref.callback && !ref.registration);
        assert(!registry.variables.at("ds_greeting").registration);
    }
    assert(!Attach(&other, commands, 4, error, sizeof(error)));
    registry.commands["ds_hello"].callback = BuiltinCommand;
    registry.variables["ds_greeting"].index = 103;
    assert(attach());
    assert(!add(0, "ds_hello") && !add(4, "ds_greeting"));
    DetachAll();
    assert(registry.commands["ds_hello"].callback == BuiltinCommand);
}

using System;
using DotaSharp.API;

public sealed class TestPlugin : IPlugin
{
    public string ModuleName => "TestPlugin";
    public string ModuleVersion => "1.0.0";
    public string ModuleAuthor => "DotaSharp";

    public void Load(IFramework framework)
    {
        var console = framework.Console;
        var log = framework.Logger;

        IConVar<T> Create<T>(string name, T initial)
        {
            var variable = console.CreateConVar(name, initial, "DotaSharp round-trip test.");
            variable.ValueChanged += (before, after) => log.Info($"{name} changed: {before} -> {after}");
            return variable;
        }

        void Check<T>(string type, IConVar<T> variable, T first, T second)
        {
            try
            {
                T expected = first.Equals(variable.Value) ? second : first;
                variable.Value = expected;
                T actual = variable.Value;
                log.Info($"{type}: {(expected.Equals(actual) ? "PASS" : "FAIL")} expected {expected}, read {actual}");
            }
            catch (Exception error) { log.Info($"{type}: FAIL {error.Message}"); }
        }

        var flag = Create("ds_test_bool", false);
        var number = Create("ds_test_int", 0);
        var scale = Create("ds_test_float", 0f);
        var text = Create("ds_test_string", "initial");
        console.AddCommand("ds_test_run", "Test convar writes and engine name protection.", _ =>
        {
            Check("bool", flag, true, false);
            Check("int", number, 42, -7);
            Check("float", scale, 1.25f, 2.5f);
            Check("string", text, "first", "second");
            try
            {
                console.CreateConVar("sv_cheats", false, "Collision test.");
                log.Info("sv_cheats: FAIL registration succeeded");
            }
            catch (InvalidOperationException error) when (error.Message == "sv_cheats: Engine console name already exists")
            {
                log.Info("sv_cheats: PASS engine name refused");
            }
            catch (Exception error) { log.Info($"sv_cheats: FAIL {error.Message}"); }
        });
    }

    public void Unload() { }
}

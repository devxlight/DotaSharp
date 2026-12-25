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
        var server = framework.Server;
        int states = 0, kills = 0, casts = 0, heroKills = 0;
        bool armed = false, thrown = false;
        framework.Events.Subscribe<GameStateChanged>(e =>
        {
            if (++states <= 3) log.Info($"state #{states}: {e}");
        });
        framework.Events.Subscribe<EntityKilled>(e =>
        {
            ++kills;
            bool hero = e.Attacker?.DesignerClassName.StartsWith("npc_dota_hero_", StringComparison.Ordinal) == true;
            if (hero) ++heroKills;
            if (kills <= 3 || (hero && heroKills <= 3))
            {
                string tag = hero && heroKills <= 3 ? $" hero #{heroKills}" : "";
                log.Info($"kill #{kills}{tag}: victim={e.VictimIndex}/{e.Victim?.DesignerClassName ?? "unknown"} " +
                         $"attacker={e.AttackerIndex}/{e.Attacker?.DesignerClassName ?? "unknown"}");
            }
            if (!armed) return;
            armed = false;
            thrown = true;
            throw new InvalidOperationException("Intentional event failure");
        });
        framework.Events.Subscribe<EntityKilled>(_ =>
        {
            if (!thrown) return;
            thrown = false;
            log.Info("Event isolation PASS");
        });
        framework.Events.Subscribe<PlayerUsedAbility>(e =>
        {
            if (++casts <= 3) log.Info($"cast #{casts}: {e}");
        });
        console.AddCommand("ds_test_events", "Show totals or arm one failure with throw.", command =>
        {
            if (command.ArgCount == 2 && command.GetArg(1) == "throw")
            {
                armed = true;
                log.Info("One failure armed for the next entity_killed.");
            }
            log.Info($"TestPlugin events states={states} kills={kills} casts={casts}");
        });
        server.MapStarted += map => log.Info($"TestPlugin map start: {map}");
        server.MapEnded += map => log.Info($"TestPlugin map end: {map}");
        console.AddCommand("ds_test_timers", "Test timers or arm an unload probe.", command =>
        {
            if (command.ArgCount == 2 && command.GetArg(1) == "unload")
            {
                server.Once(10, () => log.Error("FAIL unload probe fired"));
                log.Info("Unload probe armed. Reload TestPlugin or change map within 10 simulation seconds.");
                return;
            }
            double start = server.GameTime;
            int frames = 0, singles = 0, repeats = 0;
            bool ok = true;
            log.Info($"Timer test started at {start:F3}");
            server.NextFrame(() => { ++frames; ok &= server.GameTime > start && framework.IsMainThread; });
            server.Once(0.5, () => { ++singles; ok &= server.GameTime - start >= 0.499 && framework.IsMainThread; });
            server.NextFrame(() => ok = false).Cancel();
            ITimerHandle repeating = null;
            repeating = server.Repeat(0.2, () =>
            {
                ok &= framework.IsMainThread;
                if (++repeats == 3) repeating.Cancel();
            });
            server.Once(1.5, () =>
            {
                repeating.Cancel();
                ok &= frames == 1 && singles == 1 && repeats == 3 && framework.IsMainThread;
                log.Info($"Timers {(ok ? "PASS" : "FAIL")} next={frames} once={singles} repeat={repeats} elapsed={server.GameTime - start:F3}");
            });
        });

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

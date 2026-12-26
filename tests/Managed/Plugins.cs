using System;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading.Tasks;
using DotaSharp.API;
using DotaSharp.Core;
using Api = DotaSharp.Core.Bootstrap.NativeApi;

internal static unsafe partial class Program
{
    private static readonly delegate* unmanaged<byte*, uint, int> Plugins = &Bootstrap.Plugins;

    private static void Command(string command, params string[] expected)
    {
        Lines.Clear();
        byte[] bytes = Encoding.UTF8.GetBytes(command);
        fixed (byte* text = bytes)
            Check(Plugins(text, (uint)bytes.Length) == 0);
        foreach (string part in expected)
            if (!Lines.Any(line => line.Contains(part)))
                throw new Exception($"{command} expected {part}, got {string.Join(Environment.NewLine, Lines)}");
    }

    private static void TestPlugins()
    {
        string root = Path.GetFullPath("../../plugins", AppContext.BaseDirectory);
        Check(!Directory.Exists(root));
        void Install(string source, string name, string assembly = "Fixture")
        {
            string target = Directory.CreateDirectory(Path.Combine(root, name)).FullName;
            foreach (string file in Directory.GetFiles("build/" + source))
                File.Copy(file, Path.Combine(target, Path.GetFileName(file).Replace(assembly, name)), true);
        }

        try
        {
            Install("first", "Alpha");
            Install("second", "Beta");
            string bad = Path.Combine(Directory.CreateDirectory(Path.Combine(root, "Bad")).FullName, "Bad.dll");
            File.WriteAllText(bad, "invalid");
            byte version = 49;
            Api api = new() { Version = 9, Size = 64, Log = &Log, Console = Bridge, QueryEntities = EntityBridge,
                              ReadWearables = WearableBridge,
                              ReadHealth = HealthBridge, MainThreadId = Framework.GetCurrentThreadId(),
                              FrameworkVersion = &version, VersionLength = 1 };
            Lines.Clear();
            Check(Init(&api) == 0);
            Check(Lines.Contains("[Info] load first") && Lines.Contains("[Info] load second"));
            Check(Lines.Any(line => line.Contains("Bad load failed")));
            Task.Run(() => Check(Plugins(null, 0) == 4)).GetAwaiter().GetResult();
            Command("list", "Loaded plugins: 2", "Alpha: Fixture 1 by Tests", "Beta:");
            foreach (string name in new[] { "../Alpha", @"..\Beta", "C:bad", "CON", "a.", "a/b", "a b" })
                Command("load " + name, "Usage:");
            Command("load alpha", "already loaded");
            var scope = (IFramework)AppContext.GetData("scope");
            var logger = scope.Logger;
            Command("unload Beta", "unload second", "context collected");
            Check(!scope.IsMainThread);
            CheckDisposed(() => logger.Info("stale"));
            CheckDisposed(() => _ = scope.Version);
            Command("load Beta", "load second");
            var oldScope = (IFramework)AppContext.GetData("scope");
            Check(oldScope.Entities.TryCapture(7, out var saved));
            Command("reload Beta", "unload second", "context collected", "load second");
            var replacement = (IFramework)AppContext.GetData("scope");
            Check(!oldScope.Entities.TryRead(saved, out _) && !replacement.Entities.TryRead(saved, out _));
            Check(!oldScope.Entities.TryGetHealth(saved, out _) && !replacement.Entities.TryGetHealth(saved, out _));
            Check(!oldScope.Entities.TryGetWearables(saved, out _, out _) &&
                  !replacement.Entities.TryGetWearables(saved, out _, out _));
            Check(replacement.Entities.TryCapture(7, out _));
            for (int i = 0; i < 10; i++)
            {
                Command("reload Alpha", "unload first", "context collected", "load first");
                Check(Lines.Count(line => line == "[Info] load first") == 1);
            }

            Install("sample/addons/dotasharp/plugins/HelloPlugin", "Alpha", "HelloPlugin");
            Command("reload Alpha", "unload first", "context collected", "HelloPlugin 1.0.0 loaded.");
            File.WriteAllText(Path.Combine(root, "Alpha", "Alpha.dll"), "broken");
            Command("reload Alpha", "HelloPlugin 1.0.0 unloaded.", "Alpha load failed");
            Command("list", "Loaded plugins: 1", "Beta:");
            Install("first", "Alpha");
            AppContext.SetData("fail", "load");
            Command("load Alpha", "Load exception", "context collected", "Alpha load failed");
            Check(!((IFramework)AppContext.GetData("scope")).IsMainThread);
            AppContext.SetData("fail", "unload");
            Command("load Alpha", "load first");
            Command("unload Alpha", "Unload exception", "context collected");
            AppContext.SetData("fail", "leak");
            Command("load Alpha", "load first");
            Command("unload Alpha", "context was not collected");
            AppContext.SetData("root", null);
            AppContext.SetData("fail", null);
            foreach (string name in new[] { "TestPlugin", "ThrowingPlugin" })
                Install("testplugins/addons/dotasharp/plugins/" + name, name, name);
            Command("load TestPlugin", "Loaded TestPlugin");
            TestEntityCommands();
            fixed (byte* key = "ds_test_events\0"u8, arm = "throw\0"u8)
            {
                byte** args = stackalloc byte*[2] { key, arm };
                notify(key, -1, 2, args);
                Check(SendEvent(1, 3, 5, 6, null) == 5);
                for (int i = 0; i < 20; ++i) Check(SendEvent(1, 3, 5, 6, null) == 0);
                Check(Lines.Count(line => line.Contains("kill #")) == 3);
                Check(Lines.Count(line => line.Contains("Event isolation PASS")) == 1);
                notify(key, -1, 1, args);
                Check(Lines.Any(line => line.Contains("kills=21")));
                Check(Lines.Count(line => line.Contains("victim=5/unknown attacker=6/unknown")) == 3);
                fixed (byte* hero = "npc_dota_hero_axe\0"u8, creep = "npc_dota_creep\0"u8)
                    for (int i = 0; i < 10; ++i) Check(Notify(1, 3, 5, 6, null, creep, hero) == 0);
                Check(Lines.Count(line => line.Contains("hero #")) == 3);
                Check(Lines.Count(line => line.Contains("victim=5/npc_dota_creep attacker=6/npc_dota_hero_axe")) == 3);
            }
            Lines.Clear();
            bool deferred = false;
            using (Bootstrap.Services.Events.Subscribe<GameStateChanged>(_ =>
            {
                fixed (byte* text = "reload TestPlugin"u8)
                    Check(Plugins(text, 17) == 0);
                deferred = !Lines.Any(line => line.Contains("Loaded TestPlugin"));
            }))
            {
                Check(SendEvent(0, 0, 0, 0, null) == 0 && deferred);
                Check(Lines.Any(line => line.Contains("TestPlugin load context collected")));
                Check(Lines.Count(line => line.Contains("state #1")) == 1);
            }
            Lines.Clear();
            Check(SendEvent(0, 0, 0, 0, null) == 0);
            Check(Lines.Count(line => line.Contains("state #1")) == 1);
            fixed (byte* hero = "npc_dota_hero_axe\0"u8, creep = "npc_dota_creep\0"u8)
                for (int i = 0; i < 6; ++i) Check(Notify(1, 3, 5, 6, null, creep, hero) == 0);
            Check(Lines.Count(line => line.Contains("kill #")) == 3 && Lines.Count(line => line.Contains("hero #")) == 3);
            Command("load ThrowingPlugin", "Intentional failure", "context collected");
            Check(!Values.ContainsKey("ds_test_throw"));
            Values.Add("sv_cheats", "1");
            fixed (byte* key = "ds_test_run\0"u8)
            {
                byte** args = stackalloc byte*[1] { key };
                for (int i = 0; i < 2; i++)
                {
                    Lines.Clear();
                    notify(key, -1, 1, args);
                    foreach (string type in new[] { "bool", "int", "float", "string" })
                    {
                        Check(Lines.Count(line => line.Contains($"ds_test_{type} changed:")) == 1);
                        Check(Lines.Any(line => line.Contains($"{type}: PASS")));
                    }
                    Check(Lines.Any(line => line.Contains("sv_cheats: PASS")) && Values["sv_cheats"] == "1");
                }
            }
            Values.Remove("sv_cheats");
            StartMap();
            fixed (byte* key = "ds_test_timers\0"u8)
            {
                byte** args = stackalloc byte*[1] { key };
                notify(key, -1, 1, args);
                for (int i = 0; i < 40; ++i) Check(Event(0, 0.05, null) == 0);
                Check(Lines.Any(line => line.Contains("Timers PASS")));
                notify(key, -1, 1, args);
                Command("reload TestPlugin", "context collected", "Loaded TestPlugin");
                for (int i = 0; i < 40; ++i) Check(Event(0, 0.05, null) == 0);
                Check(!Lines.Any(line => line.Contains("Timers ")));
            }
            Lines.Clear();
            Check(Stop() == 0 && Plugins(null, 0) == 3);
            Check(Lines.Contains("[Info] unload second") && Lines.Any(line => line.Contains("Beta load context collected")));
            Check(Values.Count == 0);
            Console.WriteLine("Plugin tests passed.");
        }
        finally
        {
            Stop();
            if (Directory.Exists(root)) Directory.Delete(root, true);
        }
    }

    private static void CheckDisposed(Action action)
    {
        try { action(); }
        catch (ObjectDisposedException) { return; }
        throw new Exception("Plugin services still active");
    }
}

using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading.Tasks;
using DotaSharp.Core;
using Api = DotaSharp.Core.Bootstrap.NativeApi;

internal static unsafe partial class Program
{
    private static readonly List<string> Lines = new();
    private static readonly delegate* unmanaged<Api*, int> Init = &Bootstrap.Initialize;
    private static readonly delegate* unmanaged<byte*, uint, int> Ping = &Bootstrap.Ping;
    private static readonly delegate* unmanaged<int> Stop = &Bootstrap.Shutdown;

    [UnmanagedCallersOnly]
    private static void Log(byte* p) => Lines.Add(Marshal.PtrToStringUTF8((nint)p));

    private static void Check(bool ok, [System.Runtime.CompilerServices.CallerArgumentExpression("ok")] string check = "")
    {
        if (!ok) throw new Exception(check);
    }

    private static void Main(string[] args)
    {
        if (args is ["plugins"])
        {
            TestPlugins();
            return;
        }
        Check(sizeof(Api) == 64 && sizeof(EntityToken) == 40 && sizeof(EntityRow) == 296 &&
              sizeof(WearableRow) == 272 && Init(null) == 1);
        byte* version = stackalloc byte[2] { 118, 51 };
        Api api = new() { Version = 1, Size = 64, Log = &Log, Console = Bridge, QueryEntities = EntityBridge,
                          ReadWearables = WearableBridge,
                          ReadHealth = HealthBridge, MainThreadId = Framework.GetCurrentThreadId(),
                          FrameworkVersion = version, VersionLength = 2 };
        Check(Init(&api) == 1);
        api.Version = 3;
        Check(Init(&api) == 1);
        api.Version = 4;
        Check(Init(&api) == 1);
        api.Version = 5;
        Check(Init(&api) == 1);
        api.Version = 6;
        api.Size = 40;
        Check(Init(&api) == 1);
        api.Size = 48;
        Check(Init(&api) == 1);
        api.Version = 7;
        Check(Init(&api) == 1);
        api.Size = 56;
        Check(Init(&api) == 1);
        api.Version = 8;
        Check(Init(&api) == 1);
        api.Size = 64;
        Check(Init(&api) == 1);
        api.Version = 10;
        Check(Init(&api) == 1);
        api.Version = 9;
        api.Size = 63;
        Check(Init(&api) == 1);
        api.Size = 64;
        api.ReadWearables = 0;
        Check(Init(&api) == 1);
        api.ReadWearables = WearableBridge;
        api.ReadHealth = 0;
        Check(Init(&api) == 1);
        api.ReadHealth = HealthBridge;
        api.QueryEntities = 0;
        Check(Init(&api) == 1);
        api.QueryEntities = EntityBridge;
        api.Log = null;
        Check(Init(&api) == 1);
        api.Log = &Log;
        api.VersionLength = 129;
        Check(Init(&api) == 1);
        api.VersionLength = 2;
        var copy = api;
        Task.Run(() => { var other = copy; Check(Init(&other) == 4); }).GetAwaiter().GetResult();
        Check(Lines.Count == 0);

        DotaSharp.API.EntityRef previous = null;
        for (int i = 0; i < 5; i++)
        {
            api.Size = (uint)(64 + i);
            Check(Init(&api) == 0 && Init(&api) == 3);
            var services = Bootstrap.Services;
            Check(services.Version == "v3" && services.IsMainThread);
            TestConsole(services.Console);
            TestTimers(services);
            TestEvents(services);
            Check(!services.Entities.TryRead(previous, out _));
            previous = TestEntities(services);
            var logger = services.Logger;
            logger.Warning("test");
            Check(Lines[^1] == "[Warning] test");
            int count = Lines.Count;
            Task.Run(() =>
            {
                Check(!services.IsMainThread && Ping(null, 0) == 4 && Stop() == 4);
                try { logger.Info("wrong thread"); }
                catch (InvalidOperationException) { return; }
                throw new Exception("Worker logging succeeded");
            }).GetAwaiter().GetResult();
            Check(Lines.Count == count && Ping(null, 1) == 1);
            byte invalid = 255;
            Check(Ping(&invalid, 1) == 2);
            string trace = string.Join("", Lines.GetRange(count, Lines.Count - count));
            Check(trace.Contains("[Error] System.Text.DecoderFallbackException:") &&
                  trace.Contains("DotaSharp.Core.Bootstrap.Ping("));
            Check(Ping(null, 0) == 0 && Lines[^1] == "[Info] pong");
            string longText = new string('\u754c', 1365);
            fixed (byte* bytes = Encoding.UTF8.GetBytes(longText))
            {
                Lines.Clear();
                Check(Ping(bytes, 4095) == 0);
                Check(string.Concat(Lines).Replace("[Info] ", "") == "pong " + longText);
            }
            Check(Stop() == 0 && Stop() == 3 && Ping(null, 0) == 3);
            Check(!services.Entities.TryRead(previous, out _) && services.Entities.Enumerate() == null);
            Check(!services.Entities.TryGetHealth(previous, out _));
            Check(Values.Count == 0 && Bootstrap.Services == null && !services.IsMainThread);
            try { logger.Error("stale"); }
            catch (ObjectDisposedException) { continue; }
            throw new Exception("Disposed logger succeeded");
        }
        Console.WriteLine("Managed API and ABI tests passed.");
    }
}

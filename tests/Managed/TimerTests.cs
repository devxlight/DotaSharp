using System;
using System.Threading.Tasks;
using DotaSharp.API;
using DotaSharp.Core;

internal static unsafe partial class Program
{
    private static readonly delegate* unmanaged<int, double, byte*, int> Event = &Bootstrap.ServerEvent;

    private static void StartMap()
    {
        fixed (byte* name = "dota\0"u8) Check(Event(1, 0, name) == 0);
    }

    private static void TestTimers(IFramework services)
    {
        var server = services.Server;
        int starts = 0, ends = 0, frames = 0, singles = 0, repeats = 0, cancelled = 0;
        server.MapStarted += _ => throw new Exception("map test");
        server.MapStarted += name => starts += name == "dota" ? 1 : 0;
        server.MapEnded += name => ends += name == "dota" ? 1 : 0;
        server.NextFrame(() =>
        {
            frames++;
            server.NextFrame(() => frames++);
        });
        server.Once(0.1, () => singles++);
        var handle = server.NextFrame(() => cancelled++);
        handle.Cancel();
        handle.Cancel();
        ITimerHandle repeat = null;
        repeat = server.Repeat(0.05, () => { if (++repeats == 2) repeat.Cancel(); });
        server.Repeat(0.01, () => throw new Exception("timer test"));
        Check(Event(0, 0.05, null) == 0 && frames == 0);
        StartMap();
        Check(starts == 1 && Lines.Exists(x => x.Contains("map test")));
        Check(Event(0, double.NaN, null) == 1 && Event(0, 0, null) == 1);
        Task.Run(() =>
        {
            Check(Event(0, 0.05, null) == 4);
            try { server.NextFrame(() => { }); }
            catch (InvalidOperationException) { return; }
            throw new Exception("Timer scheduled from worker");
        }).GetAwaiter().GetResult();
        Check(Event(0, 0.05, null) == 0 && frames == 1 && singles == 0 && repeats == 1);
        Check(Event(0, 0.05, null) == 0 && frames == 2 && singles == 1 && repeats == 2);
        Check(Event(0, 0.05, null) == 0 && repeats == 2 && cancelled == 0);
        Check(Lines.Exists(x => x.Contains("timer test")));
        server.Once(0.01, () => cancelled++);
        Check(Event(2, 0, null) == 0 && ends == 1 && server.GameTime == 0);
        Check(Event(2, 0, null) == 0 && ends == 1);
        StartMap();
        Check(Event(0, 0.05, null) == 0 && starts == 2 && cancelled == 0);
        var scope = ((Framework)services).CreateScope();
        scope.Server.NextFrame(() => cancelled++);
        scope.Server.MapEnded += _ => cancelled++;
        scope.Close();
        CheckDisposed(() => scope.Server.Once(1, () => { }));
        Check(Event(0, 0.05, null) == 0 && Event(2, 0, null) == 0 && cancelled == 0);

        // Late starts use the same ABI. End must reuse the copied name, including fallback.
        string started = null, ended = null;
        server.MapStarted += name => started = name;
        server.MapEnded += name => ended = name;
        foreach (var expected in new[] { "workshop/123/Dota_Test", "" })
        {
            byte[] buffer = System.Text.Encoding.UTF8.GetBytes(expected + "\0");
            fixed (byte* name = buffer) Check(Event(1, 0, name) == 0);
            Array.Clear(buffer);
            Check(started == expected && Event(2, 0, null) == 0 && ended == expected);
        }
    }
}

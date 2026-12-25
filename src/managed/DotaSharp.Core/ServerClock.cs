using System;
using System.Collections.Generic;
using DotaSharp.API;

namespace DotaSharp.Core;

// One clock per host session. Only the server thread mutates its queues.
internal sealed class ServerClock
{
    internal readonly List<PluginServer> Scopes = new();
    internal readonly List<Scheduled> Queue = new();
    internal double Time { get; private set; }
    private string map;
    private bool ticking;

    internal sealed class Scheduled(PluginServer owner, double due, double period, Action callback) : ITimerHandle
    {
        internal readonly PluginServer Owner = owner;
        internal double Due = due;
        internal readonly double Period = period;
        internal Action Callback = callback;

        public void Cancel()
        {
            Owner.Check();
            Callback = null;
        }
    }

    internal void Start(string name)
    {
        if (map != null) End();
        map = name;
        foreach (var scope in Scopes.ToArray()) scope.Notify(true, name);
    }

    internal void End()
    {
        if (map == null) return;
        string previous = map;
        map = null;
        foreach (var scope in Scopes.ToArray()) scope.Notify(false, previous);
        foreach (var item in Queue) item.Callback = null;
        Queue.Clear();
        Time = 0;
    }

    internal void Remove(PluginServer owner)
    {
        Scopes.Remove(owner);
        foreach (var item in Queue)
            if (item.Owner == owner) item.Callback = null;
        if (!ticking) Queue.RemoveAll(item => item.Callback == null);
    }

    internal void Advance(double delta)
    {
        if (map == null || ticking) return;
        Time += delta;
        ticking = true;
        try
        {
            // Work scheduled from a callback starts on a later simulation tick.
            int count = Queue.Count;
            for (int i = 0; i < count; ++i)
            {
                var item = Queue[i];
                var callback = item.Callback;
                if (callback == null || item.Due > Time + 1e-9) continue;
                if (item.Period == 0) item.Callback = null;
                else item.Due = Time + item.Period;
                try { callback(); }
                catch (Exception error)
                {
                    item.Callback = null;
                    item.Owner.Report(error);
                }
            }
        }
        finally
        {
            ticking = false;
            Queue.RemoveAll(item => item.Callback == null);
        }
    }
}

internal sealed class PluginServer : IServer
{
    private readonly Framework owner;
    private readonly ServerClock clock;
    private Action<string> started, ended;
    private bool closed;

    internal PluginServer(Framework owner, ServerClock clock)
    {
        this.owner = owner;
        this.clock = clock;
        clock.Scopes.Add(this);
    }

    internal void Check()
    {
        ObjectDisposedException.ThrowIf(closed, this);
        if (!owner.IsMainThread) throw new InvalidOperationException("Server access requires the game main thread.");
    }

    public double GameTime { get { Check(); return clock.Time; } }
    public event Action<string> MapStarted
    {
        add { Check(); started += value; }
        remove { Check(); started -= value; }
    }
    public event Action<string> MapEnded
    {
        add { Check(); ended += value; }
        remove { Check(); ended -= value; }
    }

    internal void Report(Exception error) => owner.Error($"Server callback failed: {error}");

    internal void Notify(bool start, string name)
    {
        var handlers = start ? started : ended;
        if (handlers == null) return;
        foreach (Action<string> handler in handlers.GetInvocationList())
        {
            if (closed) break;
            try { handler(name); }
            catch (Exception error) { Report(error); }
        }
    }

    public ITimerHandle NextFrame(Action callback) => Schedule(0, false, callback);
    public ITimerHandle Once(double seconds, Action callback) => Schedule(seconds, false, callback);
    public ITimerHandle Repeat(double seconds, Action callback) => Schedule(seconds, true, callback);

    private ITimerHandle Schedule(double seconds, bool repeat, Action callback)
    {
        Check();
        ArgumentNullException.ThrowIfNull(callback);
        if (!double.IsFinite(seconds) || seconds < 0 || (repeat && seconds == 0))
            throw new ArgumentOutOfRangeException(nameof(seconds));
        var timer = new ServerClock.Scheduled(this, clock.Time + seconds, repeat ? seconds : 0, callback);
        clock.Queue.Add(timer);
        return timer;
    }

    internal void Close()
    {
        closed = true;
        started = ended = null;
        clock.Remove(this);
    }
}

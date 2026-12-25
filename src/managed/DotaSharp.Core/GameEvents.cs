using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using DotaSharp.API;

namespace DotaSharp.Core;

internal sealed class GameEvents(Framework owner) : IGameEvents
{
    public IDisposable Subscribe<T>(Action<T> handler) where T : GameEvent
    {
        ArgumentNullException.ThrowIfNull(handler);
        if (!owner.IsMainThread) throw new InvalidOperationException("Events require an active main-thread scope.");
        if (typeof(T) != typeof(EntityKilled) && typeof(T) != typeof(GameStateChanged) &&
            typeof(T) != typeof(PlayerUsedAbility))
            throw new ArgumentException("Subscribe to a concrete event.");
        return owner.Bus.Add(owner, typeof(T), e => handler((T)e));
    }
}

internal sealed class EventBus
{
    private sealed class Subscription(EventBus bus, Framework owner, Type type, Action<GameEvent> callback) : IDisposable
    {
        internal readonly Framework Owner = owner;
        internal readonly Type Type = type;
        internal Action<GameEvent> Handler = callback;

        public void Dispose()
        {
            if (Handler == null) return;
            if (!Owner.IsMainThread) throw new InvalidOperationException("Dispose on the game thread.");
            Handler = null;
            bus.listeners.Remove(this);
        }
    }

    private readonly List<Subscription> listeners = new();
    private readonly Queue<Action> pending = new();
    private int depth;
    internal bool Dispatching => depth != 0;

    internal IDisposable Add(Framework owner, Type type, Action<GameEvent> callback)
    {
        var item = new Subscription(this, owner, type, callback);
        listeners.Add(item);
        return item;
    }

    internal void Remove(Framework owner)
    {
        foreach (var item in listeners.ToArray())
            if (item.Owner == owner) item.Dispose();
    }

    internal void AfterDispatch(Action command)
    {
        if (Dispatching) pending.Enqueue(command);
        else command();
    }

    internal bool Publish(GameEvent value)
    {
        ++depth;
        try { return Notify(value); }
        finally
        {
            if (--depth == 0)
                while (pending.TryDequeue(out var command)) command();
        }
    }

    // Drop the snapshot and exception locals before collecting a reloaded plugin.
    [MethodImpl(MethodImplOptions.NoInlining)]
    private bool Notify(GameEvent value)
    {
        bool ok = true;
        foreach (var item in listeners.ToArray())
        {
            if (item.Type != value.GetType() || item.Handler == null) continue;
            try { item.Handler(value); }
            catch (Exception error)
            {
                ok = false;
                try { item.Owner.Error($"Game event {item.Type.Name}: {error}"); }
                catch { /* Even a broken exception formatter must not interrupt delivery. */ }
            }
        }
        return ok;
    }
}

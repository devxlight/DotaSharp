using System;
using System.Linq;
using System.Threading.Tasks;
using DotaSharp.API;
using DotaSharp.Core;

internal static unsafe partial class Program
{
    private static readonly delegate* unmanaged<int, int, int, int, byte*, int> SendEvent = &Bootstrap.GameNotification;

    // Stand in for the native side of ABI 5. Exercise the real unmanaged entry point.
    private sealed class FakeManager
    {
        public int Fire(EntityKilled e) =>
            SendEvent(1, (e.VictimIndex.HasValue ? 1 : 0) | (e.AttackerIndex.HasValue ? 2 : 0),
                      e.VictimIndex ?? 0, e.AttackerIndex ?? 0, null);
    }

    private static void TestEvents(IFramework root)
    {
        var manager = new FakeManager();
        var scope = ((Framework)root).CreateScope();
        int calls = 0, skipped = 0, added = 0, states = 0;
        EntityKilled kill = null;
        PlayerUsedAbility cast = null;
        IDisposable later = null;
        scope.Events.Subscribe<EntityKilled>(e =>
        {
            kill = e;
            if (++calls != 1) return;
            later.Dispose();
            scope.Events.Subscribe<EntityKilled>(_ => ++added);
        });
        later = scope.Events.Subscribe<EntityKilled>(_ => ++skipped);
        scope.Events.Subscribe<GameStateChanged>(_ => ++states);
        scope.Events.Subscribe<PlayerUsedAbility>(e => cast = e);
        Check(manager.Fire(new EntityKilled(0, null)) == 0 && kill == new EntityKilled(0, null));
        Check(skipped == 0 && added == 0);
        StartMap();
        Check(manager.Fire(new EntityKilled(0, null)) == 0 && calls == 2 && added == 1 && skipped == 0);
        Check(Event(2, 0, null) == 0);
        StartMap();
        Check(manager.Fire(new EntityKilled(null, 0)) == 0 && kill == new EntityKilled(null, 0));
        Check(SendEvent(2, 0, 0, 0, null) == 0 && cast == new PlayerUsedAbility(null));
        byte empty = 0;
        Check(SendEvent(2, 0, 0, 0, &empty) == 0 && cast.AbilityName == "");
        fixed (byte* name = "blink\0"u8)
            Check(SendEvent(2, 0, 0, 0, name) == 0 && cast.AbilityName == "blink");
        Check(SendEvent(9, 0, 0, 0, null) == 1 && SendEvent(1, 4, 0, 0, null) == 1);
        Task.Run(() => Check(SendEvent(0, 0, 0, 0, null) == 4)).GetAwaiter().GetResult();
        int shutdown = -1;
        scope.Events.Subscribe<GameStateChanged>(_ => throw new Exception("event failure"));
        scope.Events.Subscribe<GameStateChanged>(_ => shutdown = Stop());
        Check(SendEvent(0, 0, 0, 0, null) == 5 && states == 1 && shutdown == 3);
        Check(Lines.Any(line => line.Contains("event failure")));
        int nested = 0;
        bool drained = false;
        scope.Events.Subscribe<EntityKilled>(_ =>
        {
            if (++nested != 1)
            {
                scope.Bus.AfterDispatch(() => drained = true);
                return;
            }
            Check(manager.Fire(new EntityKilled(2, 3)) == 0 && !drained);
        });
        Check(manager.Fire(new EntityKilled(4, 5)) == 0 && drained && nested == 2);
        scope.Close();
        Check(SendEvent(0, 0, 0, 0, null) == 0 && states == 1);
    }
}

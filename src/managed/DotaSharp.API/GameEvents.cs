#nullable enable
using System;

namespace DotaSharp.API;

public interface IGameEvents
{
    IDisposable Subscribe<T>(Action<T> handler) where T : GameEvent;
}

public abstract record GameEvent
{
    private protected GameEvent() { }
}

public sealed record GameStateChanged : GameEvent;
/// <summary>Copied occupant at observation time. An index can be reused.</summary>
public sealed record EntitySnapshot(int Index, string DesignerClassName);

public sealed record EntityKilled(int? VictimIndex, int? AttackerIndex) : GameEvent
{
    public EntitySnapshot? Victim { get; init; }
    public EntitySnapshot? Attacker { get; init; }
}
public sealed record PlayerUsedAbility(string? AbilityName) : GameEvent;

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
public sealed record EntityKilled(int? VictimIndex, int? AttackerIndex) : GameEvent;
public sealed record PlayerUsedAbility(string? AbilityName) : GameEvent;

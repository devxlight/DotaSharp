using System;
using System.Collections.Generic;

namespace DotaSharp.API;

public interface IPluginConsole
{
    void AddCommand(string name, string description, Action<CommandInfo> callback);
    bool RemoveCommand(string name);
    IConVar<T> CreateConVar<T>(string name, T defaultValue, string description);
}

public readonly record struct CommandCaller(int PlayerSlot)
{
    public bool IsServer => PlayerSlot == -1;
}

public sealed record CommandInfo(CommandCaller Caller, IReadOnlyList<string> Arguments)
{
    public int ArgCount => Arguments.Count;
    public string GetArg(int index) => Arguments[index];
}

public interface IConVar<T>
{
    T Value { get; set; }
    event Action<T, T> ValueChanged;
}

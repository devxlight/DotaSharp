using System;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using DotaSharp.API;

namespace DotaSharp.Core;

internal sealed unsafe class PluginConsole(Framework owner, nint address) : IPluginConsole
{
    private static readonly Dictionary<string, PluginConsole> Owners = new(StringComparer.OrdinalIgnoreCase);
    private readonly Dictionary<string, Action<CommandInfo>> commands = new(StringComparer.OrdinalIgnoreCase);
    private readonly Dictionary<string, Action<string, string>> variables = new(StringComparer.OrdinalIgnoreCase);
    private readonly List<Action> detach = new();
    private bool closed;

    private void Check()
    {
        ObjectDisposedException.ThrowIf(closed, this);
        if (!owner.IsMainThread) throw new InvalidOperationException("Console access requires the game main thread.");
    }

    private static byte[] Encode(string value)
    {
        ArgumentNullException.ThrowIfNull(value);
        if (value.Contains('\0')) throw new ArgumentException("Embedded NUL in console text.");
        return Encoding.UTF8.GetBytes(value + "\0");
    }

    private static string Decode(byte* value) => Marshal.PtrToStringUTF8((nint)value);

    private string Call(int op, string name, string description = "", string value = "")
    {
        Check();
        if (address == 0) throw new InvalidOperationException("Console bridge unavailable.");
        var call = (delegate* unmanaged<int, byte*, byte*, byte*, delegate* unmanaged<byte*, int, int, byte**, void>, byte*>)address;
        fixed (byte* key = Encode(name), help = Encode(description), data = Encode(value))
        {
            byte* result = call(op, key, help, data, &Dispatch);
            if (result == null) throw new InvalidOperationException($"Console operation {op} failed for '{name}'.");
            string text = Decode(result);
            if (op != 6 && text.Length != 0) throw new InvalidOperationException($"{name}: {text}");
            return text;
        }
    }

    private void Register(int kind, string name, string description, string value)
    {
        Check();
        if (!Regex.IsMatch(name, @"\A[A-Za-z_][A-Za-z0-9_]{0,62}\z"))
            throw new ArgumentException($"Invalid console name '{name}'.");
        if (!Owners.TryAdd(name, this)) throw new InvalidOperationException($"Console name '{name}' already registered.");
        try { Call(kind, name, description, value); }
        catch { Owners.Remove(name); throw; }
    }

    public void AddCommand(string name, string description, Action<CommandInfo> callback)
    {
        ArgumentNullException.ThrowIfNull(callback);
        Register(0, name, description, "");
        commands.Add(name, callback);
    }

    public bool RemoveCommand(string name)
    {
        Check();
        if (!commands.ContainsKey(name)) return false;
        Call(5, name);
        Owners.Remove(name);
        return commands.Remove(name);
    }

    public IConVar<T> CreateConVar<T>(string name, T defaultValue, string description)
    {
        int kind = typeof(T) == typeof(bool) ? 1 : typeof(T) == typeof(int) ? 2 :
                   typeof(T) == typeof(float) ? 3 : typeof(T) == typeof(string) ? 4 :
                   throw new NotSupportedException("Expected bool, int, float or string.");
        var variable = new Variable<T>(this, name);
        Register(kind, name, description, Variable<T>.Format(defaultValue));
        variables.Add(name, variable.Notify);
        detach.Add(variable.Detach);
        return variable;
    }

    private sealed class Variable<T>(PluginConsole console, string name) : IConVar<T>
    {
        internal static string Format(T value) => value switch
        {
            null => throw new ArgumentNullException(nameof(value)),
            bool b => b ? "1" : "0",
            float f when !float.IsFinite(f) => throw new ArgumentOutOfRangeException(nameof(value)),
            _ => Convert.ToString(value, CultureInfo.InvariantCulture)
        };
        private static T Parse(string text) => typeof(T) == typeof(bool) ? (T)(object)(text == "1") :
            (T)Convert.ChangeType(text, typeof(T), CultureInfo.InvariantCulture);
        public T Value
        {
            get => Parse(console.Call(6, name));
            set => console.Call(7, name, value: Format(value));
        }
        private Action<T, T> changed;
        public event Action<T, T> ValueChanged
        {
            add { console.Check(); changed += value; }
            remove { console.Check(); changed -= value; }
        }
        internal void Detach() => changed = null;
        internal void Notify(string before, string after) => changed?.Invoke(Parse(before), Parse(after));
    }

    [UnmanagedCallersOnly]
    private static void Dispatch(byte* key, int slot, int count, byte** args)
    {
        try
        {
            if (Bootstrap.Services?.IsMainThread != true || slot != -1) return;
            string name = Decode(key);
            if (!Owners.TryGetValue(name, out var scope)) return;
            if (scope.commands.TryGetValue(name, out var command))
            {
                var copy = new string[count];
                for (int i = 0; i < count; i++) copy[i] = Decode(args[i]);
                command(new CommandInfo(new(slot), Array.AsReadOnly(copy)));
            }
            else if (count == 2 && scope.variables.TryGetValue(name, out var change))
                change(Decode(args[0]), Decode(args[1]));
        }
        catch (Exception error)
        {
            try { Bootstrap.Services?.Logger.Error($"Console callback failed: {error}"); }
            catch { }
        }
    }

    internal void Close()
    {
        foreach (string name in Owners.Keys)
        {
            if (Owners[name] != this) continue;
            Owners.Remove(name);
            try { Call(5, name); }
            catch (Exception error) { owner.Error(error.Message); }
        }
        foreach (var clear in detach) clear();
        detach.Clear();
        commands.Clear();
        variables.Clear();
        closed = true;
    }
}

using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using DotaSharp.API;

internal static unsafe partial class Program
{
    private static readonly Dictionary<string, string> Values = new(StringComparer.OrdinalIgnoreCase);
    private static delegate* unmanaged<byte*, int, int, byte**, void> notify;
    private static nint result;
    private static nint Bridge => (nint)(delegate* unmanaged<int, byte*, byte*, byte*, delegate* unmanaged<byte*, int, int, byte**, void>, byte*>)&Call;

    [UnmanagedCallersOnly]
    private static byte* Call(int op, byte* key, byte* help, byte* data, delegate* unmanaged<byte*, int, int, byte**, void> callback)
    {
        string name = Marshal.PtrToStringUTF8((nint)key);
        string value = Marshal.PtrToStringUTF8((nint)data);
        notify = callback;
        if (op < 5 && name == "sv_cheats")
        {
            Marshal.FreeCoTaskMem(result);
            result = Marshal.StringToCoTaskMemUTF8("Engine console name already exists");
            return (byte*)result;
        }
        if (op < 5 && (name == "game" || !Values.TryAdd(name, value))) return key;
        if (op == 5 && !Values.Remove(name)) return null;
        if (op == 6)
        {
            Marshal.FreeCoTaskMem(result);
            result = Marshal.StringToCoTaskMemUTF8(Values[name]);
            return (byte*)result;
        }
        if (op == 7)
        {
            string previous = Values[name];
            Values[name] = value;
            fixed (byte* old = Encoding.UTF8.GetBytes(previous + "\0"))
            {
                byte** args = stackalloc byte*[2] { old, data };
                callback(key, -1, 2, args);
            }
        }
        return data + Encoding.UTF8.GetByteCount(value);
    }

    private static void TestConsole(IPluginConsole console)
    {
        void RoundTrip<T>(string name, T initial, T next)
        {
            var v = console.CreateConVar(name, initial, "test");
            Check(initial.Equals(v.Value));
            bool changed = false;
            v.ValueChanged += (a, b) => changed = initial.Equals(a) && next.Equals(b);
            v.Value = next;
            Check(changed && next.Equals(v.Value));
        }
        RoundTrip("enabled", false, true);
        RoundTrip("limit", 5, -12);
        RoundTrip("scale", 1.25f, 0.00015f);
        RoundTrip("title", "", "Dota 界");
        foreach (string bad in new[] { "bad name", "cmd;", "", "LIMIT", "game" })
        {
            try { console.AddCommand(bad, "", _ => { }); }
            catch (Exception e) when (e is ArgumentException or InvalidOperationException) { continue; }
            throw new Exception("Unexpected registration: " + bad);
        }
        int calls = 0;
        console.AddCommand("test", "", info =>
        {
            if (info.Caller.IsServer && info.ArgCount == 2 && info.GetArg(1) == "a b") calls++;
            throw new Exception("callback test");
        });
        fixed (byte* key = "test\0"u8, arg = "a b\0"u8)
        {
            byte** args = stackalloc byte*[2] { key, arg };
            notify(key, 0, 2, args);
            Check(calls == 0);
            notify(key, -1, 2, args);
            Check(calls == 1 && Lines.Exists(x => x.Contains("callback test")));
            Check(console.RemoveCommand("TEST") && !console.RemoveCommand("test"));
            notify(key, -1, 2, args);
            Check(calls == 1);
        }
    }
}

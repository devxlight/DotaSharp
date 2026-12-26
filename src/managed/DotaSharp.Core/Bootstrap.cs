using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using DotaSharp.API;

namespace DotaSharp.Core;

public static unsafe class Bootstrap
{
    private const int Invalid = 1, Failed = 2, Inactive = 3, WrongThread = 4;
    private static volatile Framework current;
    private static PluginManager plugins;
    internal static IFramework Services => current;

    [StructLayout(LayoutKind.Sequential)]
    public struct NativeApi
    {
        public uint Version;
        public uint Size;
        public delegate* unmanaged<byte*, void> Log;
        public byte* FrameworkVersion;
        public uint VersionLength;
        public uint MainThreadId;
        public nint Console;
        public nint QueryEntities;
        public nint ReadHealth;
        public nint ReadWearables;
    }

    private static void Report(delegate* unmanaged<byte*, void> log, Exception error)
    {
        try
        {
            if (current is { } active)
                active.Error(error.ToString());
            else if (log != null)
                Framework.Send(log, "Error", error.ToString());
        }
        catch
        {
            // Diagnostics must never unwind into the native caller.
        }
    }

    [UnmanagedCallersOnly]
    public static int Initialize(NativeApi* api)
    {
        try
        {
            if (api == null || api->Size < sizeof(NativeApi) || api->Version != 9 ||
                api->QueryEntities == 0 || api->ReadHealth == 0 || api->ReadWearables == 0 ||
                api->Log == null || api->FrameworkVersion == null || api->VersionLength is 0 or > 128)
                return Invalid;
            if (api->MainThreadId != Framework.GetCurrentThreadId())
                return WrongThread;
            if (current != null)
                return Inactive;

            string version = new UTF8Encoding(false, true).GetString(api->FrameworkVersion, (int)api->VersionLength);
            current = new Framework(api->MainThreadId, version, api->Log, api->Console,
                                    api->QueryEntities, api->ReadHealth, api->ReadWearables);
            string bin = Path.GetDirectoryName(typeof(Bootstrap).Assembly.Location);
            plugins = new PluginManager(current, Path.GetFullPath("../../plugins", bin));
            current.Info($"DotaSharp.Core running on .NET {Environment.Version}");
            plugins.Discover();
            return 0;
        }
        catch (Exception error)
        {
            Report(api->Log, error);
            try { plugins?.Shutdown(); }
            catch (Exception cleanup) { Report(null, cleanup); }
            plugins = null;
            try { current?.Close(); }
            catch (Exception cleanup) { Report(null, cleanup); }
            current = null;
            return Failed;
        }
    }

    [UnmanagedCallersOnly]
    public static int ServerEvent(int kind, double delta, byte* map)
    {
        try
        {
            var session = current;
            if (session == null) return Inactive;
            if (!session.IsMainThread) return WrongThread;
            switch (kind)
            {
                case 0 when double.IsFinite(delta) && delta > 0 && delta <= 0.1:
                    session.Clock.Advance(delta);
                    break;
                case 1 when map != null:
                    session.Clock.Start(Marshal.PtrToStringUTF8((nint)map));
                    break;
                case 2:
                    session.Clock.End();
                    break;
                default: return Invalid;
            }
            return 0;
        }
        catch (Exception error)
        {
            Report(null, error);
            return Failed;
        }
    }

    [UnmanagedCallersOnly]
    public static int GameNotification(int kind, int fields, int victim, int attacker, byte* ability,
                                       byte* victimClass, byte* attackerClass)
    {
        try
        {
            var session = current;
            if (session == null) return Inactive;
            if (!session.IsMainThread) return WrongThread;
            if ((victimClass != null && (kind != 1 || (fields & 1) == 0)) ||
                (attackerClass != null && (kind != 1 || (fields & 2) == 0))) return Invalid;
            GameEvent value = kind switch
            {
                0 when fields == 0 && ability == null => new GameStateChanged(),
                1 when (fields & ~3) == 0 && ability == null =>
                    new EntityKilled((fields & 1) != 0 ? victim : null, (fields & 2) != 0 ? attacker : null)
                    {
                        Victim = victimClass == null ? null : new EntitySnapshot(victim, Marshal.PtrToStringUTF8((nint)victimClass)),
                        Attacker = attackerClass == null ? null : new EntitySnapshot(attacker, Marshal.PtrToStringUTF8((nint)attackerClass))
                    },
                2 when fields == 0 => new PlayerUsedAbility(Marshal.PtrToStringUTF8((nint)ability)),
                _ => null
            };
            if (value == null) return Invalid;
            return session.Bus.Publish(value) ? 0 : 5;
        }
        catch (Exception error)
        {
            Report(null, error);
            return Failed;
        }
    }

    [UnmanagedCallersOnly]
    public static int Ping(byte* text, uint length)
    {
        var session = current;
        try
        {
            if (session == null)
                return Inactive;
            if (!session.IsMainThread)
                return WrongThread;
            if (length > 4096)
                session.Logger.Warning("ds_ping exceeds 4096 UTF-8 bytes.");
            else if (length == 0)
                session.Logger.Info("pong");
            else if (text == null)
                return Invalid;
            else
                session.Logger.Info("pong " + new UTF8Encoding(false, true).GetString(text, (int)length));
            return 0;
        }
        catch (Exception error)
        {
            Report(null, error);
            return Failed;
        }
    }

    [UnmanagedCallersOnly]
    public static int Plugins(byte* text, uint length)
    {
        try
        {
            if (current == null) return Inactive;
            if (!current.IsMainThread) return WrongThread;
            if (length > 4096 || (length != 0 && text == null)) return Invalid;
            plugins.Command(length == 0 ? "" : new UTF8Encoding(false, true).GetString(text, (int)length));
            return 0;
        }
        catch (Exception error)
        {
            Report(null, error);
            return Failed;
        }
    }

    [UnmanagedCallersOnly]
    public static int Shutdown()
    {
        try
        {
            var session = current;
            if (session == null)
                return Inactive;
            if (!session.IsMainThread)
                return WrongThread;
            if (session.Bus.Dispatching) return Inactive;
            plugins.Shutdown();
            plugins = null;
            session.Close();
            current = null;
            return 0;
        }
        catch (Exception error)
        {
            Report(null, error);
            return Failed;
        }
    }
}

using System;
using System.Runtime.InteropServices;
using System.Text;
using DotaSharp.API;

namespace DotaSharp.Core;

internal sealed unsafe class Framework : IFramework, ILogger
{
    private readonly uint threadId;
    private readonly string version;
    private delegate* unmanaged<byte*, void> log;
    private volatile bool disposed;

    internal Framework(uint threadId, string version, delegate* unmanaged<byte*, void> log, nint bridge,
                       nint queryEntities, nint readHealth, nint readWearables,
                       ServerClock clock = null, EventBus bus = null)
    {
        this.threadId = threadId;
        this.version = version;
        this.log = log;
        this.bridge = bridge;
        this.queryEntities = queryEntities;
        this.readHealth = readHealth;
        this.readWearables = readWearables;
        Entities = new PluginEntities(this, queryEntities, readHealth, readWearables);
        Console = new PluginConsole(this, bridge);
        Bus = bus ?? new EventBus();
        Events = new GameEvents(this);
        Clock = clock ?? new ServerClock();
        Server = new PluginServer(this, Clock);
    }

    [DllImport("kernel32.dll")]
    internal static extern uint GetCurrentThreadId();

    public bool IsMainThread => !disposed && GetCurrentThreadId() == threadId;
    public string Version => !disposed ? version : throw new ObjectDisposedException(nameof(Framework));
    public ILogger Logger => !disposed ? this : throw new ObjectDisposedException(nameof(Framework));

    public void Info(string message) => Write("Info", message);
    public void Warning(string message) => Write("Warning", message);
    public void Error(string message) => Write("Error", message);

    private void Write(string level, string message)
    {
        ObjectDisposedException.ThrowIf(disposed, this);
        if (!IsMainThread)
            throw new InvalidOperationException("Logging requires the game main thread.");

        Send(log, level, message);
    }

    internal static void Send(delegate* unmanaged<byte*, void> log, string level, string message)
    {
        // Keep each console write small and never split a UTF-8 code point.
        ReadOnlySpan<char> remaining = message.Replace('\0', '?');
        Span<byte> buffer = stackalloc byte[512];
        int prefix = Encoding.UTF8.GetBytes($"[{level}] ", buffer);
        var encoder = Encoding.UTF8.GetEncoder();
        do
        {
            encoder.Convert(remaining, buffer[prefix..^1], true, out int chars, out int bytes, out _);
            buffer[prefix + bytes] = 0;
            fixed (byte* line = buffer)
                log(line);
            remaining = remaining[chars..];
        } while (!remaining.IsEmpty);
    }

    private readonly nint bridge, queryEntities, readHealth, readWearables;
    public IEntities Entities { get; }
    public IPluginConsole Console { get; }
    public IGameEvents Events { get; }
    internal EventBus Bus { get; }
    internal ServerClock Clock { get; }
    public IServer Server { get; }
    internal Framework CreateScope() => new(threadId, version, log, bridge, queryEntities, readHealth,
                                            readWearables, Clock, Bus);

    internal void Close()
    {
        Bus.Remove(this);
        ((PluginServer)Server).Close();
        ((PluginConsole)Console).Close();
        disposed = true;
        log = null;
    }
}

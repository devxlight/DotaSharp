namespace DotaSharp.API;

/// <summary>Services for one active framework session.</summary>
public interface IFramework
{
    IEntities Entities { get; }
    IGameEvents Events { get; }
    IPluginConsole Console { get; }
    IServer Server { get; }
    string Version { get; }
    bool IsMainThread { get; }
    ILogger Logger { get; }
}

public interface IServer
{
    double GameTime { get; }
    event System.Action<string> MapStarted;
    event System.Action<string> MapEnded;
    ITimerHandle NextFrame(System.Action callback);
    ITimerHandle Once(double seconds, System.Action callback);
    ITimerHandle Repeat(double seconds, System.Action callback);
}

public interface ITimerHandle
{
    void Cancel();
}

/// <summary>Writes synchronously on the game main thread.</summary>
public interface ILogger
{
    void Info(string message);
    void Warning(string message);
    void Error(string message);
}

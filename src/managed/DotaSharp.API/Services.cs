namespace DotaSharp.API;

/// <summary>Services for one active framework session.</summary>
public interface IFramework
{
    IPluginConsole Console { get; }
    string Version { get; }
    bool IsMainThread { get; }
    ILogger Logger { get; }
}

/// <summary>Writes synchronously on the game main thread.</summary>
public interface ILogger
{
    void Info(string message);
    void Warning(string message);
    void Error(string message);
}

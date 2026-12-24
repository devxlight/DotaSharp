using DotaSharp.API;

public sealed class HelloPlugin : IPlugin
{
    public string ModuleName => "HelloPlugin";
    public string ModuleVersion => "1.0.0";
    public string ModuleAuthor => "DotaSharp";

    private ILogger logger;

    public void Load(IFramework framework)
    {
        logger = framework.Logger;
        logger.Info($"HelloPlugin {ModuleVersion} loaded.");
    }

    public void Unload() => logger.Info($"HelloPlugin {ModuleVersion} unloaded.");
}

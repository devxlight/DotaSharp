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
        var greeting = framework.Console.CreateConVar("ds_greeting", "Hello", "Greeting used by ds_hello.");
        greeting.ValueChanged += (before, after) => logger.Info($"Greeting changed from {before} to {after}.");
        framework.Console.AddCommand("ds_hello", "Greet a name.", command =>
            logger.Info($"{greeting.Value}, {(command.ArgCount > 1 ? command.GetArg(1) : "world")}!"));
        logger.Info($"HelloPlugin {ModuleVersion} loaded.");
    }

    public void Unload() => logger.Info($"HelloPlugin {ModuleVersion} unloaded.");
}

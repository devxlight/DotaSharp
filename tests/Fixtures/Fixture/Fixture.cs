using System;
using DotaSharp.API;

public sealed class Fixture : IPlugin
{
    public string ModuleName => "Fixture";
    public string ModuleVersion => "1";
    public string ModuleAuthor => "Tests";
    private ILogger logger;

    public void Load(IFramework framework)
    {
        logger = framework.Logger;
        framework.Console.AddCommand("fixture_" + Dependency.Value, "Test", _ => logger.Info(ModuleName));
        AppContext.SetData("scope", framework);
        logger.Info("load " + Dependency.Value);
        if (AppContext.GetData("fail") is "load")
            throw new Exception("Load exception");
        if (AppContext.GetData("fail") is "leak")
            AppContext.SetData("root", this);
    }

    public void Unload()
    {
        logger.Info("unload " + Dependency.Value);
        if (AppContext.GetData("fail") is "unload")
            throw new Exception("Unload exception");
    }
}

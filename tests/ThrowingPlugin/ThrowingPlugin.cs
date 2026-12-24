using System;
using DotaSharp.API;

public sealed class ThrowingPlugin : IPlugin
{
    public string ModuleName => "ThrowingPlugin";
    public string ModuleVersion => "1.0.0";
    public string ModuleAuthor => "DotaSharp";

    public void Load(IFramework framework)
    {
        framework.Console.AddCommand("ds_test_throw", "Failed load cleanup test.", _ =>
            framework.Logger.Info("FAIL ds_test_throw survived Load failure"));
        throw new InvalidOperationException("Intentional failure after registering ds_test_throw");
    }

    public void Unload() { }
}

namespace DotaSharp.API;

public interface IPlugin
{
    string ModuleName { get; }
    string ModuleVersion { get; }
    string ModuleAuthor { get; }
    void Load(IFramework framework);
    void Unload();
}

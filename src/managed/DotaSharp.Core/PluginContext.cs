using System;
using System.IO;
using System.Reflection;
using System.Runtime.Loader;
using DotaSharp.API;

namespace DotaSharp.Core;

internal sealed class PluginContext(string path) : AssemblyLoadContext(path, isCollectible: true)
{
    private readonly AssemblyDependencyResolver resolver = new(path);

    protected override Assembly Load(AssemblyName name)
    {
        var api = typeof(IPlugin).Assembly;
        if (AssemblyName.ReferenceMatchesDefinition(name, api.GetName()))
        {
            if (name.Version > api.GetName().Version)
                throw new FileLoadException($"Requires a newer API: {name}");
            return api;
        }

        string dependency = resolver.ResolveAssemblyToPath(name);
        return dependency == null ? null : LoadFromAssemblyPath(dependency);
    }

    protected override nint LoadUnmanagedDll(string name)
    {
        string dependency = resolver.ResolveUnmanagedDllToPath(name);
        return dependency == null ? 0 : LoadUnmanagedDllFromPath(dependency);
    }

    internal static void CopyDirectory(string source, string destination)
    {
        var directory = new DirectoryInfo(source);
        if (directory.Attributes.HasFlag(FileAttributes.ReparsePoint))
            throw new IOException($"Linked directory: {source}");
        Directory.CreateDirectory(destination);
        foreach (var item in directory.EnumerateFileSystemInfos())
        {
            if (item.Attributes.HasFlag(FileAttributes.ReparsePoint))
                throw new IOException($"Linked file or directory: {item.Name}");
            string target = Path.Combine(destination, item.Name);
            if (item is DirectoryInfo)
                CopyDirectory(item.FullName, target);
            else
                File.Copy(item.FullName, target);
        }
    }
}

using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Text.RegularExpressions;
using DotaSharp.API;

namespace DotaSharp.Core;

internal sealed class PluginManager(Framework host, string root)
{
    private sealed class Entry(Framework services, string directory)
    {
        internal readonly Framework Services = services;
        internal readonly string Directory = directory;
        internal PluginContext Context;
        internal IPlugin Plugin;
        internal string Description;
    }

    private readonly Dictionary<string, Entry> active = new(StringComparer.OrdinalIgnoreCase);

    private static bool Valid(string name) =>
        Regex.IsMatch(name, @"\A[A-Za-z0-9_][A-Za-z0-9_.-]{0,127}\z") &&
        !name.EndsWith('.') && !name.Contains("..") &&
        !Regex.IsMatch(name, @"\A(CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])(\.|\z)",
            RegexOptions.IgnoreCase | RegexOptions.CultureInvariant);

    internal void Discover()
    {
        try
        {
            if (!Directory.Exists(root)) return;
            foreach (string directory in Directory.GetDirectories(root).Order(StringComparer.OrdinalIgnoreCase))
            {
                string name = Path.GetFileName(directory);
                if (!Valid(name))
                    host.Warning($"Invalid plugin folder: {name}");
                else if (File.Exists(Path.Combine(directory, name + ".dll")))
                    Load(name);
            }
        }
        catch (Exception error) { Report("discovery", error); }
    }

    internal void Command(string command) => host.Bus.AfterDispatch(() => Execute(command));

    private void Execute(string command)
    {
        string[] args = command.Split((char[])null, StringSplitOptions.RemoveEmptyEntries);
        if (args is ["list"])
        {
            host.Info($"Loaded plugins: {active.Count}");
            foreach (var pair in active)
                host.Info($"{pair.Key}: {pair.Value.Description}");
            return;
        }
        if (args.Length != 2 || !Valid(args[1]) || args[0] is not ("load" or "unload" or "reload"))
        {
            host.Warning("Usage: ds_plugins list | load <name> | unload <name> | reload <name>");
            return;
        }

        string name = args[1];
        if (args[0] == "load")
        {
            if (active.ContainsKey(name)) host.Warning($"{name} already loaded.");
            else Load(name);
            return;
        }
        if (!active.ContainsKey(name))
        {
            host.Warning($"{name} is not loaded.");
            return;
        }
        Release(name);
        if (args[0] == "reload") Load(name);
    }

    internal void Shutdown()
    {
        foreach (string name in active.Keys.ToArray())
            Release(name);
    }

    private void Load(string name)
    {
        if (!TryLoad(name))
        {
            if (active.ContainsKey(name)) Release(name);
            host.Error($"{name} load failed; plugin is unloaded.");
        }
    }

    // Drop reflection locals and plugin exceptions before testing collection.
    [MethodImpl(MethodImplOptions.NoInlining)]
    private bool TryLoad(string name)
    {
        try
        {
            string shadow = Directory.CreateTempSubdirectory("DotaSharp-").FullName;
            var entry = new Entry(host.CreateScope(), shadow);
            active.Add(name, entry);
            if (File.GetAttributes(root).HasFlag(FileAttributes.ReparsePoint))
                throw new IOException("Linked plugins root.");
            PluginContext.CopyDirectory(Path.Combine(root, name), shadow);
            string path = Path.Combine(shadow, name + ".dll");
            entry.Context = new PluginContext(path);
            var types = entry.Context.LoadFromAssemblyPath(path).GetExportedTypes()
                .Where(t => t.IsClass && !t.IsAbstract && typeof(IPlugin).IsAssignableFrom(t)).ToArray();
            if (types.Length != 1)
                throw new InvalidDataException("Expected one public IPlugin implementation.");

            var plugin = (IPlugin)Activator.CreateInstance(types[0]);
            entry.Description = $"{plugin.ModuleName} {plugin.ModuleVersion} by {plugin.ModuleAuthor}";
            entry.Plugin = plugin;
            plugin.Load(entry.Services);
            host.Info($"Loaded {name}: {entry.Description}");
            return true;
        }
        catch (Exception error)
        {
            Report(name, error);
            return false;
        }
    }

    private void Report(string name, Exception error)
    {
        try { host.Error($"{name}: {error}"); }
        catch { host.Error($"{name}: exception diagnostics unavailable."); }
    }

    [MethodImpl(MethodImplOptions.NoInlining)]
    private WeakReference Detach(string name, out string directory)
    {
        active.Remove(name, out var entry);
        directory = entry.Directory;
        host.Bus.Remove(entry.Services);
        try { entry.Plugin?.Unload(); }
        catch (Exception error) { Report(name, error); }
        entry.Services.Close();
        if (entry.Context == null) return null;
        var reference = new WeakReference(entry.Context, trackResurrection: true);
        try { entry.Context.Unload(); }
        catch (Exception error) { Report(name, error); }
        return reference;
    }

    private void Release(string name)
    {
        var reference = Detach(name, out string directory);
        if (reference != null)
        {
            for (int i = 0; i < 10 && reference.IsAlive; i++)
            {
                GC.Collect();
                GC.WaitForPendingFinalizers();
            }
            if (reference.IsAlive)
                host.Warning($"{name} load context was not collected.");
            else
                host.Info($"{name} load context collected.");
        }
        try { Directory.Delete(directory, recursive: true); }
        catch (Exception error) { host.Warning($"Cannot remove {directory}: {error.Message}"); }
    }
}

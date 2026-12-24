# C# plugins

Install only trusted plugins. They execute inside the server process with its
permissions. Load contexts isolate dependencies and support unloading. They
cannot protect the game from native crashes, hangs or unhandled worker exceptions.

## Write and publish

Start with [HelloPlugin](../examples/HelloPlugin/HelloPlugin.cs) and its
[project](../examples/HelloPlugin/HelloPlugin.csproj). Use a net10.0 class
library and reference only DotaSharp.API from the framework. Set
`Private="false"` on the reference so the host supplies the API. Publish
private libraries with your plugin, including the generated .deps.json file.

Export one public, concrete `IPlugin` class with a public parameterless
constructor. Return strings from `ModuleName`, `ModuleVersion` and
`ModuleAuthor`. In `Load(IFramework framework)`, save the services you need
and use `framework.Logger.Info("...")` for console output. The framework's
`Version` identifies the host. Use `ModuleVersion` for your own release.

Construction, metadata reads, Load and Unload run on the game main thread.
Keep them short. In `Unload()`, stop any work you own, dispose resources and
remove external references. Handle partial initialization because the host
also calls Unload if Load throws. Once Unload returns or throws, saved services
and loggers are invalid. IsMainThread returns false and other calls throw
ObjectDisposedException.

From the repository root with the .NET 10 SDK, run

```powershell
dotnet publish examples/HelloPlugin -c Release -o build/sample/addons/dotasharp/plugins/HelloPlugin
```

## Install and manage

Merge `build/sample/addons` into `game/dota/addons` or extract the separate
**HelloPlugin** Actions artifact into `game/dota/`. The framework artifact
ships without plugins. Use one directory per plugin.

```text
game/dota/addons/dotasharp/plugins/HelloPlugin/HelloPlugin.dll
game/dota/addons/dotasharp/plugins/HelloPlugin/HelloPlugin.deps.json
```

The folder and DLL stem must match. Use 1 to 128 ASCII letters, digits,
underscores, dots or hyphens. Begin with a letter, digit or underscore.
Avoid trailing dots, consecutive dots, Windows device names and links.
Commands use the folder name, case-insensitively. The host discovers
`plugins/<Name>/<Name>.dll` at startup.

```text
ds_plugins list
ds_plugins unload HelloPlugin
ds_plugins load HelloPlugin
ds_plugins reload HelloPlugin
```

List shows active plugins. Load starts an inactive plugin. Reload requires
an active plugin. Replace the complete published output before running reload.
The host loads each snapshot from a temporary directory in its own collectible
context, so installed files remain replaceable. Changes take effect only on
load or reload. Use unload before removing a plugin permanently.

**Reload unloads the old instance first.** An Unload exception is logged and
cleanup continues. If the replacement fails, the plugin stays unloaded.
Restore a working publish and use `ds_plugins load HelloPlugin`. Other plugins
remain active. Shutdown unloads all active plugins.

Collection checks force garbage collection on the game thread and may cause a
pause. A warning means the old context survived the check. Look for retained
references or running work. A locked temporary copy can remain until manual
cleanup after server exit.

## In-game verification

1. Start a test server with HelloPlugin installed. Check for one load message
   with version 1.0.0 and one matching entry in `ds_plugins list`.
2. Change ModuleVersion, publish and overwrite the installed files while the
   server runs. Reload several times. Expect one old unload, a collected
   context and one new load each time. Check the version and list count.
3. Unload and load manually. Try `ds_plugins load ../HelloPlugin` and expect
   usage help. Test a broken replacement and recover as described above.
4. Run `meta unload dotasharp`. Check the unload and collection messages and
   command removal. Reload the framework and verify startup discovery again.

Run `./tests/Plugins.ps1` from the repository root on Windows for automated
managed lifecycle tests. CI also runs HelloPlugin through the native host.

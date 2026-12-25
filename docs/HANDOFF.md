# DotaSharp handoff

## Working rules
- Language: this rule depends on who you are. The planning assistant (the Claude
  chat that leads the project) talks to the user in Persian. Codex and any other
  coding agent must always reply in English. All prompts, code, comments, logs,
  docs and commit messages are in English.
- Do not ask for approval between steps. Give one step, wait for the result, check it, then give the next one.
- Keep this file current after every step, including test results, so a new chat with another model or account can continue from it.
- Put every command I must enter separately in its own code block.
- State exact paths and commands. Do not assume I know git.

## Goal
A CounterStrikeSharp-like C# framework for LAN listen servers and online
dedicated Dota 2 servers on Windows x64. Multiplayer remains blocked.
Testing is limited to a local server.

## Locations
- Repo: https://github.com/devxlight/DotaSharp (branch main)
  local: D:\Projects\DotaSharp\DotaSharp
- Metamod fork: https://github.com/devxlight/metamod-source (branch dota2-fix)
  local: D:\Projects\metamod-source
  (D:\Projects\DotaSharp\metamod-source is an old copy, do not use it)
- Game: C:\Program Files (x86)\Steam\steamapps\common\dota 2 beta\game\dota
- Installed: .NET SDK and runtime 10

## Status
- Milestone 7 implemented with ABI 4. Managed tests passed locally. Run
  [the timer checks](PLUGINS.md#milestone-7-checks) on both local server modes.
  Install the framework, HelloPlugin and only TestPlugin from TestPlugins.
- Milestone 6 local checks passed at `05436d8`, build 7052. With `-dedicated`,
  `ds_version`, `ds_dotnet`, `ds_ping`, `ds_hello`, plugin reload, Meta unload/load
  and clean exit with `quit` passed without rejections. On a listen server
  with `map dota`, `ds_version`, `ds_plugins list` and `ds_hello` passed.
  No second client is available. Remote checks remain open and multiplayer
  stays blocked.
- Dedicated observation at `2676f6e` on Windows x64, Dota build 7052.
  `meta list` showed dotasharp and `ds_version` responded before built-ins
  had caller checks. `ds_hello Light` logged
  `slot=-1 target=0 argc=2: rejected: target`. Launch arguments used:

  ```text
  -dedicated -insecure -console -condebug -dx11 +sv_cheats 1 +sv_hibernate_when_empty 0 +dota_surrender_on_disconnect 0 +dota_auto_surrender_all_disconnected_timeout 100000 +map dota
  ```

  Without `sv_hibernate_when_empty 0` the empty server quit immediately.
  Without the surrender settings the empty match ended after 60 seconds.
  These are local test settings only.
- Milestones 1-4 were verified on a running Dota 2 server at commit `fefaae1`.
- Milestone 5 verified on a **local listen server only** at `2676f6e` with
  `map dota`, build 7052. The remote client check remains unverified in milestone 6.
  - Only HelloPlugin and TestPlugin were active. Console edits to bool, int,
    float and string each logged one change. Both `ds_test_run` calls logged
    four changes and five PASS lines each.
  - Registration of `sv_cheats` was refused. Its value was false before and after.
  - `ds_plugins load ThrowingPlugin` failed with the intentional exception.
    Its context was collected, `ds_test_throw` did nothing and the plugin list
    was unchanged. See [the server checklist](PLUGINS.md#milestone-5-server-checks).
- Earlier milestone 5 checks at `6e92367` on a listen server with `map dota`.
  `ds_dotnet` reported active, ABI 3. Console edits to `ds_greeting` raised
  `ValueChanged`. Separate `ds_plugins unload HelloPlugin` and
  `ds_plugins load HelloPlugin` worked and the old load context was collected.
- At `6e92367`, `ds_hello "Dota server"` and `ds_hello Light` were silent with
  HelloPlugin loaded. At `6a38a3a`, the listen-server host console on `map dota`
  confirmed the cause with `Command ds_hello slot=0 target=0 argc=2: rejected: slot`.
- The listen-server fix accepts (-1, CT_NO_TARGET) and (0, 0) as (slot, target).
  Both dispatch as slot -1, preserving the managed API, ABI 3 and `Caller.IsServer`.
  Only rejections are logged.
- Passed at `fb6cff2` on a listen server with `map dota`. `ds_hello "Dota server"`
  printed "Hello, Dota server!". `ds_greeting "Welcome"` logged one change and
  `ds_hello Light` printed "Welcome, Light!". `ds_plugins reload HelloPlugin`
  unloaded the plugin, collected the old context and loaded it again. The
  greeting remained "Welcome".
- Closed the Meta reload name collision reported at `6e92367`
  (`ds_greeting: Engine console name already exists`). At `8975d36` on a
  listen server with `map dota`, Dota server build 7052, five consecutive
  `meta unload` / `meta load` cycles passed without collision or crash.
  After cycle five, `ds_greeting "Final"` logged one change, `ds_hello Light`
  printed "Final, Light!" and the plugin list showed one plugin.
- GitHub CLI authenticated. At `b4067c58d7b0`, [CI run 51681776472](https://github.com/devxlight/DotaSharp/actions/runs/51681776472)
  passed. Both artifacts installed with matching hashes. Two Vulkan launches
  crashed at `amdvlk64.dll+0x22E83BA`, with and without `+map dota`. Retrying
  with `-insecure -console -condebug -dx11 +map dota` reached SIGNONSTATE_FULL
  on server build 7052. The GC requested 7055. No updates were performed.
  Dota recreated console.log at startup, so the prior file length is not
  a valid offset.
  The user saw no output from the batch. Manual `ds_version` showed
  `[Console] [DotaSharp] loaded 0.1.0 (git b4067c58d7b0)`. The full log
  omitted that response too. No batch result is verified. The only matching
  file was `game\dota\cfg\dotasharp_51681776472_20261225023224.cfg` beside
  autoexec.cfg. All 20 commands matched the script (457 ASCII bytes, no BOM
  or NUL, 19 LF and a final CRLF). The log shows autoexec.cfg execution but
  no open, error or marker for the test CFG. Cause unknown.
- Roadmap: docs/ROADMAP.md. Project rules: AGENTS.md.

## History
1. Official MetaMod:Source made Dota 2 close within seconds. Codex found the bug
   (missing memory write access in loader/gamedll.cpp). Fixed in the fork (d957a16).
2. Milestone 1 plugin built. The in-game console needed the -console launch option.
3. meta list showed "No plugins loaded"; meta load failed with
   "File not found: \addons\...". Cause: empty game path from GetGameDir. Fixed in
   3055ec5 by falling back to the server.dll location.
4. Milestone 1 verified: load, ds_version, map dota, unload, reload.
5. Milestone 2 (.NET 10 hosting, b27eb91). The first CI run (413d033) failed on
   reload because hostfxr was unloaded; fixed by pinning it. Verified in game.
6. Milestone 3 (DotaSharp.API, ds_ping, 0eddb93). Verified in game, including
   Unicode text and reload.

7. Milestone 4 (plugin loading and hot reload, `fefaae1`). With the server
   running, we replaced HelloPlugin 1.0.0 with 1.1.0 and ran
   `ds_plugins reload HelloPlugin`. Version 1.1.0 loaded and the old
   `AssemblyLoadContext` was collected.

## Milestone 5 SDK review

Checked alliedmodders/s2sdk dota at `8dcbf239c584b1b0bcc6bba7896b2156252b7f6c`.
CI tracks the branch. In public/interfaces/interfaces.h the interface is
VEngineCvar007. public/tier0/icvar.h defines both Find calls with defensive
lookup, Register calls, GetConVarData and callback removal by registration ref.
public/tier0/convar.h and tier0_perproject/convar.cpp define creation records,
typed callbacks (new then old), CConVarRef Get/Set and CCommand ArgC/ArgV.
CCommandContext has target, CPlayerSlot and a trailing CUtlString.
public/playerslot.h uses -1 for invalid. Native code uses SDK types directly.
Only copied strings and integers cross into managed callbacks.

The SDK's `public/tier0/icvar.h` says callback removal preserves searchable
entries and valid refs. Removal needs the registered index from creation.
Metamod's `core/metamod_plugins.cpp` and Source 2 provider remove tracked
callbacks on unload. In `tier0_perproject/convar.cpp`, static registration
is guarded and unregistering destroys the pending lists. Pinning the DLL
alone would leave the four built-ins without callbacks on the next load.

DotaSharp now pins its DLL for the process and explicitly registers the four
built-ins on every load. After managed shutdown it detaches remaining callbacks
using the latest registration refs. It keeps names, help and ownership records
for the same ICvar instance. This relies on stable access indices. An ABI
mismatch in the game can crash the process despite exception handling.

## Milestone 7 SDK review

The local sources matched the upstream branch heads at review time. In
s2sdk dota `8dcbf239`, `public/engine2/ivengineserver2.h` declares
`GetServerGlobals` after `IsClientFullyAuthenticated`. This does not verify
the retail vtable. In dota2-fix `3055ec5`, the Source 2 provider already
calls that method during initialization. `MetamodSource::GetCGlobals` in
`core/metamod.cpp` simply returns the cached pointer. DotaSharp never calls
the engine getter. It copies a bounded SDK snapshot via ReadProcessMemory
on the current process and checks tickcount, curtime and m_flIntervalPerTick
against each other. See `public/entity2/globalvars_base.h`. Invalid samples
suspend timers. No wall clock fallback is used.

The fork forwards game loop init/shutdown to IMetamodListener. The SDK's
`public/engine2/isource2server.h` declares GameFrame on Source2Server001.
A typed KHook post-hook observes engine calls without invoking the method
or hardcoding a slot. The live hook signature, level delivery and clock layout
still need in-game confirmation. A mismatch can prevent ticks or crash Dota.
Record clock diagnostics and whether the timer test completes after Meta reload.

## Open issues
- Dedicated mode now rejects slot 0 and accepts only slot -1 with target 0
  or CT_NO_TARGET. Local console checks passed.
  Remote forwarding without `FCVAR_CLIENT_CAN_EXECUTE` is unknown. Verify
  the first remote player cannot run server commands before multiplayer use.
- Dedicated startup logged `Could not PreloadLibrary ... Access violation`
  for DotaSharp and .NET assemblies. Cause and impact are unknown.
- The engine GetServerGlobals slot is unverified. Do not call it directly.
  Check for advancing validated samples on both local modes after game updates.
- The root cause of the empty GetGameDir result is not proven.
- A full game restart is required to replace framework DLLs.
- gameinfo.gi may be overwritten by game updates.
- Steam currently offers no Dota update. Testing stays on server build 7052.

## Verification
Codex codes, commits, pushes to main and waits for CI. Only when asked and
with Dota closed, Codex installs dotasharp-win64 and HelloPlugin from that
commit's successful CI run into game\dota. Codex never launches Dota.
The user tests locally with -insecure -console -dx11 (Vulkan crashes on this
machine) and sends the output to the planning assistant.
Never update Steam or Dota or edit gameinfo.gi.

Automation is unfinished. Executing the test CFG with exec showed no output
and console.log lacked DotaSharp responses. tests/ListenServer.ps1 is unused.

## Backup
D:\Projects\addons-backup holds the addons folder from before the second Metamod fix.

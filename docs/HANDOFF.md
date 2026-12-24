# DotaSharp handoff

## Working rules
- Language: this rule depends on who you are. The planning assistant (the Claude
  chat that leads the project) talks to the user in Persian. Codex and any other
  coding agent must always reply in English. All prompts, code, comments, logs,
  docs and commit messages are in English.
- Do not ask for approval between steps. Give one step, wait for the result, check it, then give the next one.
- Keep this file current after every step, including test results, so a new chat with another model or account can continue from it.
- Put every command I must enter separately in its own code block.
- Codex owns the verification loop below. Ask for user action only at a blocker.
- State exact paths and commands. Do not assume I know git.

## Goal
A CounterStrikeSharp-like C# framework for LAN listen servers and online
dedicated Dota 2 servers on Windows x64. Dedicated support is unverified.
Testing is only on a local server, launched with -insecure -console.

## Locations
- Repo: https://github.com/devxlight/DotaSharp (branch main)
  local: D:\Projects\DotaSharp\DotaSharp
- Metamod fork: https://github.com/devxlight/metamod-source (branch dota2-fix)
  local: D:\Projects\metamod-source
  (D:\Projects\DotaSharp\metamod-source is an old copy, do not use it)
- Game: C:\Program Files (x86)\Steam\steamapps\common\dota 2 beta\game\dota
- Builds: download artifacts from GitHub Actions and extract into game\dota
- Installed: .NET SDK and runtime 10

## Status
- Milestones 1-4 were verified on a running Dota 2 server at commit `fefaae1`.
- Milestone 5 partially verified at `6e92367` on a listen server with `map dota`.
  `ds_dotnet` reported active, ABI 3. Console edits to `ds_greeting` raised
  `ValueChanged`. Separate `ds_plugins unload HelloPlugin` and
  `ds_plugins load HelloPlugin` worked and the old load context was collected.
- Still untested in game for milestone 5 are the remote client check
  (no second client available), coverage of all four convar types
  and a throwing `Load`. See [the server checklist](PLUGINS.md#milestone-5-server-checks).
- At `6e92367`, `ds_hello "Dota server"` and `ds_hello Light` were silent with
  HelloPlugin loaded. At `6a38a3a`, the listen-server host console on `map dota`
  confirmed the cause with `Command ds_hello slot=0 target=0 argc=2: rejected: slot`.
- The native fix accepts only (-1, CT_NO_TARGET) and (0, 0) as (slot, target).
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
- The new end-to-end automation has no game result yet. GitHub CLI was
  missing at preflight. Install it and authenticate for Actions downloads.
  The build 7052 observations above are from the prior manual run.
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

## Open issues
- Treating slot 0 with target 0 as the server console assumes a listen server.
  On a dedicated server slot 0 may be a remote player. It is unverified whether
  the engine forwards client commands registered without `FCVAR_CLIENT_CAN_EXECUTE`.
  Resolve before any dedicated or multiplayer use.
- GetServerGlobals may have a vtable mismatch between the SDK (alliedmodders/s2sdk,
  dota) and the game. Verify before milestone 6.
- The root cause of the empty GetGameDir result is not proven.
- A full game restart is required to replace framework DLLs.
- gameinfo.gi may be overwritten by game updates.
- The game console reported a newer server version (7052 local, 7054 on GC), but
  Steam showed no update.

## Verification loop
1. Review and test changes, commit and push to main. Wait for the successful
   Windows workflow for that exact SHA. Never substitute the latest artifacts.
2. Check for an existing Dota process. If present, ask the user to close it.
   Run `tests/ListenServer.ps1 -RunId <id>` from the repo root. It checks
   the run against HEAD, stages both artifacts and installs only their files
   under the game directory above. Steam must already be running.
3. Use only a local listen server with `-insecure -console -condebug` and
   `map dota`. Once the map is ready, run the generated console batch once.
   If console input cannot be targeted reliably, stop and give the user the
   exact console command. Never send keystrokes to an unverified window.
4. Read the fresh console log. Check build, commit, ping, convar changes,
   greetings, plugin unload/collection/reload and Meta unload/load. Check
   for duplicate output and errors. Report each result with matching lines,
   missing evidence and any visual checks. Record results here. Close only
   the process started by this run.
5. Never update Steam or Dota or edit gameinfo.gi. Stop if any is required,
   a tool or login is missing, or automation is unreliable. Report the
   specific user action needed to resume.

## Backup
D:\Projects\addons-backup holds the addons folder from before the second Metamod fix.

# DotaSharp handoff

## Working rules
- Talk to me in Persian. Everything else (Codex prompts, code, docs, commits) must be
  in English. Never use Persian in the project or in Codex.
- Go step by step: give me one step, wait for my result, then give the next one.
- Put every command I must enter separately in its own code block.
- You decide when to use Codex and write the prompt. I use the Codex CLI.
- Before asking me to install a build, clone the repo and review the new commits.
- State exact paths and commands. Do not assume I know git.

## Goal
A CounterStrikeSharp-like C# server plugin framework for Dota 2 (Windows x64).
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
- Next, plan and implement milestone 5 (commands and convars).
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

## Open issues
- GetServerGlobals may have a vtable mismatch between the SDK (alliedmodders/s2sdk,
  dota) and the game. Verify before milestone 6.
- The root cause of the empty GetGameDir result is not proven.
- A full game restart is required to replace framework DLLs.
- gameinfo.gi may be overwritten by game updates.
- The game console reported a newer server version (7052 local, 7054 on GC), but
  Steam showed no update.

## In-game smoke test
map dota, ds_dotnet, ds_version, ds_ping hello, meta unload dotasharp,
meta load addons/dotasharp/bin/win64/dotasharp, ds_ping hello

## Backup
D:\Projects\addons-backup holds the addons folder from before the second Metamod fix.

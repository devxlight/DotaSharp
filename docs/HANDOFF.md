# DotaSharp handoff

## Working rules
- Language: this rule depends on who you are. The planning assistant (the Claude
  chat that leads the project) talks to the user in Persian. Codex and any other
  coding agent must always reply in English. All prompts, code, comments, logs,
  docs and commit messages are in English.
- Every prompt the planning assistant gives the user for Codex must state the exact model and reasoning effort to use, chosen from the models the user's Codex currently offers. Ask the user for the current list if it is unknown or may have changed.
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
- Installed `28d3b9c` (ABI 9) from [successful Windows CI run 51905509987](https://github.com/devxlight/DotaSharp/actions/runs/51905509987).
  Dota was closed and steam.inf reported client and server 7052.
  All 14 installed files matched the SHA-256 values from dotasharp-win64,
  HelloPlugin and only TestPlugin from TestPlugins. ThrowingPlugin was
  absent and gameinfo.gi was unchanged. Installed dota.gamedata SHA-256
  `CC6E9EAC08EA6C4E7000EA33B5E42C8DBF19F0DBBE8F08DC9FD3E15052A85D00`.
  The verified 14-file backup of the preceding ABI 8 installation is in
  `D:\Projects\dotasharp-backups\197250c-before-28d3b9c`.
- ABI 9 adds a read-only 7052 wearable probe for one hero. TestPlugin's
  `ds_wearables N` calls `IEntities.TryGetWearables`. Every copied owner
  must match the hero's full handle. Style is the raw override byte.
  See the [Axe check](PLUGINS.md#hero-wearables) and
  [binary evidence](COSMETICS.md#wearable-reader-on-7052).
  Local managed and plugin tests passed. Windows CI passed native
  fake-memory, isolation and hosting tests. Live results in both modes,
  server vector coverage and comparison with EconItems remain pending.
- Milestone 11a now covers all cosmetic slots. [COSMETICS.md](COSMETICS.md)
  records the offline Windows 7052 research, checklist and proposed live
  probes for both local modes. Server, engine2 and schemasystem PE pairs
  match gamedata. Client has no profile. The installed archive yielded
  26,809 item definitions, 32 player slots and 1,553 slot rows across
  128 heroes. Definition counts include defaults and expired entries.
  Mode HUD, music, announcer, weather and team versus fields offer other
  leads. No cosmetic change, rendering, audience scope or entitlement
  behavior was tested. Server control of every category remains unproven.
  See the [implementation order](COSMETICS.md#recommended-sequence)
  and [Valve rules](COSMETICS.md#valve-rules-and-release-boundary).
- With Dota closed, installed `dotasharp-win64`, HelloPlugin and only
  TestPlugin from TestPlugins for `197250c` (ABI 8).
  All 14 installed files matched their artifact SHA-256 hashes.
  The replacement `dota.gamedata` SHA-256 is
  `57CB3166692206E544BF7D9B680354E8E58439BBCA369A80AB77B91948630957`.
  ThrowingPlugin was absent. [Windows CI run 51875871691](https://github.com/devxlight/DotaSharp/actions/runs/51875871691)
- Milestone 10 slice 3 is implemented on ABI 8 for build 7052 only.
  The user reported these local results for `197250c`.
  - Listen resolved `m_iHealth` at 0x2D0 as int32 declared by CBaseEntity
    for CBaseEntity, lane creep and Axe, and `CDOTA_BaseNPC.m_flMana`
    at 0xA88. A missing class and field each reported unavailable.
    Axe health matched the on-screen value and changed over time.
    A hold became unavailable after map change. TestPlugin reload left
    no hold. Schema, health and timers passed after Meta reload.
  - Dedicated resolved health at 0x2D0. Pudge read 692, then 882 and
    835 after Meta reload. A held lane creep read 300 and became
    unavailable about two minutes later. TestPlugin reload left no
    hold, and timers passed.
  - The user reported that listen schema failure isolation passed on
    build 7052, `197250c` (ABI 8, `ds_version` showed `197250c1fce0`).
    With `no-schema.gamedata` (only `schema_module` removed), all 12
    `ds_gamedata` entries resolved. `ds_schema` reported
    `schema unavailable: missing or invalid schema records`.
    `ds_entity` and `ds_entity_hold` worked for Juggernaut at index 1251.
    `ds_entity_health` printed `health unavailable`, and `ds_entity_check`
    stayed valid. `ds_entity_list 0` listed two entries (`worldent` and
    `dota_player_controller`) with `next=64`. A kill log included both
    participant names. `ds_clock` showed the hook installed,
    `unreadable=0` and `invalid=0`. `ds_test_timers` passed. `ds_events`
    showed three registrations and native/managed counts of 8/8 state
    changes, 54/54 kills and 0/0 ability casts.
  - After the instructions to quit Dota, restore `original.gamedata`
    and restart, the user reported both listen negative probes passed.
    `ds_schema` resolved `CBaseEntity.m_iHealth` at 0x2D0 as int32,
    size 4, alignment 4, declared by CBaseEntity, before and after the
    probes. `ds_schema CTakeDamageInfo m_iHealth` returned unavailable
    with `wrong class scope`. `ds_schema CBaseEntity m_CBodyComponent`
    returned unavailable with `unsupported field type`. Lina at index
    1260 was held and returned `health=620`. The user did not report
    the installed hash after restoration or compare 620 with the
    on-screen value.
  - The user reported dedicated isolation and both negative probes passed
    on 7052, `197250c`. With original gamedata, CBaseEntity.m_iHealth
    resolved at 0x2D0 before and after the probes. CTakeDamageInfo
    returned `wrong class scope` and m_CBodyComponent returned
    `unsupported field type`. With `no-schema.gamedata` all 12
    `ds_gamedata` entries resolved, `ds_schema` reported
    `missing or invalid schema records`, `ds_entity_list 0` showed only
    worldent, timers passed and state events were 6/6. Kill and ability
    events were both 0/0 and unexercised. The user restored the original
    and reported installed SHA-256
    `57CB3166692206E544BF7D9B680354E8E58439BBCA369A80AB77B91948630957`.
    Independent dedicated health comparison remains pending. The
    dedicated console reports `script` as unknown.
  `ds_schema` probes the server scope and resolves a builtin field.
  `ds_entity_health` uses TestPlugin's held reference. The reader requires
  matching RTTI, a recognized slot 48 binding and a runtime signed int32
  field declared on CBaseEntity. See [the 7052 evidence](ENTITIES.md#instance-binding-on-7052).
  Local managed and plugin tests passed. Windows CI covers fake memory
  and native hosting. No entity writes.
- Prepared `D:\Projects\gamedata-tests\197250c\original.gamedata` as
  an exact copy of the ABI 8 gamedata with the artifact hash above.
  `no-schema.gamedata` in the same folder removes only the
  `schema_module` record. Its SHA-256 is
  `2E294BD92CCF67B1E7824A925F9F5E0D3FCDDFD4C34ED46924A91FA1D8423701`.
  The listen isolation run used this variant after its installed
  SHA-256 was verified. The follow-up listen run resolved schema again
  after the restore instructions, with the installed hash unreported.
- With Dota closed, installed `dotasharp-win64`, HelloPlugin and only
  TestPlugin from TestPlugins for `25b8926` (ABI 7) from
  [Windows CI run 51867764129](https://github.com/devxlight/DotaSharp/actions/runs/51867764129).
  All 14 installed files matched their artifact SHA-256 hashes.
  The installed `dota.gamedata` SHA-256 is
  `BC4E1B2885523C2E7B86E18844F2212FDB865AA3658282A40AE743E52801C34F`.
  ThrowingPlugin was absent. Dota was not launched.
- The user reports that the milestone 10 slice 2 checks passed on build
  7052, `25b8926` (ABI 7), on local listen and dedicated servers. Both
  verified listing and pagination, exact name filtering and zero results
  for a nonexistent name. Dedicated also verified `next=end` and usage
  help for `-1`. Held hero references stayed valid. A held creep reference
  became invalid after death. Map change invalidated references, and
  TestPlugin reload and Meta unload/load left no held reference.
  Five-minute expiry passed. Dedicated index 1313 retained handle
  `0x93100521` while the reference became invalid. Listen index 1347
  showed the same class and the earlier handle was not captured.
  After Meta reload, listen reported `entity_killed` 18/18 and timers PASS.
  Dedicated showed three registrations and timers PASS. Its `ds_events`
  sample was 0/0 before any kill, and kill logs appeared later.
  Live reuse of the same index by a new occupant remains pending and
  has offline test coverage. Use a matching framework and TestPlugin for
  `ds_entity_list`, `ds_entity_hold` and `ds_entity_check` commands.
  The managed API, ABI and plugin tests passed locally. The native
  fake-memory and hosting tests run on Windows CI.
  References expire after five minutes, on observed identity loss or
  replacement, and across map, plugin and Meta lifetimes. An entire
  unobserved serial wrap within that window can still alias. Each page
  examines at most 64 indices using the existing gamedata. No schema
  or write support. See [the design](ENTITIES.md).
- With Dota closed, installed `dotasharp-win64`, HelloPlugin and only
  TestPlugin from TestPlugins into the game path above from
  [run 51846782742](https://github.com/devxlight/DotaSharp/actions/runs/51846782742)
  for `e343a27`. All 14 installed files matched artifact SHA-256 hashes,
  including `dota.gamedata` (`BC4E1B2885523C2E7B86E18844F2212FDB865AA3658282A40AE743E52801C34F`).
  ThrowingPlugin was absent. Dota was not launched.
- Milestone 10 slice 1 is fully verified locally on ABI 6.
  `EntityKilled` keeps both raw indices and adds optional copied designer
  names. Use `ds_entities` and `ds_entity <index>` for the
  [listen and dedicated checks](PLUGINS.md#milestone-10-slice-1-checks).
  No schema access, persistent references, enumeration or writes.
  The local managed ABI and plugin tests passed. Windows CI runs the
  synthetic native tests.
- The user reports slice 1 verified in both local modes on `e343a27`.
  Listen server hero kills showed `npc_dota_hero_windrunner` as attacker
  and `npc_dota_creep_lane` as victim. `ds_entity 1262` returned handle
  `0x89E984EE` before and after mid-match Meta unload/load.
  `ds_entity -1` returned `reason=range`. All participant lookups were
  `ok`, with every failure counter zero.
  On dedicated, bot attackers resolved as `npc_dota_hero_razor`,
  `npc_dota_hero_viper` and `npc_dota_hero_bloodseeker`.
  `ds_entity 1307` returned `npc_dota_hero_razor`. After `map dota`,
  the `ok` count rose from 156 to 170 and every failure counter remained
  zero. Milestone 10 slice 1 is verified in both local modes.
  The local listen server also passed the entity gamedata failure
  isolation check below.
- Prepared `D:\Projects\gamedata-tests\e343a27\original.gamedata` as
  an exact copy of the installed file. Its SHA-256 is
  `BC4E1B2885523C2E7B86E18844F2212FDB865AA3658282A40AE743E52801C34F`.
  `no-entity.gamedata` removes only the `entity_root` line and has SHA-256
  `943DE73B1ACD9BC28D29EF3C9B4B61314CF0360C9159CFB00AE28B3EE04ED0B6`.
  With `no-entity.gamedata` on the listen server, the user reported
  `missing or invalid entity_root`, `disabled=16` for both victim and
  attacker, and zero for every other outcome. `ds_entity 0` returned
  `reason=disabled`. All three events stayed registered, `entity_killed`
  native and managed counts were 26/26, and `ds_test_timers` passed.
  Each kill with participant indices records a disabled outcome for both
  lookups, so the earlier all-zero prediction was wrong. The 16 and 26
  counts differ. The commands may have been run at different moments,
  but their timing is unconfirmed. Kill log lines were not reported.
  The installed gamedata SHA-256 matched the original above after testing.
- All six entity signatures matched once on 7052. The two event sites
  resolve to server.dll+0x60B5788 and helper +0x228E6B0. The initialization
  and list publication operands corroborate the other cells. See
  [flag evidence](ENTITIES.md#lifecycle-flags-on-7052). Reject mask
  0x611 includes bit 0 as a precaution. Its SDK serial correction is
  unverified.
- The user reports that the Game Coordinator now requests build 7057 while
  the local game runs 7052. The offline evidence applies only to 7052.
  The [earlier port estimate](ENTITIES.md#porting-to-7056) concerned 7056.
- With Dota closed, installed `dotasharp-win64`, HelloPlugin and only
  TestPlugin from TestPlugins into the game path above from
  [run 51842557560](https://github.com/devxlight/DotaSharp/actions/runs/51842557560)
  for `673bf96`. All 14 installed files matched the artifact SHA-256
  hashes. ThrowingPlugin was absent. The installed `dota.gamedata` SHA-256
  is `D1E91443F8B49A85EB9D26475E9799C9D789149336540DF943BD642E70B4E90B`.
  Dota was not launched.
- **Empty map name after late Meta load closed on `673bf96` in both
  local modes.** The user reported that
  the listen server showed `map="dota" source=OnLevelInit` before reload.
  After Meta unload/load it showed `map="dota" source=CGlobalVars.mapname`
  and `TestPlugin map start: dota`. Running `map dota` then produced
  `map end: dota` followed by `map start: dota`. The dedicated server
  showed the same late-load name, source and start message after Meta
  unload/load. See [the binary evidence](#late-load-map-name).
- Milestone 8 is verified on local listen and dedicated servers on
  `9c64b0a`. The user also verified event and timer gamedata failure
  isolation in both directions on the listen server.
- Open issues include timer behavior during hibernation, remote callers,
  deferred Meta unload from a handler
  (offline coverage only) and startup PreloadLibrary access violations.
- The user reported these local dedicated server results for `9c64b0a`.
  - All three listeners registered and native and managed counts matched
    for each event, including bot ability casts. The intentional handler
    exception was isolated. TestPlugin reload passed.
  - Mid-match Meta unload/load passed. `slot_20_target` remained
    `0x2D4BDEF0800`, the clock had no invalid or unreadable samples and
    `ds_test_timers` passed. This closes the dedicated Meta reload gap
    for milestone 9's first slice.
  - After `map dota`, listeners remained registered, counts continued
    and timers passed. The empty map name after late load recurred.
  - The SHA-256-checked backup is
    `D:\Projects\dotasharp-logs\dedicated-9c64b0a-20261225-231700184.log`.
    `console.log` does not capture DotaSharp output here. The absence of
    DotaSharp errors or TestPlugin lines in the dedicated log proves
    nothing about errors or callback delivery.
    Lines 72 through 79 logged eight PreloadLibrary access
    violations at 23:01:07. Logging continued through Source2Shutdown
    and ShutdownSource2Logging at 23:16:22.
- The user reported these local listen server results for `9c64b0a`.
  - ABI 5 was active. Every `ds_gamedata` entry and the event resolver
    resolved. All three listeners registered.
  - Native and managed counts matched for `dota_game_state_change`,
    `entity_killed` and `dota_player_used_ability`. Victim and attacker
    indices were non-null. Their mapping to actual units remains unverified.
    Ability names included `abaddon_aphotic_shield` and `invoker_sun_strike`.
  - The framework caught the intentional handler exception. The later
    handler logged `Event isolation PASS` and delivery continued.
  - Across two TestPlugin reloads, the old context was collected and plugin
    totals reset each time. Framework totals continued. Matching count
    deltas showed no duplicate delivery.
  - After `map dota`, all listeners remained registered. Framework and plugin
    deltas matched for all three events. `ds_test_timers` passed.
  - Mid-match `meta unload` and `meta load` collected the contexts and reset
    counters. Native/managed/plugin counts were 12/12/12 kills and 1/1/1
    casts. `ds_test_timers` passed once.
  - TestPlugin logged `map start:` with an empty name after late load
    on this older build. Fixed and verified on `673bf96`.
  - Deferred Meta unload from inside an event handler has offline coverage
    only because no plugin API can trigger it.
- Milestone 8 installation and offline checks for `9c64b0a`.
  [EVENTS.md](EVENTS.md) records the offline build 7052 checks. The local
  managed API, ABI and plugin tests passed. Windows CI passed.
  With Dota closed, installed `dotasharp-win64`, HelloPlugin and only
  TestPlugin from TestPlugins into the game path above from
  [run 51832212337](https://github.com/devxlight/DotaSharp/actions/runs/51832212337)
  for `9c64b0a`. All 14 installed SHA-256 hashes matched the artifacts,
  including `dota.gamedata`. ThrowingPlugin was absent. Dota was not launched.
- Milestone 9's first slice is verified locally. The user reported the
  following results for `a6348c5`, build 7052.
  - On the local listen server, every `ds_gamedata` entry resolved and
    `ds_test_timers` passed. One Meta unload/load cycle with an armed probe
    retained the same `slot_20_target`. No probe output appeared and timers
    passed again after reload.
  - On the local dedicated server, every `ds_gamedata` entry resolved and
    `ds_test_timers` passed. The hook was installed and the clock advanced
    with zero invalid or unreadable samples.
  - Dedicated Meta reload was subsequently verified on `9c64b0a`.
    The listen-server [gamedata isolation checks](#gamedata-isolation-checks)
    on `9c64b0a` supplement native CI coverage.
- Removed only ThrowingPlugin from the local installation after testing.
  HelloPlugin and TestPlugin remain installed.
- Milestone 9's first slice moved ahead of milestone 8 because events and
  later milestones depend on build-specific address resolution. See the
  [format and update procedure](GAMEDATA.md). The package ships
  `addons/dotasharp/bin/win64/dota.gamedata` beside the native DLL.
  The file supplies both PE identities, the vtable index, RVAs, field
  offsets and instruction signatures. The loader selects one exact win64
  profile on each load. No address defaults are compiled into the plugin.
- Offline checks on the installed build found exactly one match in the
  server code section for each pattern. GameFrame was at RVA 0x23D0330,
  GlobalsAccess at 0x23D05A7 and SetGlobals at 0x23CFE60. Their operands
  and the on-disk vtable agree with the recorded values below.
- `ds_gamedata` uses the built-in caller check. Review the addresses and
  status alongside `ds_clock`. An invalid required record suspends timers
  with one reason. Independent signatures can fail separately. The hook
  still checks the exact original, including during trampoline reuse.
- Milestone 7 (ABI 4) is verified locally on listen and dedicated servers
  except for timer behavior during hibernation, still unverified in both
  modes. Remote checks remain open and multiplayer stays blocked.
- The user tested a local dedicated server at `134bdd1ddfe3`, build 7052,
  with HelloPlugin and TestPlugin. GameFrame installed, the simulation
  clock advanced with zero invalid or unreadable samples and `ds_test_timers`
  passed. The armed unload probe did not fire after
  `ds_plugins reload TestPlugin`. With a probe armed, `map dota` produced
  one map end and one map start (`OnLevelInit=2`, `OnLevelShutdown=1`).
  Timers passed afterwards. Three armed Meta unload/load cycles passed
  with the same `slot_20_target`. The user noticed no crash or hang on `quit`.
- In a separate dedicated `-condebug` run without `+sv_hibernate_when_empty 0`,
  the user saw the window close after about 11–12 seconds. The Dec 25
  `game\dota\console.log` shows "Server is hibernating" at 06:33:13.
  At 06:33:15 the GC requested build 7055 while the server ran 7052.
  QuitServer reported "Terminating immediately since server is hibernating"
  and executed `quit`. NETWORK_DISCONNECT_EXITING, MainLoop returning,
  Source2Shutdown and ShutdownSource2Logging show an orderly exit with no
  crash marker. Missing USRLOCAL caused config write errors for
  `user_keys_0_slot0.vcfg` and `user_convars_0_slot0.vcfg` during shutdown.
  The short run did not verify hibernation timer behavior.
- The user tested `134bdd1ddfe3` on a local listen server with `map dota`,
  TestPlugin and HelloPlugin. `ds_test_timers` passed before the first reload.
  All six Meta unload/load cycles passed, three without an armed probe and
  three with `ds_test_timers unload` armed. After every load, `ds_clock`
  showed the same `slot_20_target`, `installed=yes`, `registered=1`,
  `unreadable=0` and `invalid=0`. The timer test printed exactly one PASS
  after each load. No old probe output appeared. The user noticed no crash,
  hang or error when `quit` closed the game.
- Listen server at `44260f2` passed `ds_test_timers`, TestPlugin reload with
  an armed unload probe and a map change with an armed probe. Map change
  delivered one map end and one map start, reset game time and left
  `OnLevelInit=3`, `OnLevelShutdown=2`.
- Dota pause left tickcount and curtime advancing and timers running.
  Framework timers will continue to follow server simulation time, including
  during pause. A separate pause-aware game-time timer is future work.
- At `44260f2` with the probe armed, `meta unload dotasharp` followed by `meta load`
  reloaded the plugins without a crash or probe failure. Timers failed
  with `Timers suspended. server.dll GameFrame slot 20 target mismatch.`
  and `ds_clock` reported `installed=no registered=0`.
- Local f4525c5 after `ds_test_timers` confirmed GameFrame delivery.
  `ds_clock` calls went from 2513 to 3122, simulating_true from 2185
  to 2794 and unreadable from 2185 to 2794. Both snapshots showed
  readable=0, OnLevelInit=2, OnLevelShutdown=1, inMap=1 and ended=0.
  All 609 additional simulating calls failed before clock validation.
- DotaSharp samples the server's live globals pointer on the verified
  engine/server pair. See [static evidence](#server-globals-evidence).
- Listen server at a3a2af5 started without a crash. After `map dota` reached
  `DOTA_GAMERULES_STATE_GAME_IN_PROGRESS`, `ds_test_timers` printed
  "started at 0.000" twice and never printed PASS.
- Local recovery confirmed with the hook disabled at a809f54. Dota started
  normally, ds_version showed a809f54858ca, ds_dotnet reported active ABI 4,
  ds_plugins list showed HelloPlugin and TestPlugin, and ds_hello Light worked.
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

## Gamedata isolation checks

The user reported these local listen server results on `9c64b0a`.

- With `no-event.gamedata`, the event resolver was disabled with
  `missing or invalid event layout, methods or site`. All three events
  showed `registered=0`. All 12 `ds_gamedata` entries resolved and
  `ds_test_timers` passed.
- With `no-timer.gamedata`, the event resolver resolved and all three
  events showed `registered=1`. Native/managed counts were 8/8 for state
  changes, 13/13 for kills and 5/5 for casts. Timers were disabled with
  `GameFrame missing entry`. `ds_test_timers` printed only the start line.

After testing, the installed `dota.gamedata`, the packaged file from
[run 51832212337](https://github.com/devxlight/DotaSharp/actions/runs/51832212337)
and `D:\Projects\gamedata-tests\original.gamedata` matched (SHA-256
`0F9D889A6AA944181AEF5021605B2D46002348A9A4ABE4C777C71E2465B2C023`).
No restore was needed. Reinserting each removed line, including its
original newline, recovered the original bytes.

The output templates below are derived from the code for `9c64b0a`.
Assume a fresh Meta load, the same supported build, TestPlugin loaded,
an advancing match and no other errors. Replace angle brackets with
runtime values. Each address varies independently. Times use three decimals.

### no-event.gamedata

Only `event_layout` is missing. In `src/native/gamedata.cpp`, ResolveEvents
returns an error before publishing the manager. Resolve still validates
the timer records. The event group is reported separately from the entries
listed by `ds_gamedata`.

Expected `ds_events` output

```text
[DotaSharp] event resolver disabled: missing or invalid event layout, methods or site
[DotaSharp] dota_game_state_change registered=0 native=0 managed=0 last_error=none
[DotaSharp] entity_killed registered=0 native=0 managed=0 last_error=none
[DotaSharp] dota_player_used_ability registered=0 native=0 managed=0 last_error=none
```

Expected `ds_gamedata` output with live globals

```text
[DotaSharp] GameFrame address=0x<HEX> status=resolved
[DotaSharp] GlobalsAccess address=0x<HEX> status=resolved
[DotaSharp] SetGlobals address=0x<HEX> status=resolved
[DotaSharp] curtime address=0x<HEX> status=resolved
[DotaSharp] default_rva address=0x<HEX> status=resolved
[DotaSharp] engine2.dll address=0x<HEX> status=resolved
[DotaSharp] frame_rva address=0x<HEX> status=resolved
[DotaSharp] frame_slot address=0x<HEX> status=resolved
[DotaSharp] globals_rva address=0x<HEX> status=resolved
[DotaSharp] interval address=0x<HEX> status=resolved
[DotaSharp] server.dll address=0x<HEX> status=resolved
[DotaSharp] tickcount address=0x<HEX> status=resolved
```

Expected `ds_test_timers` output after about 1.5 simulation seconds

```text
[DotaSharp] [Info] Timer test started at <start>
[DotaSharp] [Info] Timers PASS next=1 once=1 repeat=3 elapsed=<elapsed>
```

### no-timer.gamedata

Only the `signature GameFrame` line is missing. Resolve retains the
validated event layout. In `src/native/plugin.cpp`, InstallFrame returns
before attaching the hook, while Load still activates the event listener.

Expected `ds_events` output with matching counts per name

```text
[DotaSharp] event resolver: resolved
[DotaSharp] dota_game_state_change registered=1 native=<states> managed=<states> last_error=none
[DotaSharp] entity_killed registered=1 native=<kills> managed=<kills> last_error=none
[DotaSharp] dota_player_used_ability registered=1 native=<casts> managed=<casts> last_error=none
```

Expected `ds_gamedata` output

```text
[DotaSharp] timers disabled: GameFrame missing entry
[DotaSharp] GameFrame address=n/a status=missing entry
[DotaSharp] GlobalsAccess address=0x<HEX> status=resolved
[DotaSharp] SetGlobals address=0x<HEX> status=resolved
[DotaSharp] curtime address=n/a status=no live sample
[DotaSharp] default_rva address=0x<HEX> status=resolved
[DotaSharp] engine2.dll address=0x<HEX> status=resolved
[DotaSharp] frame_rva address=n/a status=GameFrame signature mismatch
[DotaSharp] frame_slot address=0x<HEX> status=resolved
[DotaSharp] globals_rva address=0x<HEX> status=resolved
[DotaSharp] interval address=n/a status=no live sample
[DotaSharp] server.dll address=0x<HEX> status=resolved
[DotaSharp] tickcount address=n/a status=no live sample
```

Expected `ds_test_timers` output

```text
[DotaSharp] [Info] Timer test started at 0.000
```

The managed clock never advances. TestPlugin schedules its result in a
timer callback, so neither PASS nor FAIL should follow.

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

DotaSharp now pins its DLL for the process and explicitly registers the six
built-ins on every load. After managed shutdown it detaches remaining callbacks
using the latest registration refs. It keeps names, help and ownership records
for the same ICvar instance. This relies on stable access indices. An ABI
mismatch in the game can crash the process despite exception handling.

## Milestone 7 SDK review

The local sources matched the upstream branch heads at review time. In
s2sdk dota `8dcbf239`, `public/engine2/ivengineserver2.h` declares
`GetServerGlobals` after `IsClientFullyAuthenticated`. The fork calls
through this declaration during initialization. The slot mismatch below
explains why DotaSharp no longer consumes the cached result.

## Startup crash investigation (2026-12-25)

The user reported three pre-menu crashes on e00619e at tier0.dll+0xAEB20
and successful startup with dotasharp.vdf disabled. Offline inspection of
C:\Users\Lenovo\Desktop\dota-dumps\dota2.exe.6256.dmp confirms a
0xC0000005 read at 0xB8 there. The file has minidump flags 0x121 and
no full-memory stream. The game server module matches the installed
game\dota\bin\win64\server.dll by timestamp 0x6B2C2738 and image size
0x6CFC000. Installed SHA-256
A56F3756D6D40DF8D4A46B805EFE6180D3C718FB3B794022E709EEAE6A55339C.

- SDK 8dcbf239 has 11 IAppSystem virtuals and eight ISource2Server
  methods before GameFrame (appframework/IAppSystem.h and
  engine2/isource2server.h under public). That gives zero-based slot 19,
  byte offset 0x98 on x64.
- Installed CSource2Server RTTI precedes the vtable at RVA 0x49BE910.
  Entry 19 at 0x49BE9A8 points to 0x23D0240. It passes RDX to tier0
  KeyValues::GetName at 0x23D0254, compares against ::ExecGameTypeCfg
  and looks up map/mapname and launchoptions. This strongly identifies
  ApplyGameSettings(KeyValues*) by behavior. No private symbol required.
- The exception stack has server+0x23D025A at RSP and dotasharp+0x11A15
  at RSP+0x30. The installed wrapper saves DL in ESI, zero-extends SIL
  into EDX at +0x11A0C and calls RAX at +0x11A13. At the fault RAX is
  server+0x23D0240 and RCX, RDX and RBX are 0xB0. This supports pointer
  truncation by the bool wrapper as the cause. The original pointer value
  is unknown.
- Entry 20 (offset 0xA0) points to 0x23D0330. It consumes DL, R8B and
  R9B and references GameFrame (0x49CB800) with gameinterface.cpp
  (0x49CB810) and line 950. Strong static identification for this binary
  only. The hook stayed disabled at a809f54.

## Guarded GameFrame restoration

Rechecked the server hash above and inspected both sides of the x64 call.
Installed game/bin/win64/engine2.dll loads the same interface pointer
(RVA 0x695B00) for the slot 19 call at 0xB12E9 and slot 20 calls at
0xB425F and 0xB4335. The latter two zero-extend three bytes into EDX,
R8D and R9D with this in RCX. The second uses consecutive offsets 8, 9,
10. Both call another function without consuming a result. The server
saves DL at 0x23D0335, reads R8B and R9B at 0x23D0373 and 0x23D0393,
tests R12B (saved R9B), and ends with call RBX at 0x23D0939 then register
restores and ret without setting a result. Together with the GameFrame
label and SDK semantics this supports void(bool, bool, bool). Stripped
machine code alone cannot prove C++ source types or parameter names.

Use KHook's numeric index overload only. Resolve the module from the vtable
because the dump contains two server.dll modules. Require server.dll x64,
TimeDateStamp 0x6B2C2738, SizeOfImage 0x6CFC000 and slot 20 initially at
module base + 0x23D0330. See the reload case below. A failed check logs
one suspension reason and leaves the managed host loaded. Never fall back to slot 19.
Reinspect after updates.
Native tests cover profile selection, resolution and callback registration.

Audit of DotaSharp and dota2-fix 3055ec5 found no other calls or hooks via
the SDK ISource2Server declaration. loader/gamedll.cpp patches Init (slot 3)
using its own four-method declaration. ISource2ServerConfig hooks use a
separate interface. The fork was unchanged.

## GameFrame reload

Source review of dota2-fix `3055ec5` and its KHook submodule `f5ce34b5`
confirmed that detour lifetime extends beyond callback removal.

- `third_party/khook/src/detour.hpp` SetupVirtual saves the original and
  writes the JIT entry into the vtable. In `src/detour.cpp`, __Setup__Hook
  keys the capsule by the slot address and reuses it on later registrations.
  The slot write is synchronous. Callback insertion can queue on contention.
- `include/khook.hpp` Virtual's destructor calls RemoveHook(id, false).
  In `src/detour.cpp`, __RemoveHook_Sync and DetourCapsule::RemoveHook
  remove the callback and its ID association. The capsule remains in
  hooks_detour. With no callbacks its JIT entry forwards to the original.
  The capsule destructor restores the slot when KHook shutdown clears the
  registry. The fork calls shutdown in mm_UnloadMetamod. Waiting after
  plugin unload does not restore the slot.
- FindOriginalVirtual looks up the saved original by slot address, falling
  back to the live slot if there is no capsule. It cannot alone identify
  the current target. The old mismatch is consistent with the retained JIT
  entry. The old diagnostic did not record that address.

DotaSharp's pinned DLL remembers the table, original and trampoline after
a verified first install. Each reload checks both builds again. A patched
slot must match the recorded table, index and trampoline exactly and KHook must
report the inspected original. The plugin checks the hook ID registration,
live target and original again after Add, dropping the callback on failure.
Unload disables dispatch and destroys the callback through the current
plugin's hook service. The next load obtains a fresh service and registers
one callback. No manual slot writes or fork changes. Native tests simulate
retained slots, repeated loads, duplicate rejection and failed verification.

## Late-load map name

Offline evidence for build 7052. All addresses below are engine2.dll
RVAs unless stated otherwise. The SDK declares `CGlobalVars::mapname`
as `string_t` in `engine2/gameshareddefs.h`. The pointer representation
and offset come from the installed binary.

- The Source2EngineToServer001 table at 0x5522D0 has entry 0x552698
  (zero-based slot 121) pointing to 0xA0CE0. Its behavior matches
  `IVEngineServer2::GetMapName()` returning `const char *`. No explicit
  arguments are consumed. It loads the server from 0x91A9A0, returns
  a static string if absent, otherwise calls [vtable+0x38] with the
  server in RCX and returns the 64-bit value at [RAX+0x60] in RAX.
  The new profile pattern matched once in engine2 .text at 0xA0CE0.
- MSVC RTTI identifies the primary CNetworkGameServer table at 0x551D50.
  Slot 7 at 0xB22B0 is `lea rax,[rcx+58h]`, then `ret`, matching
  `CGlobalVars *GetGlobals()`. This is the same embedded object passed
  to the server DLL below. Slot 26 at 0xB2600 returns the string pointer
  at server+0x170 or an empty string, matching the SDK's
  `const char *GetMapName() const`. Slot 25 at 0xB25E0 forwards the
  setter to that string. Init at 0x9ABB0 passes the third argument
  (map name in R8) to 0xAC380, which assigns the string at +0x170.
- At 0x9D310 the engine loads that same string, substitutes an empty
  string for null and stores the pointer at server+0xB8 at 0x9D349.
  That is globals+0x60. The same pointer feeds the `Loading map "%s"`
  message at 0x9D3EB. A second load at 0x9D9FD writes the same field
  at 0x9DA0E. This corroborates an eight-byte pointer to NUL-terminated
  characters rather than an inline buffer or a numeric symbol.
- In dota2-fix, `Source2Provider::Hook_LoopInitPost` passes the
  `levelname` KeyValues string to OnLevelInit. Engine code at 0x13DFDB
  reads that key into the loop object's string at +0x28. The load at
  0x13E359 uses it for the server level-loading message. The archived
  dedicated log above shows both messages using `dota` at 23:01:11
  and 23:11:08. This supports preserving the string as supplied. Exact
  callback equivalence on other maps remains a live check.

No new virtual call is made. Read the field once from the same globals
sample used by Tick, copy the name and discard the engine pointer. A
missing optional record, a mismatch or a bad read leaves the name empty.
The older `9c64b0a` data and its saved test variants predate this
record. The installed `673bf96` profile passed the local checks above.

## Server globals evidence

Offline inspection of the installed x64 binaries on 2026-12-25. Addresses
below are module-relative. The server SHA-256 still matches the crash review.
Engine2 SHA-256 is
`8F000C815A5A1E2BC36BFDC23DD3A86B32DF616C79524FB68F7364D23D0F5A78`.

### Metamod call

- In dota2-fix 3055ec5, `provider_source2.cpp` assigns the result of
  `engine->GetServerGlobals()` to gpGlobals. Installed metamod.2.dota.dll
  requests Source2EngineToServer001 at 0x13326 and calls [vtable+0x260]
  at 0x13356 (slot 76). It stores RAX at 0x23C910, returned by GetCGlobals
  at 0x9110.
- In engine2.dll the registration at 0x66C0 names that interface and its
  factory at 0xA0D60 returns the object at 0x625A18. Its CEngineServer
  vtable at 0x5522D0 maps slot 76 to 0x9FD40. This checks the server,
  bounds-checks EDX as a player slot, then reads a client byte at +0x9FA.
  The Steam authentication success path sets that byte at 0xF7FF7.
  This strongly identifies IsClientFullyAuthenticated. Adjacent slot 77
  at 0xA00A0 returns null or [engine2+0x91A9A0] + 0x58, consistent with
  GetServerGlobals. DotaSharp calls neither slot.
- The fork supplies no player argument and treats a boolean as a pointer.
  The success path zero-extends the byte into EAX. Failure clears AL only,
  so RAX can retain unrelated upper bits. This is an ABI error. The
  inspected callee checks bounds and has no writes. No crash from this
  call has been demonstrated, but dereferencing the cached value is unsafe.
  The exact cached value during the failed test is unknown. The fork is
  unchanged and still makes that call.

### Live pointer and fields

- Engine2+0xAC694 passes the server object +0x58 to Source2Server001
  slot 12 at 0xAC69B. The call at 0xA22B4 supplies null. The server's
  slot 12 at 0x23CFE60 stores the supplied pointer at 0x597A6C0, or
  substitutes the default at 0x597A2E0 for null. The on-disk pointer also
  targets that default. GameFrame loads the same cell at 0x23D05A7.
- Before the slot 20 call at engine2+0xB425F, 0xB4224 passes the embedded
  globals to 0x5D7B0. Helper 0x24910 multiplies the integer tick by the
  float at +0x54 (interval per tick). The setup stores the float result
  at +0x30 (curtime) and integer tick at +0x44 (tickcount). Server
  GameFrame independently divides +0x30 by +0x54, adds 0.5 and truncates
  to +0x44, then restores saved time and tick at 0x23D0904 and 0x23D092D.
- Require engine2.dll timestamp 0x6B25CA1E and image size 0x972000 plus
  server.dll timestamp 0x6B2C2738, size 0x6CFC000 and the slot 20 target
  above before installing the hook. ReadProcessMemory copies the pointer
  anew and then the 0x58-byte prefix for each sample. Reject missing,
  partial, null and placeholder reads. Keep SimulationClock validation
  and reset the baseline on failure. No virtual getter or cached fallback.
  Native tests cover both builds, the slot check, synthetic field bytes,
  pointer replacement, read failures and the placeholder.

## Open issues
- Dedicated mode now rejects slot 0 and accepts only slot -1 with target 0
  or CT_NO_TARGET. Local console checks passed.
  Remote forwarding without `FCVAR_CLIENT_CAN_EXECUTE` is unknown. Verify
  the first remote player cannot run server commands before multiplayer use.
- Dedicated startup still logs `Could not PreloadLibrary ... Access violation`
  for DotaSharp and .NET assemblies, now also HelloPlugin.dll and TestPlugin.dll.
  The Dec 25 run logged these at 06:33:03 and continued to start the server.
  Cause and impact are unknown.
- The fork's GetCGlobals result remains unsafe for other consumers.
  Reinspect both binaries after updates before changing the guards.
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

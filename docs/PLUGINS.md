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
and loggers are invalid. IsMainThread returns false. Entity operations
return false or null. Logger calls throw ObjectDisposedException.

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

## Console API

Use `framework.Console` on the game main thread. For example, in Load:

```csharp
var console = framework.Console;
var limit = console.CreateConVar("sample_limit", 10, "Maximum items.");
limit.ValueChanged += (oldValue, newValue) =>
    framework.Logger.Info($"{oldValue} -> {newValue}");
console.AddCommand("sample_reset", "Reset the item limit.", info =>
{
    if (info.Caller.IsServer && info.ArgCount == 1) limit.Value = 10;
});
```

`GetArg(0)` is the command name. `Arguments` copies the engine tokens, including
quoted arguments as single strings. Check ArgCount before indexing.
`RemoveCommand(name)` returns false for unknown names and other owners.
Names match `[A-Za-z_][A-Za-z0-9_]{0,62}` and are case insensitive. Use a
plugin prefix. Duplicate names across commands and variables throw
InvalidOperationException. Invalid names throw ArgumentException.

Plugin commands and `ds_version`, `ds_ping`, `ds_dotnet`, `ds_clock`, `ds_events`, `ds_entities`, `ds_entity`, `ds_gamedata` and `ds_plugins`
share one caller check. DotaSharp parses the Windows process arguments at
load and matches a whole `-dedicated` token case-insensitively. This avoids
matching text inside paths or longer options. Parsing failure stops loading.

| Launch mode | Accepted (slot, target) pairs |
| --- | --- |
| Dedicated (`-dedicated`) | (-1, CT_NO_TARGET), (-1, 0) |
| Listen (no `-dedicated`) | (-1, CT_NO_TARGET), (0, 0) |

Other pairs are logged and rejected. Slot 0 may be a remote player on a
dedicated server. Accepted plugin commands reach managed code as slot -1
with `Caller.IsServer` true. Local dedicated and listen checks passed at
`05436d8` on build 7052. Remote forwarding without `FCVAR_CLIENT_CAN_EXECUTE`
remains unverified. Multiplayer stays blocked. Do not rely on
`Caller.IsServer` for authentication.

`IConVar<T>.Value` reads and writes bool, int, finite float or string.
Changes made through the console also raise ValueChanged on the main thread.
Engine filters, equality and queued writes apply. Avoid recursive writes.
Callback exceptions are logged. Unload, failed load, reload and shutdown
detach callbacks and invalidate handles. ICvar retains searchable names and
may retain values and help. Use the same type on reload.

## Server lifecycle and timers

Use matching ABI 9 builds. Access `framework.Server` on the game thread.

```csharp
var server = framework.Server;
server.MapStarted += map => framework.Logger.Info($"Starting {map}");
server.MapEnded += map => framework.Logger.Info($"Ending {map}");
server.NextFrame(() => framework.Logger.Info("Next simulation tick"));
var timer = server.Repeat(1, () => framework.Logger.Info($"Time {server.GameTime:F2}"));
server.Once(5, timer.Cancel);
```

Time is measured in validated simulation seconds observed since map start
or framework attachment. It resets after map end. A late framework load
uses the [current map name](#late-load-map-name) when available.
Loading a plugin mid-map does
not replay earlier events. Map end clears pending timers, including those
created by end handlers. Subscriptions persist across maps until removed
or the plugin closes. Unload, failed load, reload and framework shutdown
clear that scope's callbacks and subscriptions.

`NextFrame` and `Once(0, ...)` run on the next advancing simulation tick.
Delays must be finite and nonnegative. Repeats require a positive interval.
Call `Cancel()` on any handle, including from its own callback. A throwing
timer is logged and cancelled. Repeats run at most once per tick and wait
one interval from actual execution. Timers created in a timer callback
wait until a later tick.

Timers follow server simulation time. **Timers keep running during Dota
pause** because the server continues advancing its ticks and simulation
time. There is no pause-aware game-time timer yet. Non-simulating frames
and frozen ticks do not advance timers. During hibernation, any validated
consecutive ticks still count. There is no wall-time catch-up. Missing,
invalid or discontinuous samples require a fresh consecutive pair before
time advances.

Timers require [dota.gamedata](GAMEDATA.md) beside dotasharp.dll. Before
installing the GameFrame post-hook, DotaSharp checks the PE timestamp and
image size of both engine2.dll and server.dll. Each required signature must
match exactly once in the named code section. The initial vtable target
must be the inspected function. On reload, DotaSharp also accepts the exact
KHook trampoline recorded for that vtable if KHook confirms the same original.
If verification fails, startup logs one `Timers suspended.` message with
the reason. ABI 9, commands and level callbacks remain available. Timers
and next-frame callbacks cannot advance. Record that line and the game
build, then defer timer checks until the binary has been reviewed.

### Milestone 7 checks

Use `ds_gamedata` to check the resolved address and status of each entry.
The frame_slot address identifies the vtable cell. The GameFrame and
frame_rva addresses should agree. Field addresses require a live sample.

Run `ds_clock` twice several seconds apart while the match is running.
It reads globals without advancing the clock. `source` names the pointer
storage and `address` shows its current value. The server's placeholder
between maps is rejected. During simulation, check for `readable=1`,
increasing tickcount and advancing clock results. Counts accumulate since
framework load across map changes. `slot_20_target` is the current absolute
target address, including after a rejected load when the slot is readable.
`installed=yes` means the registered hook's live trampoline and original
match the verified pair. Check `calls` for actual delivery.
`simulating_true` includes calls rejected before clock sampling.
Level counts include all listener calls. Unreadable samples are counted
separately from invalid clock results. `last_tick_step` is the signed
tickcount difference from the clock's previous tick, or `n/a` without a
baseline. `last_result` is the last Observe return value in seconds
(zero for no advance, -1 for invalid, `n/a` before any observation).

Use HelloPlugin and TestPlugin only. Repeat on local listen and dedicated
servers. See [the launch settings](HANDOFF.md#status). Check `ds_dotnet`
for ABI 9 and look for the map start and advancing clock messages.

1. Run `ds_test_timers`. Expect `Timers PASS next=1 once=1 repeat=3` after
   about 1.5 simulation seconds. A start without a result while simulation
   advances is a failure. Capture any server clock warning.
2. Pause a running match and start the test. Check `ds_clock` twice while
   paused. Expect tickcount and curtime to increase and the test to finish
   while paused. Resume play. If testing hibernation, confirm the server
   stays alive and compare timing across sleep and wake.
3. Run `ds_test_timers unload`, then `ds_plugins reload TestPlugin` within
   ten simulation seconds. Expect collection and no probe failure. Repeat
   with `map dota` instead of plugin reload. Expect one end and one start.
4. Record `ds_clock`. Arm the probe again, unload and load DotaSharp through
   Metamod and capture `ds_clock` again. Expect the same slot target within
   this process, `installed=yes registered=1` and advancing ticks. Repeat
   the timer test. Check for one PASS, no duplicate callbacks and no old
   probe output after ten simulation seconds. Repeat this cycle at least
   three times, then verify clean shutdown.

## Late-load map name

Normal starts use the name from OnLevelInit. If Meta loads mid-map,
the first advancing simulation sample supplies the current map name
from server globals. The framework copies the string without adding
or removing paths or extensions. MapEnded receives the same name as
MapStarted, including an empty string if recovery failed.

Check on both local server modes with TestPlugin and matching gamedata.

1. Start `map dota`. Compare the TestPlugin start line with `ds_clock`.
   Expect `map="dota" source=OnLevelInit late_name_resolver=resolved`.
2. Unload and load DotaSharp through Meta during simulation. After ticks
   advance, expect one TestPlugin start with the same name and
   `map="dota" source=CGlobalVars.mapname late_name_resolver=resolved`.
3. Run `map dota` again. Check the end name against the late start and
   the next start against OnLevelInit. Repeat on a custom map if available.
4. With only the `map_name` record omitted on a late load, expect
   `map="" source=fallback-unresolved late_name_resolver=missing map_name`.
   A failed pointer or string read shows `source=fallback-read`.
   Confirm `ds_test_timers` passes and `ds_events` shows continuing delivery.
   Restore the matching profile after testing. Between maps the source
   is `none`.

## Framework reload

`meta unload dotasharp` stops managed plugins and detaches console callbacks.
The native DLL stays loaded until game exit so its registration records and
strings remain valid. Restart Dota to replace framework DLLs. Reloading a
managed plugin with `ds_plugins reload` still works without a restart.

DotaSharp refuses existing names without its own registration record. Reload
requires the same ICvar instance, entry kind and access indices, with no
active command or completion callback. A built-in collision fails framework
startup and detaches callbacks added in that attempt.

The native CI test simulates retained entries and callback removal. Only the
game can verify the live engine and Metamod behavior. On a local listen server
with HelloPlugin and `map dota`, repeat this cycle at least three times.

1. Run `meta unload dotasharp`. Check for plugin shutdown and collection.
   Verify `ds_version`, `ds_ping hello`, `ds_dotnet`, `ds_clock`, `ds_gamedata`, `ds_plugins list` and
   `ds_hello Light` produce no DotaSharp output while unloaded.
2. Run `meta load addons/dotasharp/bin/win64/dotasharp`. Check for one
   HelloPlugin load and no console name collision.
3. Run those commands again. Check for one response each, active ABI 9
   and a single HelloPlugin entry. Change `ds_greeting` to a different value,
   verify one change log and check the new greeting with `ds_hello Light`.
   Record whether the value survives the next cycle.

## Milestone 5 server checks

Verified at `2676f6e` on build 7052 with `map dota` on a local listen server
only. Remote client behavior remains unverified in milestone 6.

With HelloPlugin installed, run `ds_hello "Dota server"`, then
`ds_greeting "Welcome"`. Expect one change log and a new greeting on the
next command. Reload twice,
checking one callback per action and collection each time. Unload and confirm
neither command invocation nor convar edits reach the plugin.

To repeat the convar and failed-load checks, install the separate `TestPlugins` artifact
alongside HelloPlugin and the framework from the same run. Start a fresh
local game with `-insecure -console -dx11`, run `map dota` and wait for the map.

1. Run `ds_plugins load ThrowingPlugin`. Expect an intentional failure after registering
   `ds_test_throw` and a collected context. `ds_plugins list` should show
   HelloPlugin and TestPlugin only. Run `ds_test_throw`. An engine diagnostic
   is acceptable, but no plugin callback or FAIL line should appear. Verify
   the plugin list is unchanged.
2. Run `ds_hello Light` to confirm HelloPlugin still responds. Set
   `ds_test_bool 1`, `ds_test_int 12`, `ds_test_float 3.5` and
   `ds_test_string "manual check"` individually. Expect one old/new log per edit.
3. Query `sv_cheats` without arguments. Run `ds_test_run` twice. Expect four
   change logs and five PASS lines per run, including the refused engine
   name. Query `sv_cheats` again and compare values. The plugin never assigns
   to it. Verify the value separately because the API cannot read foreign convars.
4. Record the build and output. Remove the two test plugin directories with
   Dota closed after testing to stop the intentional startup failure.

## Game events

Use matching ABI 9 binaries. Subscribe on the main thread in Load.

```csharp
IDisposable subscription = framework.Events.Subscribe<EntityKilled>(kill =>
{
    if (kill.VictimIndex is int victim)
        framework.Logger.Info($"Victim {victim}, attacker {kill.AttackerIndex?.ToString() ?? "unknown"}");
});
```

| Record | Server name | Fields under test |
| --- | --- | --- |
| GameStateChanged | dota_game_state_change | none |
| EntityKilled | entity_killed | VictimIndex (entindex_killed), AttackerIndex (entindex_attacker) |
| PlayerUsedAbility | dota_player_used_ability | AbilityName (abilityname) |

Records are immutable copies. Missing keys yield null. Zero and empty
strings remain values. Indices do not guarantee that an entity still exists.
Each occurrence reaches each matching subscription once, even for identical
payloads. Keep handlers short. Exceptions are logged and later handlers run.
Dispose on the main thread to stop early. The framework removes subscriptions
on plugin unload or failed load. They survive map changes. New subscriptions
start with the next occurrence, including a nested occurrence. Disposal skips
pending calls in the current snapshot. Plugin management commands wait for
the outermost dispatch. Ordinary Meta unload requested during delivery is
retried through the engine command buffer. Avoid forced unload.

## Read-only kill participants

Since ABI 6, kills keep `VictimIndex` and `AttackerIndex` and independently supply
nullable `EntitySnapshot` values. Each snapshot contains only the observed
index and copied designer class name. It is safe to retain as history.
An index can be reused before the callback or after it returns. A
snapshot cannot establish the previous occupant or a summon's owner.

```csharp
framework.Events.Subscribe<EntityKilled>(kill =>
{
    if (kill.Attacker is { } attacker &&
        attacker.DesignerClassName.StartsWith("npc_dota_hero_", StringComparison.Ordinal))
    {
        // Use the copied name here. The victim may already be gone.
        string victim = kill.Victim?.DesignerClassName ?? "unknown";
        framework.Logger.Info($"{attacker.DesignerClassName} killed {victim}");
    }
});
```

`ds_entities` reports static resolver status and two rows of saturating
counters. Each kill adds one outcome per role. Counters survive TestPlugin
reload and map changes and reset on Meta load. `ds_entity <index>` takes
a decimal index and samples the current occupant without changing counts.

| Outcome | Meaning |
| --- | --- |
| ok | Both samples agreed and the copied name was valid. |
| missing, range | Missing event key or index outside 0 through 32766. |
| disabled, root | Unresolved entity group or inconsistent live system, list or table. |
| read, chunk, empty | Unsafe or failed read, missing chunk or empty instance. |
| handle, flags, backlink | Sentinel or wrong index, rejected lifecycle bits or mismatched identity. |
| name, changed | Missing or invalid name, or the occupant changed during sampling. |

## Milestone 10 slice 1 checks

Use the framework, gamedata and TestPlugin from one ABI 9 build. Run
the following sequence twice, once from the local listen server console
and once from the local dedicated server console. Capture the console
directly. The local console.log omits DotaSharp messages.

1. Run `map dota`. Once simulation advances, run `ds_version`, `ds_dotnet`,
   `ds_plugins list`, `ds_clock`, `ds_events` and `ds_entities`. Expect
   ABI 9, TestPlugin loaded, map dota, all three registrations and
   `[DotaSharp] entity resolver: resolved`. Record initial counts.
2. Run `ds_entity -1` and `ds_entity 32767`. Both must report
   `reason=range`. Run `ds_entity invalid` and expect usage help.
   Run `ds_entity 0` to check a valid index (world or an explicit miss).
   Manual reads must leave both counter rows unchanged.
3. Run `ds_plugins reload TestPlugin` to reset its log limits. On listen,
   have a known hero last-hit a creep. On dedicated, observe a known
   bot hero killing a creep. Include creep-on-creep kills and summons
   where possible. Record `kill #N` lines with `victim=index/class` and
   `attacker=index/class`. Expect the first three kills and the first
   three whose observed attacker starts with `npc_dota_hero_`. Overlap
   uses one line tagged `hero #N`. Check actual unit classes against
   independent server inspection. A miss shows `unknown`.
4. Immediately run `ds_entity <index>` with the surviving hero's printed
   index. Expect `index=N handle=0xHHHHHHHH flags=0xFFFFFFFF class=NAME`
   where the hex digits are placeholders. Check the low 15 handle bits
   equal N and the class matches. Repeat for the victim. It can already
   be absent or replaced. If an index recurs after removal, compare the
   full handles and verify the new occupant independently.
5. After more than three kills of each kind, run `ds_test_events`,
   `ds_events` and `ds_entities` again. During a quiet interval compare
   deltas. Each role's outcome sum should equal the native kill count
   delta, including misses. Managed and plugin kill deltas should match.
   Record unexpected `root`, `flags` or `changed` counts. Verify
   `ds_test_events throw` still gives one isolation PASS on the next kill.
6. Repeat after `map dota`, then mid-match `meta unload dotasharp` and
   `meta load addons/dotasharp/bin/win64/dotasharp`. Verify fresh
   snapshots, `ds_clock` showing `source=CGlobalVars.mapname` after the
   late start and `ds_test_timers` PASS.
7. For isolation, use separate copies of the matching profile.
   Omit only `entity_root` and reload mid-match. Expect a resolver error,
   `ds_entity 0` reporting `disabled`, raw kill indices with unknown
   names, continuing events, a recovered map name and passing timers.
   Restore that line. Separately omit only `event_layout`, only
   `signature GameFrame` or only `map_name`, reloading for each case.
   Verify manual lookup of a known live unit still works. Without events
   there is no kill trigger. Without GameFrame there is no advancing
   clock or synthetic late start. Restore the original profile and reload.

## Entity references and enumeration

Use `framework.Entities` on the game main thread. Capture the occupant
when you first observe an index. Capturing from a historical kill or page
can select a replacement. Keep the opaque `EntityRef` in its issuing
plugin and call `TryRead` each time you need a fresh copy.

```csharp
var entities = framework.Entities;
framework.Events.Subscribe<EntityKilled>(kill =>
{
    if (kill.AttackerIndex is int index && entities.TryCapture(index, out var attacker))
    {
        framework.Server.NextFrame(() =>
        {
            if (entities.TryRead(attacker, out var current))
                framework.Logger.Info($"Still present {current.Index} {current.DesignerClassName}");
        });
    }
});
```

Discard a failed reference. A reference expires after five minutes of
uptime even while paused. Map changes, observed system loss or replacement,
slot loss or reuse, plugin unload and framework shutdown invalidate it.
See [serial wrap limits](ENTITIES.md#slice-2--durable-references-and-enumeration).
Off-thread or closed services return false for both operations.

`entities.Enumerate(startIndex, designerClassName)` examines at most 64
consecutive indices starting at `startIndex` (default 0). The optional
filter matches the entire designer name with ordinal case sensitivity.
The result is null for invalid input, off-thread use, closed scope or
unavailable system. A valid `EntityPage` contains copied `Items` and a
nullable `NextIndex`. Schedule another batch on a later frame even when
Items is empty if NextIndex has a value. Stop at null NextIndex. Restart
on map change. Pages can differ as the game advances.

## Milestone 10 slice 2 checks

Run this checklist twice with matching ABI 9 artifacts and TestPlugin.
Use the local listen console with `-insecure -console -dx11` and start
`map dota`. For the local dedicated console use the
[dedicated launch settings](HANDOFF.md#status) with hibernation disabled
and bots active. Capture console output directly in each mode.

1. Once simulation advances, check `ds_version`, `ds_dotnet` (ABI 9),
   `ds_plugins list` (TestPlugin) and `ds_entities` (resolved).
   Run `ds_entity_list`, then `ds_entity_list 64`. Expect increasing
   indices in 0–63 and 64–127 respectively, with `next=64` and `next=128`.
   Run `ds_entity_list 32766` for `next=end` and `ds_entity_list -1` for usage.
2. Run `sv_cheats 1` before using `ent_find`, then run
   `ent_find npc_dota_hero_`. Choose a living hero on listen and a
   living bot hero on dedicated. Substitute its decimal index for `N` and
   full designer name for `NAME` below. Compare `ent_find_index N`,
   `ds_entity N`, `ds_entity_list N` and `ds_entity_list N NAME`. Record the
   full handle. Every filtered result must match NAME. Expect zero for
   `ds_entity_list N ds_nonexistent_class`. Only the requested page is
   filtered. The engine command names appear in build 7052 strings.
   If unavailable, use a logged hero attacker index and leave independent
   comparison pending.
3. Run `ds_entity_hold N`, then `ds_entity_check` twice. Expect `held`
   followed by two `valid` results for that index and class. Repeat with
   a temporary lane creep from `ent_find npc_dota_creep_lane`. Record
   `ds_entity N` while alive. Last-hit it on listen or watch a bot kill
   it on dedicated. Wait for removal. Check `ds_entity_check` for
   `held reference invalid`. Keep the same hold and poll `ds_entity N`
   as waves spawn. When N returns with a different handle, check again.
   The old reference must stay invalid even for the same class. A fresh
   hold should work. Also repeat without checking until N is reused.
   Only count reuse observed within five minutes. Otherwise mark it pending.
4. Hold a live hero again. Run `map dota`. After map start,
   `ds_entity_check` must report `held reference invalid`. Find a new
   live index, hold it and confirm `valid`. Run `ds_plugins reload TestPlugin`.
   Expect context collection and `ds_entity_check` reporting `no held reference`.
5. Hold a live occupant. Run `meta unload dotasharp` and then
   `meta load addons/dotasharp/bin/win64/dotasharp`. After the late map
   start check `ds_entity_check` for `no held reference`. Repeat the
   listing and a fresh hold/check. Confirm `ds_events` registrations and
   matching kill counts, `ds_clock` map name and `ds_test_timers` PASS.
   For expiry, hold a surviving hero for over five minutes, verify its
   handle stayed the same and expect `held reference invalid`.

## Reading health

Use the issuing plugin's `framework.Entities` on the game thread.
Capture a live index once and reuse the opaque reference for later
samples. Only consume the output when the call succeeds.

```csharp
if (framework.Entities.TryGetHealth(reference, out int health))
    framework.Logger.Info($"Health {health}");
```

A successful read can return zero. Failure can mean an expired, stale or
foreign reference, a schema failure or an unsupported instance binding.
Schema failure leaves a valid reference available to `TryRead`. The API
exposes only the signed health value. `ds_schema [class] [field]` is a
server console diagnostic for exact identifiers and supported builtins.
TestPlugin's `ds_entity_health` uses the last successful `ds_entity_hold`.

## Milestone 10 slice 3 checks

Use matching ABI 9 artifacts on build 7052, HelloPlugin and TestPlugin.
Capture the console directly. Repeat steps 1–6 in each local mode.

- On listen use `-insecure -console -dx11`, run `map dota` and select
  Axe if possible. Use a living lane creep as a second target.
- On dedicated use the [local launch settings](HANDOFF.md#status) with
  hibernation disabled. Run `sv_cheats 1` and `dota_bot_populate` if
  bots are needed. Observe a bot hero and a living lane creep.

1. Once the match advances, run `ds_version`, `ds_dotnet`, `ds_clock`,
   `ds_entities` and `ds_events`. Check ABI 9, map dota, resolved entity
   group and three registrations. Run `sv_cheats 1` before `ent_find`.
2. Run `ds_schema`, `ds_schema CDOTA_BaseNPC_Creep_Lane m_iHealth` and
   `ds_schema CDOTA_Unit_Hero_Axe m_iHealth`. Expect server.dll,
   the requested class, `declaring=CBaseEntity`, `type=int32 size=4
   alignment=4` and matching offsets (offline 7052 expectation 0x2D0).
   Try `ds_schema CDOTA_BaseNPC m_flMana` for a float32 diagnostic.
   Expect unavailable for `ds_schema Missing7052 m_iHealth`,
   `ds_schema CBaseEntity missing7052`, `ds_schema CTakeDamageInfo m_iHealth`
   and `ds_schema CBaseEntity m_CBodyComponent`. Repeat `ds_schema`.
3. Use `ent_find npc_dota_hero_` and `ent_find npc_dota_creep_lane`.
   For each target replace N with its decimal index. Run `ent_find_index N`,
   `ds_entity N`, `ds_entity_hold N`, `ds_entity_check` and `ds_entity_health`.
   Record class, handle and `health=H`. Compare with independent server
   health at full health and after a nonlethal hit. On listen, select
   the unit, use `ent_text N` for the server overlay and last-hit a
   different creep to check removal. Clear with `ent_text_clear`.
   On dedicated, sample around bot combat. The local dedicated console
   reports `script` as unknown on build 7052. Leave independent health
   comparison pending until a separate working server-side source is
   available.
4. Hold a creep until removal. Expect `ds_entity_health` to print
   `health unavailable` and `ds_entity_check` to report invalid. Hold
   a living hero and run `map dota`. After map start expect unavailable
   for that hold. Repeat steps 2–3 with a fresh index.
5. Run `ds_plugins reload TestPlugin`. Check `ds_entity_health` for
   `no held reference`. Capture again. Run `meta unload dotasharp` then
   `meta load addons/dotasharp/bin/win64/dotasharp`. Expect no hold,
   then repeat steps 2–3. Confirm `ds_events` kill deltas match, kill
   logs contain participant names and `ds_test_timers` reports PASS.
6. For failure isolation use a separate matching profile with only
   `schema_module` removed. Reload Meta. Expect `ds_schema` unavailable.
   Hold a new live unit, check `ds_entity_health` for `health unavailable`
   and confirm `ds_entity_check` still reports valid. Verify `ds_entity_list N`,
   participant names, `ds_events`, `ds_clock` and `ds_test_timers` as above.
   Restore the original profile, reload Meta and repeat steps 2–3.

## Hero wearables

On the main thread, capture the intended hero and pass its scoped
`EntityRef` to `IEntities.TryGetWearables`. This ABI 9 diagnostic returns
a read-only list of copies in server vector order. Handles include their
serials and are observations only. Every returned owner matched the hero
at the time of the read. A failed call gives an empty list and a reason.

```csharp
if (!framework.Entities.TryCapture(index, out var hero)) return;
if (!framework.Entities.TryGetWearables(hero, out var items, out var reason))
{
    framework.Logger.Warning(reason);
    return;
}
foreach (var item in items)
    framework.Logger.Info($"{item.DesignerClassName} def={item.ItemDefinitionIndex} style={item.OverrideStyle}");
```

### Listen check with Axe

Use the matching framework, gamedata and TestPlugin on local 7052 with
`-insecure -console -dx11`. Start the map and select Axe.

```text
map dota
```

Once Axe has spawned, confirm the installed revision and
`active (DotaSharp.Core, ABI 9)`.

```text
ds_version
```

```text
ds_dotnet
```

Enable the local entity search and find the live hero.

```text
sv_cheats 1
```

```text
ent_find npc_dota_hero_axe
```

Replace 1260 below with the reported decimal index. Check for
`class=npc_dota_hero_axe` and note the entire hexadecimal handle.

```text
ds_entity 1260
```

```text
ds_wearables 1260
```

Expect `wearables index=1260 count=N` and exactly N lines of the form
`wearable handle=0xHHHHHHHH class=NAME owner=0xOOOOOOOO match=1 def=D style=S`.
Each owner must equal the hero handle. Record the count, classes, definitions
and raw style bytes. Repeat while the same Axe is alive. If a known weapon
is equipped, check for its definition. A zero count is a valid empty server
vector. It leaves weapon visibility and loadout coverage unresolved.
Style 255 is a possible raw override. The effective displayed style is unknown.

Try a live lane creep index in the same command. Expect
`wearables unavailable index=... reason=not a verified hero`. Any failure
must give a reason and no partial rows. Capture the reason verbatim.
Confirm `ds_schema`, health and normal entity lookups still work.
Repeat on local dedicated with a spawned bot hero using its actual index.

## Milestone 8 checks

Use the matching framework and TestPlugins artifacts on a local listen
server and a local dedicated server. Capture the build and console output.

1. Check `ds_dotnet` for ABI 9 and `ds_events` after map start. Expect a
   resolved manager and three registrations. Change game state, cast an
   ability and cause kills. Check the first three logs of each type against
   the actual actions and record nulls. Compare `ds_test_events` totals
   with changes in `ds_events`. Native counts callbacks by name. Managed
   counts accepted notifications, even with no subscribers or a handler
   exception. The last error is retained for diagnosis.
2. Run `ds_test_events throw` and cause two kills. Expect one intentional
   exception and one Event isolation PASS. Counts must continue increasing
   without per-kill logs after both three-message limits are reached.
3. Change map and recheck registration. Run `ds_plugins reload TestPlugin`
   twice. Expect context collection and fresh plugin totals. Framework
   counts persist. Unload TestPlugin and check that native counts continue
   without plugin logs. Load it and check one delivery per occurrence.
4. Use ordinary Meta unload/load mid-map. Check fresh counters, matching
   delivery deltas and `ds_test_timers`. In separate test profiles omit
   an event record, then restore it and omit a timer record. Reload each
   time. Only the affected feature should stop. Restore the package profile.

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

# DotaSharp roadmap

Build as complete a C# server plugin framework as practical for Dota 2 LAN
listen servers and online dedicated servers, initially on Windows x64.
CounterStrikeSharp guides the feature set and developer experience. Validate
each interface, event, layout and calling convention against Dota itself.

Limit testing to local servers. Remote caller behavior remains unverified.
Multiplayer is blocked. Do not expose a server to the Internet.

## Foundations

Each numbered milestone lists the checks required to accept it. Record the
commit, Dota build, server mode and evidence in [HANDOFF.md](HANDOFF.md).
Repeat affected tests after engine updates. Ship examples and cleanup tests
with each new API.

Implementation order after milestone 7 starts with the first slice of
**milestone 9 before milestone 8**. Game events and later milestones need
the shared address resolver. The milestone numbers below remain stable.

1. **Native plugin (verified).** Load through the dota2-fix Metamod fork,
   print the expected commit, start a map, unload and load again without a crash.
2. **.NET hosting (verified).** Start .NET 10, confirm active status, shut
   down and restart the host in the same game process.
3. **Managed API (verified).** Round-trip Unicode through ping, reject
   off-thread engine calls and report managed exceptions without stopping Dota.
4. **Plugin lifecycle (verified).** Discover HelloPlugin, replace it while
   running, reload the new version and collect the previous load context.
5. **Commands and convars (verified on a local listen server only).**
   Quoted arguments, retained values and repeated framework reloads passed.
   The [local checks](PLUGINS.md#milestone-5-server-checks) completed at
   `2676f6e` on build 7052 with one notification per change, C# round trips
   for all four types, collision refusal and cleanup after a throwing Load.
   The remote client check remains unverified in milestone 6.

## Server modes and engine services

6. **Dedicated feasibility and caller safety (local checks verified).**
   At `05436d8` on build 7052 the dedicated console, plugin and framework
   reloads and clean shutdown passed. Listen console checks also passed.
   Remote testing remains unverified without a second client. Compare listen host, dedicated
   console and remote clients including the first player in slot 0. Record
   slot, target, forwarding with the current command flags and actual dispatch
   for each. Check built-ins as well as plugin commands. Require a reliable
   origin check, reject ambiguous callers and prove remote players cannot
   exercise server privileges. Block multiplayer support if this fails.
7. **Server lifecycle and timers (ABI 4, verified locally except hibernation).**
   Listen and dedicated checks passed at `134bdd1ddfe3`, build 7052. On the
   dedicated server with HelloPlugin and TestPlugin, GameFrame installed,
   simulation advanced with zero unreadable or invalid samples and
   `ds_test_timers` passed. The armed probe stayed silent after TestPlugin
   reload. Armed `map dota` gave one end and one start (`OnLevelInit=2`,
   `OnLevelShutdown=1`) and timers passed afterwards. Three armed Meta reloads
   retained the same slot target. No crash or hang was noticed on `quit`.
   Timers follow simulation through Dota pause. A pause-aware timer is later work.
   [Hibernation timer checks](PLUGINS.md#milestone-7-checks) remain open in
   both modes. The separate empty dedicated run logged a GC build mismatch
   and an orderly quit while hibernating. Startup PreloadLibrary access
   violations now include both plugins. Cause and impact remain unknown.
   See [local results and log evidence](HANDOFF.md#status). Remote checks
   remain open and multiplayer stays blocked.
8. **Game events (verified in both local modes).** On `9c64b0a` all three
   events registered and native and managed counts matched, including
   dedicated bot casts. Handler isolation, plugin reload, Meta reload and
   map changes passed. The late-load map name fix was verified in both
   local modes on `673bf96`.
   The user verified both gamedata failure cases on the local listen server.
   - With `no-event.gamedata`, the event resolver reported
     `missing or invalid event layout, methods or site`. All three events
     showed `registered=0`, all 12 `ds_gamedata` entries resolved and
     `ds_test_timers` passed.
   - With `no-timer.gamedata`, the resolver succeeded and all three events
     showed `registered=1`. Native/managed counts matched at 8/8 state
     changes, 13/13 kills and 5/5 casts. Timers were disabled with
     `GameFrame missing entry`. `ds_test_timers` printed only the start line.
9. **Game data and signatures (first slice verified locally).**
   [Game data v1](GAMEDATA.md) supplies GameFrame and globals for an exact
   platform and PE build pair. Require unique matches in the named module's
   code and validate fields and addresses before use. At `a6348c5`, build
   7052, every `ds_gamedata` entry resolved and timers passed in both local
   modes. One armed listen-server Meta reload retained the slot target,
   produced no probe output and passed timers again. The dedicated hook
   installed and the clock advanced with no invalid or unreadable samples.
   On `9c64b0a` a mid-match dedicated Meta unload/load retained
   `slot_20_target=0x2D4BDEF0800` with no invalid or unreadable samples.
   Timers passed after reload and after `map dota`. Repeated Meta reload
   coverage remains open.
   Native CI and the listen-server tests above cover failure isolation.
   Extend the resolver as later features need more entries.
10. **Entities and schema ([design](ENTITIES.md)).** ABI 6 slice 1,
    read-only kill participant snapshots, is verified on local listen and
    dedicated servers on `e343a27`. Hero attackers and creep victims
    resolved. Handle `0x89E984EE` for index 1262 survived a listen Meta
    reload. Dedicated `ds_entity 1307` resolved to Razor. After `map dota`,
    successful lookups rose from 156 to 170 with zero failures.
    Slice 1 is fully verified locally. On the listen server,
    `no-entity.gamedata` reported `missing or invalid entity_root`.
    Victim and attacker each showed `disabled=16` with every other
    counter zero. Kills with participant indices increment the disabled
    counters. `ds_entity 0` returned `reason=disabled`, all three events
    stayed registered, `entity_killed` native and managed counts were
    26/26, and `ds_test_timers` passed. The commands may have sampled at
    different moments, but the reason for the 16 versus 26 difference
    is unconfirmed. Kill log lines were not reported.
    The user reports slice 2 checks passed on build 7052, `25b8926`
    (ABI 7), on local listen and dedicated servers. Both passed listing,
    pagination, exact name filters and zero results for a nonexistent name.
    Dedicated also checked `next=end` and usage help for `-1`. Held hero
    references stayed valid, a held creep reference became invalid after
    death, and map change invalidated references. TestPlugin reload and
    Meta unload/load left no held reference. Five-minute expiry passed.
    Dedicated index 1313 kept handle `0x93100521` while its reference
    became invalid. Listen index 1347 showed the same class and its
    earlier handle was not captured. After Meta reload, listen reported
    kills 18/18 and timers PASS. Dedicated reported three registrations
    and timers PASS, with kills 0/0 before any kill and kill logs later.
    Live reuse of the same index by a new occupant remains pending and
    has offline test coverage.
    For slice 3 on build 7052, `197250c` (ABI 8), the user reported
    listen resolution of int32 health at 0x2D0 declared by CBaseEntity
    for CBaseEntity, lane creep and Axe, and CDOTA_BaseNPC mana at 0xA88.
    Missing class and field probes were unavailable. Axe health matched
    the display and changed over time. Map change invalidated a hold,
    TestPlugin reload cleared it, and schema, health and timers passed
    after Meta reload. Dedicated resolved 0x2D0 and read Pudge at 692,
    then 882 and 835 after Meta reload. A held lane creep read 300 and
    became unavailable about two minutes later. TestPlugin reload
    cleared the hold and timers passed.

    The user reported that listen schema failure isolation passed on
    build 7052, `197250c` (ABI 8, `ds_version` showed `197250c1fce0`).
    With only `schema_module` removed, all 12 `ds_gamedata` entries
    resolved and `ds_schema` reported
    `schema unavailable: missing or invalid schema records`.
    Juggernaut at index 1251 was inspectable and could be held. Health
    was unavailable and the hold stayed valid. `ds_entity_list 0`
    listed `worldent` and `dota_player_controller` with `next=64`.
    A kill log included both participant names. The clock hook was
    installed with `unreadable=0` and `invalid=0`, and timers passed.
    All three events were registered, with native/managed counts of
    8/8 state changes, 54/54 kills and 0/0 casts.

    In the follow-up listen run after the restore instructions,
    `ds_schema` resolved `CBaseEntity.m_iHealth` at 0x2D0 as int32,
    size 4, alignment 4, declared by CBaseEntity, before and after both
    negative probes. `ds_schema CTakeDamageInfo m_iHealth` returned
    unavailable with `wrong class scope`, and
    `ds_schema CBaseEntity m_CBodyComponent` returned unavailable with
    `unsupported field type`. Both probes passed on listen. A held Lina
    at index 1260 returned `health=620`. The installed hash after
    restoration and an on-screen comparison for 620 were unreported.

    On dedicated 7052, `197250c`, the user reported CBaseEntity.m_iHealth
    at 0x2D0 before and after the expected `wrong class scope` and
    `unsupported field type` results. With `no-schema.gamedata`, 12
    gamedata entries resolved, schema reported `missing or invalid schema
    records`, page 0 listed only worldent, timers passed and state events
    reached 6/6. Kills and abilities stayed 0/0 (unexercised). The user
    restored the original file and reported installed SHA-256
    `57CB3166692206E544BF7D9B680354E8E58439BBCA369A80AB77B91948630957`.
    The GC now requests 7057 while the installation remains 7052.
    Independent dedicated health comparison remains pending. The
    dedicated console reports `script` as unknown. Slice 4
    remains a proposal for a supported write and replication check.
11. **Player management.** Track connect, authentication, team, hero,
    disconnect and reconnect. Verify targeting, bot handling and messaging.
    Slot reuse must never transfer identity or state to another player.

**Milestone 11a. Cosmetics for players and game objects.**
[Build 7052 offline research](COSMETICS.md) complete. ABI 9 implements
the first read-only wearable probe. [Live verification](PLUGINS.md#hero-wearables)
is pending in both modes. Target an optional server plugin on
local LAN listen and dedicated servers. The framework supplies generic
typed reads, ownership, lifecycle, resources, supported replicated
operations and recipient filtering. The plugin handles item selection,
eligibility, compatibility, scope, restoration and diagnostics.

Cover all hero slots, styles, gems, arcanas, personas, summons, effects
and particles, couriers and their parts, wards, effigies, towers, lane
and siege creeps, Ancients, Roshan and Tormentors. Track all player slots
including terrain, weather, music, announcers, mega-kills, banners, HUD,
versus scenes, cursor and loading screens, plus emoticons. Preserve the
distinction between per-player, team, shared and client-only behavior.
Keep unsupported choices explicit.

Check a manually selected hero's wearable handles, owners, definitions
and raw style overrides. Compare with EconItems in a later slice. Require
milestone 11 identity for targeting and independently verified writes
and precache before a reversible local weapon test. Check a stock client
on each host type. Re-equip, attachment creation, client caches and
per-viewer control remain open. Respect [Valve rules](COSMETICS.md#valve-rules-and-release-boundary).
Keep testing local with eligible items only. No account or client changes.

12. **Hooks.** Verify a Dota-specific pre/post hook with known arguments,
    ordering and return behavior. Test exceptions, removal during dispatch,
    reload and shutdown. Disable hooks when game data validation fails.

## Plugin services and release

13. **Plugin configuration.** Generate per-plugin defaults, validate typed
    settings, migrate an old file and retain working settings on invalid reload.
14. **Localization.** Resolve per-player locales, substitutions and fallback
    strings. Verify two languages, Unicode and missing keys in the same session.
15. **Admin permissions.** Bind groups, grants, overrides and immunity to
    authenticated identities. Test denial by default, reconnect, revocation
    and target restrictions through both server and player command paths.
16. **Chat commands.** Parse aliases, prefixes and quoted arguments from
    verified senders. Test team and public chat, permission denial, private
    replies, suppression and exactly one dispatch after reload.
17. **Menus.** Provide localized, paginated choices through a verified Dota
    interface. Test two independent players, permission changes, cancellation,
    timeout and cleanup on disconnect, map change and plugin unload.
18. **Plugin author documentation and templates.** Publish an API reference,
    lifecycle and compatibility guidance and a dotnet template. From a clean
    checkout, create, build, install and reload a sample using only the guide.
    Verify its config, translations, command, event and timer cleanup.
19. **LAN and online release qualification.** With explicit authorization,
    run the same packaged build on LAN listen and online dedicated servers.
    Require multi-client permission and caller tests, map rotation, repeated
    reloads, sustained play and recovery after restart. Publish the tested
    build matrix, known limitations and rollback instructions for each mode.

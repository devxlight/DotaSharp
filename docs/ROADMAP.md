# DotaSharp roadmap

Build as complete a C# server plugin framework as practical for Dota 2 LAN
listen servers and online dedicated servers, initially on Windows x64.
CounterStrikeSharp guides the feature set and developer experience. Validate
each interface, event, layout and calling convention against Dota itself.

Only local listen-server testing is authorized today. Dedicated support is
unverified. Slot 0 can be a remote player. Do not deploy the current caller
rule to multiplayer or expose a server to the Internet.

## Foundations

Each numbered milestone lists the checks required to accept it. Record the
commit, Dota build, server mode and evidence in [HANDOFF.md](HANDOFF.md).
Repeat affected tests after engine updates. Ship examples and cleanup tests
with each new API.

1. **Native plugin (verified).** Load through the dota2-fix Metamod fork,
   print the expected commit, start a map, unload and load again without a crash.
2. **.NET hosting (verified).** Start .NET 10, confirm active status, shut
   down and restart the host in the same game process.
3. **Managed API (verified).** Round-trip Unicode through ping, reject
   off-thread engine calls and report managed exceptions without stopping Dota.
4. **Plugin lifecycle (verified).** Discover HelloPlugin, replace it while
   running, reload the new version and collect the previous load context.
5. **Commands and convars (partially verified).** Verify quoted arguments,
   one notification per change, retained values across plugin reload and
   repeated framework reloads without collisions. These passed on a listen
   server through 8975d36. Finish [local checks](PLUGINS.md#milestone-5-server-checks)
   with bool, int, float and string reads and writes from both sides, collision
   refusal and a throwing Load that leaves no callbacks or retained context.
   The remote caller check belongs to milestone 6.

## Server modes and engine services

6. **Dedicated feasibility and caller safety (unverified).** Once separately
   authorized, use an isolated dedicated server and a second client. Verify
   startup, map load, plugin reload and shutdown. Compare listen host, dedicated
   console and remote clients including the first player in slot 0. Record
   slot, target, forwarding with the current command flags and actual dispatch
   for each. Check built-ins as well as plugin commands. Require a reliable
   origin check, reject ambiguous callers and prove remote players cannot
   exercise server privileges. Block multiplayer support if this fails.
7. **Server lifecycle and timers.** Verify GetServerGlobals and clock access
   before use. Run next-frame, one-shot and repeating callbacks on the game
   thread. Test pause, cancellation, map changes and unload with no late calls.
8. **Game events.** Confirm names and payloads against live Dota events.
   Deliver one typed notification per occurrence, handle missing fields,
   isolate throwing handlers and remove subscriptions on unload.
9. **Game data and signatures.** Select data by platform and build. Validate
   each required address against the tested module. Missing, ambiguous or
   incompatible data must disable only dependent features with a diagnostic.
10. **Entities and schema.** Resolve field types at runtime. Enumerate entities,
    read a known field and verify a supported write on a test entity. Reject
    mismatched types and stale handles after destruction, reuse or map change.
11. **Player management.** Track connect, authentication, team, hero,
    disconnect and reconnect. Verify targeting, bot handling and messaging.
    Slot reuse must never transfer identity or state to another player.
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

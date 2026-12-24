# DotaSharp roadmap

CounterStrikeSharp is a reference for feature scope. Verify every CS2-specific
assumption against Dota 2, including interface versions, event payloads, entity
layouts, signatures and calling conventions. Record the tested Dota build and
repeat affected checks after game updates.

1. **Native plugin.** Verify Windows x64 packaging, VDF discovery, the load
   banner, `ds_version`, unload and restart on a local Dota server.
2. **.NET hosting.** Resolve hostfxr, start the runtime and invoke a managed
   entry point. Report missing runtimes and initialization failures cleanly.
3. **Managed API.** Version the native boundary. Define logging, string ownership,
   thread affinity and exception handling. Test calls in both directions.
4. **Plugin loading and hot reload.** Isolate dependencies in collectible load
   contexts. Release callbacks and resources on unload. Verify repeated reloads
   leave one active instance and allow old contexts to be collected.
5. **Commands and convars.** Add registration, argument parsing, caller checks,
   typed values and change callbacks. Remove registrations with their owner.
6. **Game events and timers.** Verify Dota event names and fields. Schedule
   callbacks on the server thread and test pause, map change and cancellation.
7. **Entities and schema.** Resolve schema fields at runtime and expose typed
   handles. Reject stale handles after destruction or map transitions.
8. **Game data and signatures.** Version Dota-specific data by platform and game
   build. Disable dependent features on missing or ambiguous matches.
9. **Hooks.** Verify pre/post callbacks on a Dota test server. Test return values,
   callback ordering and safe removal during plugin reload and server shutdown.

# DotaSharp roadmap

CounterStrikeSharp is a reference for feature scope. Verify every CS2-specific
assumption against Dota 2, including interface versions, event payloads, entity
layouts, signatures and calling conventions. Record the tested Dota build and
repeat affected checks after game updates.

1. **Native plugin.** Verified in Dota 2 on Windows x64 including load,
   `ds_version`, unload and reload.
2. **.NET hosting.** Verified hosting, `ds_dotnet`, `ds_version`, unload and
   reload on a running Dota 2 server.
3. **Managed API.** Implemented DotaSharp.API services, ABI 2, thread checks,
   exception diagnostics and the `ds_ping` round trip. In-game verification
   pending using the [smoke test](../README.md#smoke-test).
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

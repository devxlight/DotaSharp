# DotaSharp roadmap

CounterStrikeSharp is a reference for feature scope. Verify every CS2-specific
assumption against Dota 2, including interface versions, event payloads, entity
layouts, signatures and calling conventions. Record the tested Dota build and
repeat affected checks after game updates.

1. **Native plugin.** Verified in Dota 2 on Windows x64 including load,
   `ds_version`, unload and reload.
2. **.NET hosting.** Verified hosting, `ds_dotnet`, `ds_version`, unload and
   reload on a running Dota 2 server.
3. **Managed API.** Verified DotaSharp.API services, ABI 2, thread checks,
   exception diagnostics and the `ds_ping` round trip on a running Dota 2 server.
4. **Plugin loading and hot reload.** Implemented `IPlugin`, startup discovery,
   isolated shadow copies, `ds_plugins` and unload collection checks.
   [Verified in game](PLUGINS.md#in-game-verification) at `fefaae1` by reloading
   HelloPlugin from 1.0.0 to 1.1.0 and confirming collection of the old load context.
5. **Commands and convars.** Implemented scoped commands, engine arguments,
   server caller checks, typed values and change callbacks in ABI 3.
   [Awaiting in-game verification](PLUGINS.md#milestone-5-server-checks).
6. **Game events and timers.** Verify Dota event names and fields. Schedule
   callbacks on the server thread and test pause, map change and cancellation.
7. **Entities and schema.** Resolve schema fields at runtime and expose typed
   handles. Reject stale handles after destruction or map transitions.
8. **Game data and signatures.** Version Dota-specific data by platform and game
   build. Disable dependent features on missing or ambiguous matches.
9. **Hooks.** Verify pre/post callbacks on a Dota test server. Test return values,
   callback ordering and safe removal during plugin reload and server shutdown.

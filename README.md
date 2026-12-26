# DotaSharp

DotaSharp is a server-side C# framework in development for Dota 2 on Windows x64.
Milestones 1-5 are verified on a local listen server. Local dedicated console
checks passed at `05436d8`. Remote clients remain unverified and multiplayer
is blocked. See the [plugin guide](docs/PLUGINS.md)
for the separate HelloPlugin artifact and `ds_plugins` commands, or the
[roadmap](docs/ROADMAP.md) for planned features.

## Build and install

Push to main or run **Build DotaSharp** in GitHub Actions. For local builds
follow [AGENTS.md](AGENTS.md). AMBuild uses the Windows x64 host pack
10.0.0 from SDK 10.0.100 for the headers and nethost.dll.

Install the .NET 10 x64 runtime and the
[Metamod fork](https://github.com/devxlight/metamod-source/tree/dota2-fix).
With the game stopped, extract dotasharp-win64 into game/dota/ and merge
the addons directories.

```text
addons/metamod/dotasharp.vdf
addons/dotasharp/bin/win64/dotasharp.dll
addons/dotasharp/bin/win64/dota.gamedata
addons/dotasharp/bin/win64/nethost.dll
addons/dotasharp/bin/win64/DotaSharp.API.dll
addons/dotasharp/bin/win64/DotaSharp.Core.dll
addons/dotasharp/bin/win64/DotaSharp.Core.deps.json
addons/dotasharp/bin/win64/DotaSharp.Core.runtimeconfig.json
```

## Commands and convars

Milestone 5 passed on build 7052 at `2676f6e` for a local listen server only.
HelloPlugin adds `ds_hello "Dota server"`
and a string convar, `ds_greeting`. See the [console API](docs/PLUGINS.md#console-api)
for caller restrictions, cleanup and engine limitations.

## Hosting and ABI 9

The plugin resolves files beside its own DLL. nethost locates the installed
hostfxr, which selects a compatible runtime using the runtime configuration.
The plugin pins hostfxr so its runtime state survives Metamod unload.
Closing the host context leaves .NET running for the process lifetime.
Reload reuses the runtime and calls Initialize again. **Restart the game
before replacing framework DLLs.** Plugin DLLs can be replaced live.

### Managed services

Plugins reference only DotaSharp.API (net10.0). Use matching ABI 9 artifacts
for [server lifecycle and timers](docs/PLUGINS.md#server-lifecycle-and-timers)
and [entity access](docs/PLUGINS.md#entity-references-and-enumeration).
Core implements
`IFramework` for one load session. `Version` matches the native version including
the commit. `IsMainThread` checks the Windows thread that loaded the plugin.
Both are safe to query from workers while active. `Logger` supplies an
`ILogger` with synchronous `Info(string)`, `Warning(string)` and `Error(string)`.
Logging on a worker throws InvalidOperationException. After plugin unload or host shutdown the
thread check returns false. Entity operations return false or null. Logger
calls throw ObjectDisposedException.

### Native contract

Windows x64, sequential layout, unsigned 32-bit integers and 64-bit pointers.
Initialize borrows a table with the following fields in order.

| Offset | Field | Requirement |
| --- | --- | --- |
| 0 | ABI version | Exactly 9 |
| 4 | Byte size | At least 64, trailing fields ignored |
| 8 | Log callback | Non-null void function taking a UTF-8 C string |
| 16 | Framework version pointer | Non-null UTF-8 bytes copied during Initialize |
| 24 | Version byte count | 1 through 128 |
| 28 | Main thread ID | Windows thread ID at Metamod load |
| 32 | Console function pointer | Required for console access |
| 40 | Entity query function pointer | Required even when entity gamedata is unavailable |
| 48 | Health read function pointer | Required even when schema gamedata is unavailable |
| 56 | Wearable read function pointer | Required even when wearable gamedata is unavailable |

`ReadWearables(token, rows, capacity, reason, bytes)` borrows a 40-byte
hero token, storage for 64 rows and a 128-byte UTF-8 error buffer. Pass
64 and 128 as signed int32 lengths. A row is four uint32 values (handle,
owner handle, definition, raw override style) and a 256-byte terminated
designer name. The signed result is the number of copies or -1 on failure.
See the [read-only Axe check](docs/PLUGINS.md#hero-wearables).

`ReadHealth(token, out)` borrows a pointer to a 40-byte identity token
and storage for one signed int32. Only return code 1 publishes a value.
Zero means unavailable and -1 retires the reference. See the
[health API and checks](docs/PLUGINS.md#milestone-10-slice-3-checks).

`QueryEntities(first, count, expected, rows)` takes two signed 32-bit
integers, a nullable pointer to a 40-byte identity token and caller storage
for `count` rows of 296 bytes each. A non-null token requires count 1.
The signed result is the number of copies or -1 on failure. See the
[slice 2 contract](docs/ENTITIES.md#slice-2--durable-references-and-enumeration).

`Console(op, name, help, value, dispatch)` takes an int32, three UTF-8 C
strings and a Core function pointer. Operations 0 through 4 register a
command, bool, int32, float32 or string. Operations 5 through 7 remove,
read or write. The borrowed UTF-8 result is copied immediately. Reads return
the value, other operations return empty on success or an error message.
Null means failure. `dispatch(name, slot, count, argv)` returns void and
borrows a UTF-8 name, two int32s and an array of UTF-8 pointers. Changes
pass old and new values in that order. Only Core owns managed delegates.

Callers supply readable storage including at least the 8-byte header.
An incompatible layout or signature requires a version bump. Initialize,
Ping, Plugins, Shutdown and the log callback run synchronously on the game main
thread. Lifecycle calls are serialized. Core retains the native callbacks
until Shutdown and disables access before unload. The native side drops its managed
entry points after successful Shutdown. No call transfers ownership.

Plugins accepts up to 4096 UTF-8 bytes using the same borrowed pointer and length as Ping. It reports command errors through the console.

Ping borrows a byte pointer and uint32 length for the call. A zero length
allows null and yields `pong`. Above 4096 bytes Core warns without decoding.
Native scanning stops at 4097 bytes. Log messages are NUL-terminated UTF-8,
pinned only during each callback and split at character boundaries into
at most 511 bytes per write. Embedded NULs become question marks.

Signed 32-bit entry point results are 0 for success, 1 for invalid ABI or
arguments, 2 for a managed exception, 3 for invalid lifecycle state and
4 for the wrong thread. Managed failures log the exception type, message
and stack trace through the callback. Native callbacks must never throw.
Only a fresh Initialize can reactivate services after Shutdown.

The managed entry points include
`int ServerEvent(int kind, double delta, const char* map)`. It runs on the
game thread. Kind 0 advances simulation by delta seconds, 1 starts a map
with a borrowed UTF-8 name and 2 ends the map. Unused arguments are zero.

Run `dotnet run --project tests/Managed -c Release` on Windows for contract
tests. CI also runs a native host against a copy of the packaged binaries.

## Smoke test

1. Launch with `-insecure`, start a local server and check `meta list`.
2. Expect the native commit banner and one managed line reporting .NET 10.x.
   Check `ds_version` against the workflow commit and `ds_dotnet` for active status.
   Use `ds_gamedata` to inspect [game data](docs/GAMEDATA.md) resolution
   and `ds_clock` to check simulation progress.
3. Try `ds_ping`, `ds_ping hello world`, non-ASCII text and a long argument.
   Expect one pong response per call, possibly split across lines. The game
   console may limit input before it reaches DotaSharp.
4. Run `meta unload dotasharp`. All built-in commands should disappear. Run
   `meta load addons/dotasharp/bin/win64/dotasharp` and repeat steps 2 and 3.
5. With the game stopped, temporarily rename the runtimeconfig file. Relaunch
   and check that `ds_dotnet` reports the missing file and `ds_version` works.
   Restore the file and restart. Repeat on a machine without .NET 10 x64
   to check the runtime diagnostic.
6. Follow the [plugin smoke test](docs/PLUGINS.md#in-game-verification).

## Attribution

The native code adapts AlliedModders' public domain Source 2 sample.
The build scripts are modified versions of the sample build logic.
The following upstream notice applies to Metamod material. DotaSharp's own
license is pending.

```text
The software is Copyright (C) 2004-2008, Metamod:Source Development Team.

Metamod:Source is distributed under the "zLib/libpng" license, which is reproduced
below:

-----------------------------------------------------------------------------

This software is provided "as-is", without any express or implied warranty.
In no event will the authors be held liable for any damages arising from
the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software in
   a product, an acknowledgment in the product documentation would be
   appreciated but is not required.

2. Altered source versions must be plainly marked as such, and must not
   be misrepresented as being the original software.

3. This notice may not be removed or altered from any source distribution.

-----------------------------------------------------------------------------

The zLib/libpng license has been approved by the "Open Source Initiative"
organization.
```

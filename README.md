# DotaSharp

DotaSharp is a server-side C# framework in development for Dota 2 on Windows x64.
Milestone 2 starts .NET 10 and calls DotaSharp.Core. Game hooks and user
plugin loading are outside this milestone. See the [roadmap](docs/ROADMAP.md).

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
addons/dotasharp/bin/win64/nethost.dll
addons/dotasharp/bin/win64/DotaSharp.Core.dll
addons/dotasharp/bin/win64/DotaSharp.Core.deps.json
addons/dotasharp/bin/win64/DotaSharp.Core.runtimeconfig.json
```

## Hosting and ABI 1

The plugin resolves files beside its own DLL. nethost locates the installed
hostfxr, which selects a compatible runtime using the runtime configuration.
The plugin pins hostfxr so its runtime state survives Metamod unload.
Closing the host context leaves .NET running for the process lifetime.
Reload reuses the runtime and calls Initialize again. **Restart the game
before replacing managed DLLs.**

All calls use the Windows x64 calling convention on the server thread during
Metamod load or unload. Initialize receives a borrowed pointer to a 16-byte
sequential structure containing uint32 version (1), uint32 size in bytes
(at least 16), and a void log(const char*) function pointer. The caller owns
the table. The callback borrows a NUL-terminated UTF-8 message pinned by
managed code only during the call. Neither side retains borrowed pointers.
Shutdown takes no arguments. Both entry points return signed 32-bit status
codes (0 success, 1 invalid ABI, 2 managed exception). Exceptions must stay
on their originating side. Initialization errors leave native commands available.

## Smoke test

1. Launch with `-insecure`, start a local server and check `meta list`.
2. Expect the native commit banner and one managed line reporting .NET 10.x.
   Check `ds_version` against the workflow commit and `ds_dotnet` for active status.
3. Run `meta unload dotasharp`. Both commands should disappear. Run
   `meta load addons/dotasharp/bin/win64/dotasharp` and repeat step 2.
4. With the game stopped, temporarily rename the runtimeconfig file. Relaunch
   and check that `ds_dotnet` reports the missing file and `ds_version` works.
   Restore the file and restart. Repeat on a machine without .NET 10 x64
   to check the runtime diagnostic.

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

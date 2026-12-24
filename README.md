# DotaSharp

DotaSharp is a server-side C# plugin framework in development for Dota 2.
Milestone 1 is a Windows x64 native Metamod plugin with one console command.
It installs no game hooks and does not start .NET. See the [roadmap](docs/ROADMAP.md).

## Build and install

Push to main or run **Build DotaSharp** manually in GitHub Actions.
The workflow builds against the Dota SDK and the
[Metamod fork](https://github.com/devxlight/metamod-source/tree/dota2-fix).
Download `dotasharp-win64` and extract it into `game/dota/` with the game stopped.
Merge the addons folders so these paths exist alongside the installed Metamod 2.0 fork.

```text
game/dota/addons/dotasharp/bin/win64/dotasharp.dll
game/dota/addons/metamod/dotasharp.vdf
```

## Smoke test

1. Launch with `-insecure` and start a local server. Confirm `meta version` works.
2. Run `meta list`. Look for `dotasharp` and a startup line like
   `[DotaSharp] loaded 0.1.0 (git 0123456789ab)`. Compare the hash with the workflow commit.
3. Run `ds_version` in the server console. Expect the same line once.
4. Run `meta unload dotasharp`. Verify the plugin disappears from `meta list`
   and `ds_version` no longer prints the banner.
5. Restart the server and repeat the command to check automatic loading.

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

# Dota game data v1

Timers and game events share build selection. Each validates its own records.

## Format

Ship [dota.gamedata](../gamedata/dota.gamedata) beside dotasharp.dll. Read
it on each framework load. Use ASCII, one whitespace-separated record per
line, with a 64 KiB file limit. Empty lines and whole lines starting with
`#` are ignored. Numbers are unsigned 32-bit hex with a `0x` prefix.
Each profile supports up to 40 entries. Names are case-sensitive and use
1–48 ASCII letters, digits or underscores. Use only reviewed game data
from the framework package. The build checks do not authenticate files.

- Start with `dotasharp 1`. Each `build PLATFORM engine2.dll STAMP SIZE server.dll STAMP SIZE`
  begins a profile ending at the next build or EOF. STAMP and SIZE are
  PE TimeDateStamp and SizeOfImage. Require exactly one matching win64 profile.
- `frame_rva VALUE` names the server function. `frame_slot VALUE` is a
  zero-based vtable index. The other timer records use
  `NAME VALUE OPERAND_OFFSET`. The last number locates a wildcard operand
  within a required server signature. After a unique match, independently
  compare the operand to VALUE. In `SetGlobals`, `default_rva` identifies
  the placeholder. In `GlobalsAccess`, `globals_rva` identifies the pointer
  cell. Both use a signed RIP displacement relative to the end of its four
  bytes. In `GlobalsAccess`, `curtime`, `tickcount` and `interval` identify
  aligned, nonnegative disp8 fields (float, int32, float).
- `signature NAME MODULE BYTE ...` uses a unique identifier and a named
  module from the build key. Each byte is two hex digits or `??`.
  Require at least one fixed byte, at most 128 bytes and exactly one
  match wholly inside the loaded module's executable `.text` section.
  The required `GameFrame` signature must resolve to server.dll + frame_rva.
  Additional signatures are independent diagnostic entries in this slice.

- The four `event_` records form a separate group. `event_site` holds
  the instruction RVA and two operand offsets. `event_signature` contains
  the module and pattern. `event_layout` and `event_methods` list RVAs
  in the order shown in the profile. Recheck the [event ABI](EVENTS.md)
  before adding a build. Use `ds_events` for this group's diagnostics.

## Safety and diagnostics

Check section bounds and permissions, the vtable cell, data addresses and
non-overlapping fields before attaching. Preserve the verified KHook
trampoline across Meta reloads only for the same table, slot and original.
Keep bounded process reads, placeholder rejection and simulation checks.
Reject malformed, missing or duplicate data. Log a reason once at load for
each affected feature. Other commands, plugins and map events stay active.
`ds_gamedata` lists the selected modules, entries, addresses and status.
Field addresses depend on the live globals pointer and may be unavailable
between maps. Never use data from another profile or the previous load.

## After a Dota update

1. Inspect both installed x64 PE files offline. Record their hashes, build
   keys and section ranges. Distinguish the game's server.dll from the loader.
2. Follow the engine's server interface calls and the server's RTTI vtable.
   Confirm the GameFrame label, three boolean arguments and unused return
   value at both ends. Derive the slot and function RVA independently.
   Choose a stable prologue pattern, wildcard relocation-sensitive bytes,
   and count matches across the entire code section.
3. Trace SetGlobals and GameFrame references to the same pointer cell.
   Identify the null-input placeholder. Check the engine's tick-to-time
   conversion against the server's time-to-tick conversion to derive all
   three field offsets. See [the original evidence](HANDOFF.md#server-globals-evidence).
4. Add a profile only after all checks agree. Run the native tests and
   package checks. On local listen and dedicated servers compare
   `ds_gamedata` and `ds_clock`, run the [timer and reload checks](PLUGINS.md#milestone-7-checks)
   and record the results. Leave unsupported builds disabled.

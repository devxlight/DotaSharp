# Dota game data v1

Timers, events, late-load map names, entities, schema and wearables share build selection.
Each validates its own records.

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

## Optional late-load map name

`map_name OFFSET GETTER_RVA OPERAND_OFFSET engine2.dll BYTE ...` is a
separate record in the selected profile. The resolver requires a unique
engine code match at GETTER_RVA. OPERAND_OFFSET must point to a wildcard
disp8 in `mov rax,[rax+disp8]`. The actual displacement must equal the
positive pointer-aligned OFFSET. The getter is evidence only. See the
[build 7052 trace](HANDOFF.md#late-load-map-name) before porting it.

On a missed level init, read the pointer at live globals + OFFSET and
copy at most 255 bytes plus the terminator. Reject failed reads, empty or
unterminated names, malformed UTF-8, ASCII controls, double quotes and
leading spaces. Preserve case, paths and extensions. Missing, duplicate
or invalid map records leave timers and event registration independent.
`ds_clock` shows the resolver status and the source of the cached name.

## Read-only entity group

The eight `entity_` records are selected independently on each Meta load.
The common file and matching PE profile are still required. Missing,
duplicate, extra, malformed or mismatched entity records disable only
participant snapshots, manual lookup, references and enumeration.
Slice 2 reuses the same layout and adds no profile records. Raw events, timers and late
map names retain their own validation. Check `ds_entities` for the result.

| Record | Order or check |
| --- | --- |
| `entity_root` | Server RVAs for consumer, owner and published list cells, primary vtable, MSVC locator and lookup helper. Require distinct aligned writable cells, read-only table and locator, CGameEntitySystem RTTI and executable helper. |
| `entity_layout` | List offset, chunk shift, index mask, identity stride, instance offset, handle offset, instance backlink, designer pointer, flags and reject mask. The compiled reader accepts only its reviewed layout. |
| `entity_victim`, `entity_attacker` | Distinct unique call sites. Signed displacements at +3 and +10 must resolve to the same configured consumer cell and helper. |
| `entity_init` | Displacements at +18 and +25 identify the owner and consumer cells. |
| `entity_publish` | Check the list displacement and the published list cell via the operand at +24. |
| `entity_helper` | Require the unique helper body at its configured RVA and check list, shift, stride and handle operands. Never invoke the helper. |
| `entity_name` | Confirm the instance backlink and designer pointer loads. |

Operand positions above are decimal byte offsets. Each signature uses
`server.dll` and the existing hex byte and wildcard syntax. A successful
resolution does not establish that the current list is live. Each lookup
checks the three root cells and the object's vtable twice. Review the
[7052 evidence](ENTITIES.md#server-evidence) before porting. Recheck
the lifecycle flags, full handle and descriptor offsets separately even
if the signatures survive an update.

## Runtime schema group

The three `schema_` records belong to the 7052 win64 profile. Only
schema commands and the typed health read need this group. Missing,
extra, duplicate or malformed records fail that group independently.
The live checks run on demand, so a late module or an unready scope can
recover on a later request. Check `ds_schema` for the reason.

| Record | Values in order |
| --- | --- |
| `schema_module` | schemasystem.dll PE stamp, image size, CreateInterface RVA, singleton, system table, global scope, scope table and builtin table RVAs |
| `schema_methods` | Target RVAs for system slots 11, 13, 26, scope slots 2, 24, 25 and builtin slot 3 |
| `schema_binding` | Server interface cell RVA, CBaseEntity class descriptor RVA, dynamic binding slot, primary-binding copy helper RVA and CBaseEntity RTTI base descriptor RVA |

Gameplay field offsets come from the bound schema. The compiled reader
restricts metadata layouts, instruction forms and type IDs to the
[reviewed binary contracts](ENTITIES.md#instance-binding-on-7052).
Review all three records and repeat the two local checklists when porting.

## Read-only hero wearables

The optional `wearable_*` records form an independent group. Both are
required by `ds_wearables` in addition to working entities and schema.

- `wearable_types DECLARED HANDLE COLLECTION DECLARED_SIZE ATOMIC_SIZE`
  gives three schemasystem.dll vtable RVAs and two slot 3 target RVAs.
  The handle and collection tables must share the atomic size method.
- `wearable_vector MANIPULATOR GROW` gives two server.dll code RVAs.
  Verify the live collection callback, count and element access, the
  dispatch table and the call path to the capacity check by reading code.
  Never invoke a vector operation.

The reader checks the [7052 type and layout evidence](COSMETICS.md#wearable-reader-on-7052)
on demand. All gameplay offsets come from the live schema. A missing,
duplicate, mismatched or unreadable wearable record or target makes the
probe unavailable with a reason. Health, entity queries, events, map
name and timers remain independent. Recheck both modules after an update.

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

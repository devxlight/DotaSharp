# Milestone 10 — entities and schema

Slices 1 and 2 passed local listen and dedicated checks on ABI 6 and 7.
Live slot reuse remains pending. Slice 3 on ABI 8 passed schema checks
in both local modes on 7052. Independent dedicated health comparison
remains pending. ABI 9 adds a [read-only wearable probe](COSMETICS.md#wearable-reader-on-7052).
Slice 4 remains design only.
The first slice answers one question during
`entity_killed`. Which designer class, if any, currently occupies each
reported index? Return a copied answer or an explicit absence. Keep the
original event and its nullable indices even if every lookup fails.

## Evidence boundary

Offline inspection of installed Windows x64 build 7052, AlliedModders
`s2sdk` dota `8dcbf239` and Metamod dota2-fix `3055ec5`. Numbers prefixed
with 0x are hexadecimal. Code and data locations are module-relative,
slots are zero-based decimal. The observations below concern instruction
semantics, PE data and SDK agreement. C++ names, const qualification,
ownership and lifetime cannot all be recovered from machine code.
Everything under proposed behavior and live checks awaits testing.

Use the [existing server module identification](GAMEDATA.md) via
`GetServerFactory(false)`, Source2Server001 and its vtable owner. In
the fork's `core/metamod.cpp` this selects `gamedll_info.factory`.
The fork's core provides no entity or schema accessor I could verify.
Its cached globals have the [known ABI problem](HANDOFF.md#metamod-call).
The game server exports CreateInterface and InstallSchemaBindings but
no named entity lookup export. The SDK's `IGameResourceService` declares
a manifest builder setter. Neither that declaration nor the presence of
`GameResourceServiceServerV001` establishes a live entity-system offset.
Avoid that cast. Use the actual server event consumer below.

## Slice 1 — read-only kill participants

### Server evidence

All RVAs here belong to the game's server.dll.

1. At 0x22AB270 initialization allocates 0x2120 bytes and calls
   0x225A1C0. At 0x225A1E7 the constructor installs vtable 0x4986FA0
   (MSVC locator 0x51F6DB8, primary CGameEntitySystem). The reference at
   0x22AB2C9 names `server_entities`. The call to 0x3285BD0 stores RCX
   at 0x63AA680. At 0x22AB2D8 the caller loads that cell and stores the
   pointer at 0x60B5788. These are pointer cells, not inline objects.
2. The consumer at 0x4ECBDD references `entity_killed`. At 0x4ECC27
   and 0x4ECC7E it uses `entindex_killed` and `entindex_attacker` with
   event slot 7, a key by reference and default -1. This agrees with
   [GetInt](EVENTS.md). At 0x4ECC46 and 0x4ECC9D it loads RCX from
   0x60B5788, moves the returned integer from EAX to EDX and calls
   0x228E6B0. The inferred Win64 contract is
   `CEntityInstance *(CGameEntitySystem *self, int32_t index)`, returning
   a pointer or zero in RAX. The code establishes register usage, not
   whether the source spelled the integer as CEntityIndex.
3. That helper takes the list at self+0x10, rejects unsigned indices
   above 0x7FFE, shifts by 9, bounds the chunk number at 63, checks
   the chunk pointer and multiplies the low nine bits by 0x70. It
   compares the low 15 bits of the dword at identity+0x10 with the
   input and returns the first pointer in the record. The independent
   walk at 0x537930 starts at 0x63AA680 and uses the same geometry.
   This matches `entity2/entitysystem.cpp`, `concreteentitylist.h`
   and the inline instance accessor. There is no virtual lookup slot
   to infer from those nonvirtual SDK helpers.
4. In 0x3281EC0, 0x3281F3F forms self+0x10 and 0x3281F54 publishes
   that list or null at 0x5C1B720. At 0x224744D a handle lookup
   uses this list, rejects -1 and -2, selects the chunk and compares
   the **entire** stored dword at +0x10. The split at 0x327AA1A
   shifts right 15, consistent with the SDK's 15 index and 17 serial
   bits in `entityhandle.h`. Never use the lossy network encoding as
   the lifetime token.
5. The CEntityInstance schema descriptor at 0x59FDB90 lists
   `m_pEntity` at +0x10. CEntityIdentity at 0x59FDF50 has size 0x70,
   with `m_name` at +0x18, `m_designerName` at +0x20 and flags at
   +0x30. At 0x22EA648 code follows [instance+0x10], reads the
   pointer at +0x20, substitutes a fallback for null and separately
   reads +0x18 for `ent_reveal_in_hammer`. This agrees with the SDK
   inline `const char *GetClassname() const` and CUtlSymbolLarge::String.
   The designer name, target name, C++ schema class and localized unit
   name are different concepts.

### Lifecycle flags on 7052

The following server.dll instructions support the SDK interpretation of
three bits in the identity flags at +0x30.

- At 0x327C719 the construction path sets 0x400 before building the
  instance and writing the instance and its backlink. It clears that
  bit at 0x327C8BC and 0x327C95A. The caller around 0x327AB3B branches
  on success before adding the instance to the database.
- At 0x32865F7 the removal path tests bit 9 and sets it before adding
  the identity to the queue at system+0xC40 (storage +0xC48).
  The bulk path at 0x3286458 does the same. This supports 0x200 as
  marked for deletion.
- At 0x327E79B the queue drain sets 0x10 before removal callbacks.
  Later it clears the instance and returns the identity to the list.
  The release path at 0x328133D invalidates the low index bits and
  the block at 0x32813EB clears flags and the designer pointer and
  advances the serial by adding 0x8000 while preserving the low bits.

The SDK's bit 0 invalid-handle adjustment could not be established from
these paths. Reject this bit too. Never subtract from the observed serial.
The combined reject mask is 0x611. The live frequency of these flags
during kills remains unknown.

### Lookup and lifetime

Use bounded reads of the validated layout. The internal helper is a
cross-check only. Avoid invoking unexported code or retaining engine
pointers. On the main thread, before invoking the first managed handler,
resolve the two nullable indices independently.

1. Permit 0 through 32766, including world index zero. Reject missing,
   negative and out-of-range values before masking. Read the two system
   cells afresh. Require non-null, equal pointers, expected vtable and
   RTTI, and agreement with the published list while active. A mismatch
   yields unavailable. Check every add and multiply for overflow, pointer
   alignment and read success. Heap objects need readable memory, not
   membership in the DLL image.
2. Read `chunk = *(system + listOffset + 8 * (index >> shift))`,
   then `identity = chunk + stride * (index & chunkMask)`. Reject null
   chunks, null instances, mismatched low bits, sentinel handles and a
   missing or mismatched instance-to-identity backlink.
3. Reject the lifecycle flags above. An unresolved victim during
   destruction is preferable to a wrong name.
4. Copy a bounded, terminated, nonempty UTF-8 designer string. Reject
   malformed text and controls. Re-read the root, chunk, full handle,
   flags, instance, backlink and name pointer before publishing. Drop
   an unstable result without retrying against a replacement occupant.
   Only use this during a synchronous main-thread callback. Reads do not
   pin engine objects or establish thread safety.
5. A bare index has no serial. Reuse **before** the first sample cannot
   be detected from this event alone. Describe the occupant at observation
   time. If that distinction matters, require an independently captured
   handle at the source. Never defer the first lookup to a timer.

ABI 6 keeps the EntityKilled constructor and indices and adds
nullable, immutable `Victim` and `Attacker` snapshots of
type `EntitySnapshot` containing `Index` and `DesignerClassName`. One
event occurrence still produces one notification. A retained snapshot
describes the past. No native address, writable span or arbitrary field
selector crosses the boundary. Copy before plugin code and expire
plugin-owned subscriptions as today. Version the changed native bridge
and test both mismatch directions.

### Acceptance gates

- Fake memory tests should cover indices -1, 0, 511, 512, 32766 and
  32767, missing chunks, invalid text, failed reads, bad backlinks,
  teardown flags and replacement between reads. Test either side absent
  and both sides absent with exactly one managed callback.
- On local listen and dedicated servers, compare a controlled hero or
  bot killing a known creep with independent server inspection of both
  entities. Check world damage, summons and a disappearing victim.
  Record index, handle, flags, name and reason for each miss in a bounded
  diagnostic. Confirm that the three cell relationships hold after late
  load and map change. Verify the raw event counts still match. If the
  attacker's identity is a summon, do not silently substitute its owner.

## Slice 2 — durable references and enumeration

`IFramework.Entities` returns a service for one plugin scope. An opaque
`EntityRef` contains that scope's identity marker and a copied token.
Neither holds plugin callbacks or engine pointers. The scope must still
be active and the caller on the game thread. A replacement plugin cannot
use a saved reference. A failed revalidation retires the reference.

The ABI 7 query callback copies a token and a 256-byte UTF-8 name buffer
per result. The token contains four unsigned 64-bit values (session, map
generation, slot revision, issue time in milliseconds), the full 32-bit
handle and four bytes of padding. A capture requires both slice 1 samples
to agree. A read repeats those checks and compares all token fields.

- The pinned DLL advances a process-local session number on each load.
  During Meta unload the bridge rejects requests before managed shutdown.
  A new session can use the live root on late load even without GameFrame.
- Level shutdown blocks reads before MapEnded. Each map start advances
  the generation, including a repeated map name and a synthetic late
  start. Root loss or replacement also advances it. The root address is
  only compared for identity. Each lookup reads the cells again. Active
  frames also check the root when the hook is available.
- A fixed slot table tracks the last accepted full handle and a revision.
  An observed change, failed lookup or disappearance breaks continuity
  even if a later occupant has identical bits. The event and diagnostic
  lookup paths share this tracking. Generation counters fail closed on
  exhaustion. The token expires after five minutes of Windows uptime
  (`GetTickCount64`), independent of simulation and never extended by reads.
  A full unobserved 17-bit wrap within five minutes can still alias.
  Replacement at an identical system address without an observed gap or
  level callback is also indistinguishable.
- Enumeration visits up to 64 consecutive indices in ascending order
  through the validated chunk layout. Skip failed slots and discard a
  batch if the root changes. Filtering applies to that page alone. The
  continuation is an index, so later pages can reflect a different world.
  Restart at zero on map change. No linked-list traversal or schema calls.

Fake memory and managed tests exercise these boundaries. Follow the
[live checks](PLUGINS.md#milestone-10-slice-2-checks) to compare an
independent listing, observe a real reused index and check reloads.

## Slice 3 — runtime schema and one typed read

### Binary evidence

The installed schemasystem.dll has PE stamp 0x6B1050DB, image size
0x74000 and SHA-256
`29E48F57DB6E99D5826BCFDD810EC859DEA604A575D36A184D8CB33CC260BF02`.
The following RVAs are in that DLL unless labeled server.

| SDK contract | Installed evidence |
| --- | --- |
| CreateInterface, `SchemaSystem_001` | Export 0x33190 walks registrations. At 0x1070 the registration pairs that name with 0x9570, which returns 0x6A920. Initialization at 0x95A0 installs the CSchemaSystem table 0x52E98. |
| ISchemaSystem slot 13, `CSchemaSystemTypeScope *FindTypeScopeForModule(const char *, const char **)` | 0xCF70 uses RDX for the name and R8 for optional binding output. A miss can call global scope slot 11. Server 0x6DFB1A uses +0x68 with R8 zero and the result of server 0x25E1B50, the literal `server.dll`. Slot 12 is a different method. |
| ISchemaSystemTypeScope slot 2, `SchemaMetaInfoHandle_t<CSchemaClassInfo> FindDeclaredClass(const char *)` | Table 0x52FF0, target 0x11EC0. RCX is scope, RDX points to caller-owned result storage, R8 is the name. The method calls slot 25, writes pointer or null and returns the storage address in RAX. The same server caller supplies `CTakeDamageInfo` and reads the result through RAX. Use the SDK wrapper with its MSVC hidden return argument. |
| CSchemaType builtin slot 3, `bool GetSizeAndAlignment(int &, uint8 &)` | Builtin table 0x532C0, target 0x8D30 loads size byte +0x24 and forwards output pointers to 0x27490, which writes a dword and a byte. This evidence is limited to builtins. |

The SDK's `schemalib/schemaclassinfo_data.h` agrees with the observed
server descriptors. At server 0x5745840 CBaseEntity has a name pointer
at +0x08, size 0x498 at +0x20, 85 fields at +0x24, one base at +0x29,
fields at +0x30 and bases at +0x38. Its first base record points at
CEntityInstance with zero adjustment. At schemasystem 0x2700B the code
reads the 16-bit count at +0x24 and indexes +0x30 with a five-bit shift.
The loop at 0x25851 also advances 0x20 per field and inspects metadata
count at field+0x14. Server field 0x574AE10 names `m_iHealth` at +0,
has an encoded type word at +8 and a 32-bit offset 0x2D0 at +0x10.
**Do not dereference the on-disk type word or ship 0x2D0 as a health
offset.** Binding must have finished. The live type and inheritance
graph have not been inspected.

### Instance binding on 7052

Rechecked server.dll SHA-256
`A56F3756D6D40DF8D4A46B805EFE6180D3C718FB3B794022E709EEAE6A55339C`
and the schema hash above. The SDK's `entity2/entityinstance.h` places
`SchemaMetaInfoHandle_t<CSchemaClassInfo> Schema_DynamicBinding()` at
slot 48 (+0x180). These server RVAs link three primary tables to their
own schema descriptors independently of the designer string.

| MSVC RTTI class | Table | Locator | Slot 48 target | Descriptor |
| --- | --- | --- | --- | --- |
| CDOTA_BaseNPC_Creep_Lane | 0x4E2AA68 | 0x5265D88 | 0x2DD6450 | 0x59E3AA0 |
| CDOTA_Unit_Hero_Axe | 0x3D8B060 | 0x5098BF0 | 0x144A300 | 0x57F0D50 |
| CDOTA_BaseNPC | 0x4E26398 | 0x5265430 | 0x2DD6350 | 0x59E3510 |

Each 33-byte target saves caller result storage from RDX, loads the
descriptor into RDX with a RIP-relative LEA at +9, passes the storage
as RCX and calls 0x35993A0 at +19. That helper copies [RDX] to [RCX].
The target returns the storage address in RAX. The reader checks and
decodes the code bytes without executing the entity method. Other
forms fail closed. For example, CBaseEntity's own 0x2387670 uses an
extra call and an indirect load.

The lane creep and Axe RTTI arrays at 0x5265DD0 and 0x5098C30 both
include CBaseEntity descriptor 0x4FB2828 with displacement zero and
virtual base pointer displacement -1. Their schema chains pass through
CDOTA_BaseNPC_Additive, CDOTA_BaseNPC, NextBotCombatCharacter,
CBaseCombatCharacter, CBaseAnimatingOverlay, CBaseAnimatingActivity,
CBaseModelEntity and CBaseEntity to CEntityInstance. The adjustments
are zero and only CBaseEntity declares `m_iHealth`. Server debug output
at 0x5B3691 calls 0x23770D0, which reads EAX from [RCX+0x2D0]. The
caller passes that value to `Health: %d`. This corroborates the field
in the offline descriptor. No gameplay offset is shipped.

Additional schemasystem.dll checks on 7052 follow.

- System slot 11 at 0xCF60 returns global scope 0x672E0. Slot 26 at
  0x9560 reads the readiness byte at +0x189. At 0xD0DF the global
  and module name feed the constructor at 0xD550, which installs table
  0x52FF0, copies the name to +8 at 0xD9D1 and stores global at +0x108.
  Scope slot 25 at 0xBFA0 forwards to slot 24 at 0xC080. Its miss path
  can search the global scope. Both tables and targets are checked.
- Registration stores the chosen scope at class+0x50 at 0x25B4B and
  the result of scope slot 0 as the primary binding at +0 at 0x25BB2.
  The base loop at 0xBBE2 uses count +0x29, pointer +0x38 and 16-byte
  records. 0x25810 updates each base's class pointer at +8.
- The constructor at 0xD57E initializes 14 builtin objects at +0x118
  with stride 0x28 and table 0x532C0. 0x8D5A checks category 0 and
  atomic category 5. 0xDF45 forwards local builtin requests to global.
  At 0xE0AA the int32 entry receives name `int32`, owner global, ID 7
  at +0x20 and size 4 at +0x24. The adjacent uint32 entry has ID 8.
  Use the observed offsets for these members. The SDK declarations
  alone do not account for the padding before the ID.

### Runtime checks

Obtain CreateInterface from the already loaded, fingerprinted schema
module. Require the exact interface, expected table and targets. Compare
with the server's schema interface cell (server 0x6426E60, referenced
by the consumer above). Request `server.dll` with null binding output.
Reject a global fallback for server-only classes, nulls and mismatched
module or class names. Probe one known class and one nonexistent class.
Check the live scope identity and module spelling before depending on it.

Resolve fields by declaring class and exact name. Bound counts, lengths,
class sizes and base depth. Traverse verified base records with cycle
detection and checked offset accumulation. Initially accept only a
single unambiguous inheritance chain. Validate the runtime type object,
builtin identity, signedness, size, alignment and field extent inside
both declaring and concrete classes. Reject unsupported pointers,
containers, bitfields and nested paths. Cache validated descriptions by
module build, scope, class and generation. Clear them on teardown.

Require the exact server descriptor, self-primary binding, matching
scope lookup and class name. Only a terminal CEntityInstance base may
use global scope. Limit walks to 32 classes, 2048 fields per class,
8192 fields total, 1 MiB per class and 127-byte identifiers. Diagnostics
support int32, uint32, float32 and bool. Health additionally requires
the primary RTTI base above, zero base adjustments and signed int32.
The single-entry cache stores a verified field location for the module
pair, scope, concrete class, session and map generation. Recheck the chain,
field and type on hits. Revalidate the entity token, instance and table
around the read. Runtime scope spelling, binding availability, actual
health and recovery across reloads need [live tests](PLUGINS.md#milestone-10-slice-3-checks).

## Slice 4 — one reversible networked change

**No write is approved by this evidence alone.** In SDK
`entity2/entityinstance.h`, counting the destructor at slot 5 puts
`void NetworkStateChanged(const NetworkStateChangedData &)` at slot
29 (+0xE8). Server CBaseEntity table 0x49A9888 and CDOTA_BaseNPC table
0x4E26398 both point there to 0x510DE0. It tests a dword at [RDX],
uses RCX as the entity and on the partial path forwards entity and
descriptor to a helper with the subobject at this+0x38. At 0x511150
the caller adjusts a member address by -0x3E0, builds a stack descriptor
with partial flag 1 and one local offset 0x3E0, passes its address in
RDX and calls [vtable+0xE8] at 0x511220. The 7052 CBaseEntity fields
identify that offset as `m_fEffects`. This supports the call shape.
It does not establish a safe setter, complete descriptor ABI, notification
ordering, recipient eligibility or replication.

Prefer a verified engine setter that handles invariants and dirty marking.
Trace a specific setter and compare its descriptor construction, path,
array index, write order and side effects before allowing it. For a
supported direct scalar only, reproduce that exact sequence using the
SDK descriptor and the runtime field offset. Mark the owning entity's
network field once. Never double-notify a setter that already does it.
Embedded offsets, chained objects and network arrays need separate path
handling and remain excluded. Dirty marking allows the server serializer
to include a change in a later eligible client snapshot. It cannot force
transmission through visibility or recipient filters.

Candidate experiment only: toggle one reversible visual effect on an
owned disposable test prop, after verifying the field is networked and
the setter supports it. Keep writes off by default. Allowlist the exact
class, field, type and operation, check authority and handle again, skip
unchanged values and restore the original state on the same live handle.
Expose a semantic operation rather than raw memory access. Verify server
readback, client-visible change and restoration on a receiving local test
client. Compare against a no-op and inspect the dirty path. A listen
server's own view alone cannot establish replication. If no independent
client is available, leave replication pending. Multiplayer remains blocked.

## Proposed gamedata and failure boundaries

The [shipped entity group](GAMEDATA.md#read-only-entity-group) implements
the first two slices. The table below describes the original design groups.
The shipped profile combines lookup and identity geometry in `entity_layout`
and uses six separate signatures. The [schema group](GAMEDATA.md#runtime-schema-group)
ships with slice 3. Network records remain proposals.
Require a separate schema PE pair only for schema work.

| Group | Proposed data and checks |
| --- | --- |
| `entity_root` | Both server cell RVAs, published list cell, concrete table and locator, initialization and event-consumer signatures. Corroborate RIP targets, section ownership, RTTI and equality when live. |
| `entity_lookup` | Helper RVA, lookup signature, list offset, shift, masks, bounds, stride, instance and handle offsets. Compare with decoded helper and full-handle walk on each supported build. |
| `entity_identity` | Backlink, designer symbol, flag offset and reviewed reject masks. Cross-check against compiled SDK layout, descriptor evidence and live schema when available. Slice 1 must work without the schema service. |
| `schema_*` | Module key, interface and scope tables, used slots and target RVAs, layout checks for metadata and supported builtin types. Keep gameplay field offsets out of gamedata. |
| `network_*` | Per-supported-class setter and notification targets, slot and descriptor checks. Missing evidence disables writes only. |

Two candidate server .text patterns each matched once offline. Both use
signed disp32 at +3 relative to match+7 and call rel32 at +10 relative
to match+14. Require agreement on the root cell and helper, then verify
the helper body. Never treat a match as proof of liveness.

```text
48 8B 0D ?? ?? ?? ?? 8B D0 E8 ?? ?? ?? ?? 49 8B 0E BA 0D 00 00 00
48 8B 0D ?? ?? ?? ?? 8B D0 E8 ?? ?? ?? ?? 49 8B 0E BA 0E 00 00 00
```

Resolve independently of GameFrame, globals, map name and event manager.
An event failure removes the kill trigger only. An entity failure leaves
raw events, timers and map names intact. Schema failures leave basic
snapshots available. All writes depend on valid references and schema.
Invalidate on module or map changes, retry readiness at activation and
late load, and expose per-group diagnostics with bounded reason counters.
Test missing, malformed, duplicate, ambiguous and mismatched records in
both directions with fake images. In game repeat one disabled group at
a time, checking event deltas, timers, map names and the remaining reads.
A bad common profile or unknown build must still fail closed.

## Porting to 7056

The user reports a GC request for 7056. Only 7052 was inspected. The
GC number alone cannot select a PE profile. These are review estimates
for one engineer assuming comparable binaries and an available offline
scanner. Low means roughly 5–15 minutes per record, medium 15–45 minutes
and high 45–120 minutes. Checks overlap. A changed ABI or lost anchor can
take longer. No 7056 address or compatibility is predicted.

| Shipped record | Estimate | Required comparison on 7056 |
| --- | --- | --- |
| `dotasharp 1` | Low | Keep the format if the parser contract still holds. |
| `build win64` | Low | Hash both modules and compare PE stamps, image sizes and sections. Add a separate exact profile if changed. |
| `frame_slot` | Medium | Recount the actual Source2Server001 table and verify the three-boolean GameFrame call and hook target. |
| `frame_rva` | Low | Recompute from the verified original table entry and compare with the unique hit. |
| `globals_rva` | Medium | Decode the live cell from GlobalsAccess and confirm the setter writes it. |
| `default_rva` | Medium | Trace the null-input substitution and check writable extent and separation from the live cell. |
| `curtime` | Medium | Follow float stores and tick conversion. Recheck the operand position. |
| `tickcount` | Medium | Follow integer stores and restoration. Recheck the operand position. |
| `interval` | Medium | Verify the float multiplier and divisor in both modules and its operand position. |
| `signature GameFrame` | Medium | Rescan the prologue (7052 hit 0x23D0330), rebuild if moved instructions break uniqueness. |
| `signature GlobalsAccess` | Medium | Recheck the full sequence and four operands (7052 hit 0x23D05A7). |
| `signature SetGlobals` | Medium | Recheck the setter and wildcard positions (7052 hit 0x23CFE60). |
| `event_layout` | High | Recover the singleton, global pointer, both vtables and RTTI independently. |
| `event_methods` | High | Reconfirm all seven RVAs, slots and argument/return shapes plus the listener dispatch slot. |
| `event_site` | Medium | Recompute site and both RIP operand positions, requiring the same object. |
| `event_signature` | Medium | Rescan the LoadEventsFromFile call site (7052 hit 0x22B57FE) and recheck instruction boundaries. |
| `map_name` | Medium | Rescan engine getter (7052 hit 0xA0CE0), recompute RVA and operand, check globals origin and both writers. |

If future entity records exist by the update, budget high effort per
entity, schema and network group. Recheck the new schema module, handle
packing and ownership even if the old patterns still match. Repeat native
and managed tests, packaging, both local server modes, map and Meta
reload, and one-group failure tests before claiming live support.

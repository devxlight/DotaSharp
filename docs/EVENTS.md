# Milestone 8 game events

Implemented for ABI 5. Live verification pending. All numbers below are hexadecimal RVAs or offsets unless
identified as decimal slots. Offline inspection of the installed Win64 PEs
matched the build 7052 fingerprints in `gamedata/dota.gamedata` (timestamp /
image size, server 6B2C2738 / 6CFC000, engine2 6B25CA1E / 972000).

## Finding the manager

The event resolver uses this server signature. Searching
the file bytes found one match in server.dll at 22B57FE and none in
engine2.dll. Neither contained the ASCII token `GAMEEVENTSMANAGER`.
That search cannot rule out a differently named factory.

```
48 8D 0D ?? ?? ?? ?? 49 8B 04 38 45 8B 44 38 08 48 85 C0 48 0F 45 D0 48 8B 05 ?? ?? ?? ?? FF 50 08
```

- At match M, LEA sets RCX to M+7+signed32(M+3) = 596BDA0,
  the object itself. MOV at 22B5815 reads its first word via
  M+1E+signed32(M+1A), also 596BDA0. The call through [RAX+8]
  takes a filename in RDX and a flag in R8D, consistent with LoadEventsFromFile.
- The relocated first word points to 4991518. Its preceding pointer
  identifies MSVC complete object locator 51F7F40, offset zero, type
  CGameEventManager, bases IGameEventManager2 and IBaseInterface.
  The file also contains a pointer to the object at 596AB00.
  Code at 224A916 loads that pointer and calls slot 5. At 21584E8
  it calls slot 7. These are independent checks on the singleton candidate.

The resolver takes the direct address. RTTI identifies the class but alone cannot
select a live instance. A LoadEventsFromFile detour could observe this
during initialization, possibly multiple times, and miss all calls after
a late Meta load. Direct resolution needs no prior callback.

The profile stores the signature, operand positions, object, pointer,
vtable and used method RVAs. On every Meta load check
both fingerprints, one executable-section match, instruction boundaries
and both signed targets with checked arithmetic. Require aligned readable
server data, pointer equality, expected read-only table and RTTI, and
matching executable server targets after ASLR. Recheck before use.
Disable events alone and log the failed check on mismatch. Never probe
unknown slots. Static initialization does not prove runtime readiness.

## ABI evidence

CI's dota2-fix checkout script selects alliedmodders/s2sdk branch dota.
Local HEAD and remote tip agreed at 8dcbf239 during inspection. Recheck
`public/igameevents.h` and `public/tier0/interface.h` when that branch
moves. Slots below are zero-based decimal including the MSVC destructor
at 0 (inherited for the manager).

- Manager table has 16 code entries. Load 1 (228D870), AddListener 3
  (2262F30), FindListener 4 (227CB90), RemoveListener 5 (2299DE0)
  agree with the SDK. Add uses listener, name and a byte flag, references
  the AddListener diagnostic at 2262FFB and can return -1. Keep its int
  result for diagnostics. Confirm registration with Find, whose loop
  compares listener addresses for a named descriptor.
- FireEvent 7 (227D820) dispatches via the sequence at 227D9BD,
  RCX = listener, RDX = event, call [vptr+8]. This supports
  IGameEventListener2::FireGameEvent at 1. The subsequent manager
  slot 10 call agrees with FreeEvent. Borrow only during the callback.
- CGameEvent table 4991400 has 34 code entries. GetName 1 (227FA90)
  selects inline or external string storage. The event dump code around
  226B590 calls GetInt 7 (227F950) with a 16-byte key by reference
  and zero default. Use SDK GameEventKeySymbol_t (CKV3MemberName).
  HasKey 31 (2281C60) tests lookup success while IsEmpty 5 (2289890)
  also examines the value tag. GetString 10 (2281230) copies the same
  key from RDX and forwards the pointer default in R8. At 226B740
  the dump path selects [vtable+50], passes a string default and uses
  the pointer result in a formatted message. GetInt selects +38,
  passes the default in R8D and uses EAX. HasKey reads the same
  16 bytes without a default and returns SETNE in AL. GetName needs
  only RCX and returns a string pointer in RAX. The plugin checks
  these SDK prototypes and the key size at compile time. These observations support a small read-only subset.
  Table lengths do not establish all prototypes, overload order, field
  types or runtime semantics. Verify each additional getter separately.

## Ownership and delivery

Use one native server listener per Meta instance. On the game thread
after server initialization, including an already running map on late
load, resolve and Find before Add(listener, name, true) per allowed name.
Verify with Find again. Retry missing descriptors at server activation.
On map shutdown stop delivery and Remove once while valid. Revalidate
and reconcile on each activation even if the engine reset registrations.
On Meta unload stop delivery, remove, verify absence for every name and
drain callbacks before releasing storage or code. A reentrant ordinary unload is refused and queued once via the engine
server command buffer for that plugin ID. Forced unload bypasses the
Metamod veto and is unsupported.
If detachment cannot be proved, refuse unload while registered.

Copy name and known fields immediately into one immutable typed managed
record per callback. Expose plugin-owned disposable subscriptions such
as `Subscribe<EntityKilled>(handler)`. Dispatch synchronously once per
active subscription, preserving identical consecutive occurrences. No
second generic stream. Plugin reload retires the old generation, skips
stale handlers even in a dispatch snapshot, drains it and drops delegates
before unloading managed code. Keep native registration unchanged.
Check HasKey before reading. Represent absence as null, preserve zero
and empty strings, skip unverified fields and log decoding failures.
Catch and log exceptions per handler and contain all bridge errors.

Live tests should cover `dota_game_state_change` (name only), `entity_killed`
(victim and optional attacker indices) and `dota_player_used_ability`
(ability name). All three names occur in server.dll. Emission, field keys
and types remain hypotheses. Compare native and managed counts on listen
and dedicated servers across startup, map change, plugin reload and
mid-map Meta unload/load. Check missing fields and a throwing subscriber.

# Dota 2 cosmetics research

This study covers server-side cosmetics on local LAN listen and dedicated
servers. Offline evidence establishes data and code paths. Rendering,
recipient scope and persistence require live observations.

**Conclusion for build 7052.** A server plugin has several promising
inputs. No single verified operation equips everything for any viewer.
Start by reading one Axe weapon, comparing its wearable with the
EconItems table and checking who supplied the loadout. Keep selection
policy in the optional plugin. Do not promise arbitrary per-player
changes to shared mode state, client UI or inventory.

| Question | Where to look |
|---|---|
| What can be selected in the data? | [32 player slots](#player-slots), [hero totals](#hero-slot-totals), [128 heroes](#hero-detail), [Greevil parts](#owner-associated-objects) |
| What can the server observe? | [Wearables](#what-is-proven-offline), [item table](#a-second-source-of-item-state), [shared world objects](#couriers-wards-and-the-world) |
| Which changes have specific client paths? | [Mode and team settings](#server-inputs-with-specific-client-evidence), [terrain and UI](#terrain-and-client-presentation), [effects](#effects-and-other-inventory-records) |
| What should be built first? | [Responsibilities](#framework-boundary-and-order-of-work), [sequence](#recommended-sequence), [Valve rules](#valve-rules-and-release-boundary) |

## Progress checklist

- [x] Installed module identities and VPK-derived catalog
- [x] Hero slots, wearable entities, styles, gems, personas and effects
- [x] Couriers, wards, buildings, neutral objectives and lane units
- [x] Audio, HUD, weather and team versus presentation
- [x] Terrain, effects, client presentation and unslotted items
- [x] Shared framework capabilities, plugin policy and implementation order

## Reading the evidence and running future probes

**Proven offline** means a particular file, relationship in the data or instruction was
observed. It never certifies a working cosmetic switch. **Plausible but untested** means
there is a specific server candidate. **Blocked server-side** means the proposed
server-only interface lacks a required client or account operation. It is scoped to the
paths examined. **Unknown** means there is insufficient evidence to locate the controlling
path.

See [build identities and counting method](#catalog-evidence),
[player slots](#player-slots) and [every hero and slot](#hero-detail). All addresses below
belong to that single build. S means server, C means client. A class RVA points at its
static schema descriptor. A `+` value is a hex byte displacement in the named class. Read
the preferred image VA at descriptor +8 for the name, +30 for the field array (hex), u16
count at +24, and 0x20-byte entries with name pointer at +0 and displacement at +10. Follow
base entries via +38, checking displacement and descriptor pointer. Cross-check using
network wrapper RTTI, field registration code and the other image. Strings alone identify
search leads. Even matching wrappers do not establish send conditions, recipients, change
notification, initialization or a callable setter.

Every experiment here is **proposed**. First observe stock behavior with owned, eligible
selections. Only after permission, safety and framework prerequisites are met, run an
opt-in A/B test in separate local `-insecure` listen and dedicated sessions with stock
clients. Keep the same player, hero, mode and map, log the full handles, classes, input,
server readback and time, and compare the affected client with an unchanged observer where
available. Include a later spawn, late join and reset. Mark recipient scope unknown without
a second viewpoint. Require the predicted **visible or audible** result and successful
restoration. A changed server value alone fails the rendering test. Do not bypass unlocks,
impersonate ownership, issue GC transactions or depend on client modifications. Use only
local tests while multiplayer remains blocked. Defer tests requiring a second connection
until it is supported.

## Heroes and equipped item state

### What is proven offline

- S 4CDB79–4CDB94 puts `dota_item_wearable` (3E31CA8) and `CDOTAWearableItem` (3E0E340)
  into adjacent registration fields. S 205752A compares an object string to that designer
  name. S 4E58B90/4E58BB8 describe `GetTogglableWearable` by slot. Neither proves all slots
  spawn this class.
- Follow S `CDOTA_BaseNPC_Hero` 59E6D50 through Additive, BaseNPC and
  NextBotCombatCharacter to `CBaseCombatCharacter` 574A250. `m_hMyWearables` +8E0 has a
  network vector of CEconWearable handles (S 37803E0, RTTI 5A64CC0). C
  `C_DOTA_BaseNPC_Hero` 667BF50 reaches `C_BaseCombatCharacter` 645CBA0 +C10 (4294A50,
  677FCB0). S/C hero fields `m_bDisableWearables` +1C58/+1B48 and `m_vecHiddenLoadoutSlots`
  +1F10/+1B98 are additional visibility inputs. Neither vector order nor completeness is
  established.
- The zero-displacement base chain is S `CDOTAWearableItem` 59E9900 → `CEconWearable`
  59EB260 → `CEconEntity` 59E9B70, with C counterparts using the `C_` prefix at 67002D0 →
  67033C0 → 6701850. Cross-check `m_hOwnerEntity` on S/C base entity 5745840/645B600
  +3DC/+514 against the hero and player. Owner semantics on illusions, followers and
  transformed units require observation.
- S 2E96367 and C 384F301 pair `m_AttributeManager` with CAttributeContainer at +8F0/+C20.
  S 59E9240 and C 66FFA40 put `m_Item` +68 inside it. S 2E93C3E and C 37E2CC9 register an
  inline 0xD8-byte CEconItemView/C_EconItemView there. S 59EB1E0 and C 67032B0 have
  `m_iItemDefinitionIndex` +8, `m_iItemID` +18, `m_iAccountID` +20, `m_bInitialized` +30,
  `m_nOverrideStyle` +31 and `m_AttributeList` +58. S 2ED3982/2ED3B1F and C 387DE62/387DFFF
  pair definition/style with `item_definition_index_t` /`style_index_t`. S 2EECAF3–2EECB3D
  supplies +8 and size 4 for the definition. Network RTTI pairs are 5B07A80/686ADB0 and
  5B07D40/686B070. Resolve types and offsets again at runtime. Never confuse a definition
  with a persistent item or account ID.
- S/C `CAttributeList.m_Attributes` 59EAEB0/6702F80 +8 has embedded network vector RTTI
  5B078B0/686AC10. S/C econ attribute 59EAF60/6703030 exposes `m_iAttributeDefinitionIndex`
  +30 and `m_flValue` +34. Socket payload encoding and any separate item backing store are
  unresolved. Do not reinterpret a socket as a float.
- S `WearableData_t` 59E2D80 has nItemDef/nSkin/nGroup/hWearable at +0/4/8/C. Its
  relationship to live equipment is unknown. S/C BaseNPC 59E3510/667EFC0 also have
  `m_nWearableDefIndex` +1950/+1AE0 and `m_nArcanaLevel` +1954/+1810. Do not substitute
  these for the nested view. S 48AD418 and C 51B34E8 name `dota_clientside_wearables`. C
  67002D0 has `m_bHiddenByCombiner` +DAC, `m_bHiddenByEquipmentSlot` +DAD and
  `m_vecAdditionalClientsideWearables` +E28. The client can have additional state beyond
  any S snapshot.
- The S/C hero descriptors also expose `m_iEconSpecifyingPlayerID` +1BA0/+1C00 with
  PlayerID_t network RTTI 5B06B50/681D390. Compare this with the controlling player and
  original owner, especially on copies. Changing it could redirect an entire loadout and is
  outside the proposed test. S `m_hTogglableWearable` +1C5C is another candidate for the
  slot probe.

### Wearable reader on 7052

ABI 9 implements the [one-hero probe](PLUGINS.md#hero-wearables).
The following RVAs are offline evidence. S denotes server.dll and SS
denotes schemasystem.dll. The reader obtains gameplay offsets from live
fields each time. It requires the existing 7052 build and schema checks.

- Use the [instance binding checks](ENTITIES.md#instance-binding-on-7052)
  for both hero and wearable. S 4E75218 for CDOTAWearableItem has primary
  locator 5270D30, CBaseEntity base descriptor 4FB2828 and slot 48 thunk
  2EA2730 referencing 59E9900. Check primary base adjustments are zero.
  CEconEntity has a second, fieldless IHasAttributes base at +8D8. Check
  its identity, extent and separation from the primary base.
- S 79FA92–79FB44 builds CEconWearable, CHandle (size and alignment 4)
  and CNetworkUtlVectorBase (size 0x18, alignment 8, stride 4, fixed count
  zero, callback 7E3A80). S 79A535–79A583 builds the owner handle to
  CBaseEntity. The callback table at 7E3B9C selects action 0 at 7E3AB1
  for signed count +0 and action 1 at 7E3AC8 for data +8 and index times
  four. Action 6 at 7E3B74 calls 8199A0, whose call at 8199C5 leads to
  the capacity +0x10 comparison at 7FBE8C–7FBE99. Inspect instructions
  only. No collection method is invoked.
- SS 1064B, F655–F6CF and FA4E–FB13 establish declared, atomic template
  and collection metadata. Check category pairs 5/5, 4/1 and 4/2, tables
  533E0, 52D78 and 53350 and slot 3 targets 27E60, 8DD0 and 8DD0.
  For a declared type, +20 holds its binding. For atomic types +2C/+2E
  give size and alignment and +30 the element. Collection +38/+40/+48
  give the callback, stride and fixed count. SS 51E18 formats template
  names as `%s< %s >`. Validate names and element bindings independently.
- S 2E6898C–2E689AC and 2E68924 bind the two embedded classes.
  S 2EA78E5–2EA794F binds the definition and override wrappers.
  S 59EB7F0 and 59EB760 each have one `m_Value` at zero. Require live
  uint32 (ID 8) and uint8 (ID 4) respectively. For embedded descriptors
  whose alignment byte is FF, check actual member alignment, class size
  and containment. Each supported field must fill the span to the next
  field or the end of its declaring class, as in the 7052 descriptors.

Require 0 ≤ count ≤ capacity, count ≤ 64 and capacity ≤ 1024. The last
two bounds are diagnostic budgets. Refuse truncation, duplicate or stale
handles, owner serial mismatches, unreadable storage and unstable samples.
Recheck the vector and hero before returning any rows. No inventory or
account identifiers are needed. A live test must establish the actual
type registrations, presence of server wearables, owner relationship and
meaning of the raw override byte. An empty vector can coexist with
client-side cosmetics. Comparing EconItems is a separate step.

### A second source of item state

**Proven offline for the table and parsing paths.** S 1EBDA64 and C 197DBD4 reference
`EconItems` (488EE38/51A2560). The registration records point at table cells S 6140B50/C
714CF10. This is a separate lead for every mechanism involving items, including those
without a corresponding wearable.

- At S 3F06F9 and C 59A5A9 the dump registrations supply 27CCD60 and 37FF890 respectively.
  The names are `sv_dota_dump_econ_item_stringtable` (4AC5ED8) and
  `cl_dota_dump_econ_item_stringtable` (59148C8). S 27CCD96 calls +18, 27CCDEF calls +40
  with an index and false, 27CCDFF–27CCE0A gets +50 and loads a size and pointer from +0/+8
  of the result. C 37FF91F–37FF93A agrees on the indexed reads. This matches
  `INetworkStringTable` in SDK 8dcbf239 `public/networkstringtabledefs.h`, slots 3
  GetNumStrings, 8 GetString and 10 GetStringUserData, and the x64 StringUserData_t layout.
- S 27CCDD0/C 37FF900 reference vtables 37AB0B0/42AE858 with CSOEconItem RTTI. Both dumps
  include parse-error, ID, definition, hero, style and attribute formatting (S
  4AC6080–4AC60E8, C 5914970–59149D8). The client record also stores 37D0EB0 at 197DC38.
  That routine iterates a table via +18/+50/+40 and calls the parser at 37D0FD6. S 27CBCEF
  through 27CBD22 uses the same server table cell and a call consistent with slot 7
  AddString. No server writer is proposed.
- S 37B4704/C 42C3294 embedded descriptors agree with `game/shared/base_gcmessages.proto`
  on id 1, def_index 4, repeated attribute 12, style 15 and repeated equipped_state 18.
  Optional data can be absent. A definition, a table row, a hero slot and an inventory item
  have different identities.

**Unknown** which selections populate the table, whether they refresh during play, which
recipients see them and which source wins. First compare baseline and a single legitimate
stock selection across two fresh sessions. If exposed in that mode, use the built-in server
and local client dump commands above and `dota_dump_server_asset_modifiers` /
`dota_dump_client_asset_modifiers` (S 48AD600/C 51B3530). Check availability and help
before use. They have not been run here. Redact account/item IDs and avoid collecting
unrelated inventory. Compare only the relevant definition, style, attribute changes and
visible modifiers with the wearable observations. Expect matching deltas if that path
participates. A missing row or unavailable command is inconclusive. Never edit the table or
synthesize inventory records.

### Other useful cross-checks

S 7EF091–7EF0BC registers the wearable vector at +8E0 with size 0x18. This is insufficient
to index live storage. S/C nested network marker RTTI for m_AttributeManager, m_Item and
m_AttributeList appears at 5B076A0/686A910, 5B07388/686A5D8 and 5B07DD0/686B0E0. C BaseNPC
has `m_bNewUpdateAssetModifiersNetworked` +147D and `m_nAssetModifiersLastUpdatedTick`
+1480. A refresh may therefore have several inputs.

For nonhero creatures S CDOTA_BaseNPC_Creature 59E3610 exposes `m_nEconItemGroup` +1AC4 and
`m_vecAttachWearableItemDefs` +1B80. S 48B7568 and 4E4F7B8 name AttachWearables and
SetEconItemGroup. **Unknown** beyond those leads. Observe a stock creature with declared
attachments across spawn and one supported group transition. Expect a change of visible
parts, potentially with the same child handles. Precache all group members. Do not assume a
group number selects arbitrary items or that hero and creature layouts match.

### Mechanisms and smallest tests

Counts here use the [catalog](#catalog-evidence). Modifier counts count distinct
definitions with the specified type among direct `visuals/asset_modifier*` children,
including repeated and numbered keys. Families overlap. The following also applies to the
corresponding `_persona_1` slots.

- **Physical parts – plausible but untested.** Weapon/offhand, armor, head, body_head,
  belt, back, arms, gloves, shoulder, neck, legs, misc, tail, mount and costume can specify
  `model_player`. First enumerate one real Axe, join owner and wearable handles both ways
  and compare the nested view to the equipped weapon. Test default 2 versus owned 4133
  (Pillar of Strength), both without visual blocks. The packed models
  `models/heroes/axe/axe_weapon.vmdl_c` and `models/items/axe/greek_weapon.vmdl_c` exist.
  Expect one matching changed view or evidence of a client-only part. Precache both before
  spawn. If a verified server operation exists, test changing only the definition with
  normal notification. If readback changes but appearance does not, separately test engine
  re-equip with item-view rebuild, model update and reattachment. Create a wearable only
  via a verified lifecycle when none exists. Check skeleton, animation, visibility and
  duplicate children. Item 5 adds another wearable, and S/C `m_hAdditionalWearable`
  +A44/+DA4 is a lead. Count extra children before and after restoring it.
- **Styles – plausible but untested.** 563 definitions have `visuals/styles`, 518 wearable.
  Preserve string keys (4212 has 1 and 01), style-specific models, skins, icons and unlock
  conditions. Compare two available styles of Ursa 4213 on the same view. Expect a style or
  model delta and the legacy scarf for style 0. Precache both models, try the engine style
  refresh before considering replacement. A client cache or an item-backed style can
  override the field.
- **Socket gems and unusual effects – unknown.** 57 socket_gem prefabs include Ethereal
  3000, Prismatic 3001, inscribed, kinetic, autograph and other types. Attributes 1–8
  denote sockets. Four `items_unusual_lists` groups exist, e.g. frostivus_2023 references
  gem 3045 and effect 826, which maps to seasonal_ambient_silver in the 828-entry
  `attribute_controlled_attached_particles`. Compare already owned examples differing in
  one effect or color. Expect an attribute or backing-item delta and the corresponding
  visible particle. If only client inventory distinguishes them, stop. Precache the system
  and bind the right control points. No new gameplay unit is implied. Persistent socket
  mutation is outside scope.
- **Arcanas and hero_base – unknown as a complete switch.** 112 arcana-rarity definitions
  include only 26 wearable prefabs, plus 29 socket gems, 30 tools and 27 bundles. There are
  27 hero-slot definitions of that rarity including gem 3038. Neither rarity nor the 24
  hero_base definitions identify the whole mechanism. Tidehunter 37143 has style-specific
  entity models, sounds, particles, icons and a style 1 gem 3049 unlock condition. S/C
  Terrorblade 58A0B20/65A5370 expose network-wrapped `m_nArcanaColor` +2160/+1F20
  (5ACA5C0/67F1920). Compare an owned arcana against stock on spawn, then cast one affected
  ability. Require model, color/effect and audio separately. Precache all style
  dependencies, rebuild children as needed and leave progression, buffs and stats
  untouched.
- **Personas – unknown as a complete switch.** 17 selectors have a default and a wearable
  each. Invoker 13042 sets persona 1 and replaces the hero with
  `models/heroes/invoker_kid/invoker_kid.vmdl` (compiled file present). Compare original
  and owned persona from selection through spawn. Expect a different body, compatible
  persona slots and ability presentation. Precache the complete alternate rig, animations,
  parts and effects. Verify slot suppression and voice independently. Never replace the
  gameplay hero to force a model change.
- **Summons, pets, ability1–4, ability_ultimate and shapeshift – plausible but untested for
  models.** 4104 targets Furion treants, 4764 the Lone Druid bear, 6615 Dragon Knight's
  transformed model. 8316 requests an armadillo pet. Precache the target files, trigger one
  summon or transformation and compare the newly created unit or changed hero and a second
  cast. Expect only that owner's targets to change and revert. An attached pet may require
  a separate noninteractive follower. Avoid changing unit stats, hull, vision or selection.
- **Particles, ambient_effects and ability_effects_1–9 – plausible but untested for
  individual server effects, unknown for full replacement.** Among the 11,787 named
  non-player definitions, 3,044 use a particle-related modifier, including 2,726
  particle_create, 949 particle, 252 particle_snapshot, 31 particle_combined and 21
  particle_control_point. The numbered effect slots have shared defaults. Item-specific
  overrides can live on another part. Axe 4004 creates drag sparks and replaces the Counter
  Helix blur. C 6701850 has `m_bParticleSystemsCreated` +D68 and `m_vecAttachedParticles`
  +D70. Compare idle and one proc separately, checking exactly one effect and its removal
  on restore. Precache systems, snapshots and attachment dependencies. An extra S particle
  cannot generally suppress a C effect.
- **Taunt, voice, icon and animation overrides – unknown.** 4041 maps ACT_DOTA_TAUNT to
  snowangel, 7592 has response_criteria, announcer_preview and chatwheel. 163 top-level
  `asset_modifiers` records are another input. Compare one eligible taunt and one spoken
  response with and without the owned item. Require matching animation, sound and recipient
  scope separately. Precache animation and sound dependencies, avoid gameplay animation
  changes and distinguish loadout preview from match audio. No new unit expected. HUD icons
  need a client consumer. Hero effigy slots are covered with world objects below.

## Couriers, wards and the world

### Shared evidence and limits

Match `scripts/npc/npc_units.txt` keys against item assets before trying designer classes.
For example, `npc_dota_creep_goodguys_melee` uses BaseClass `npc_dota_creep_lane`. S/C
BaseNPC 59E3510/667EFC0 have `m_iszUnitName` +1448/+DD8, `m_nPlayerOwnerID` +DA4/+1438 and
`m_hOwnerNPC` +1498/+17DC. Verify owner, team and actual unit separately. A shared NPC need
not have a cosmetic owner.

A common **plausible but untested** fallback is an engine-mediated global model change on
the existing unit. S/C CBodyComponentSkeletonInstance 5711F10/6427640 have
`m_skeletonInstance` +80, CSkeletonInstance 5759430/6465BF0 has `m_modelState` +120/+160,
CModelState 5759140/6464AA0 has `m_hModel` +A0, `m_ModelName` +A8. Network strong-handle
RTTI at S 5A69180/C 6784610 and S script names SetModel 3782A00 and SetMaterialGroup
372C350 support investigating this path. No validated call ABI, safe handle assignment or
per-viewer override follows from this. Inspect dynamic component types first. A model
change must preserve gameplay hull, attachments, targeting, readability and animation
events. Do not write a resource pointer or replace a gameplay unit.

For the client-side families below, **unknown** means no verified way to choose the actual
equipped cosmetic from S. The modifier `entity_clientside_model` occurs at S 4E70218/C
591B7B8. C BaseNPC has `m_nClientReplacementModelIndex` +1768 and
`m_bClientReplacementModelNeedsRebuild` +1770. Distinguish client replacement from
replicated base model by comparing two stock viewers with different eligible loadouts,
logging S model and actual client appearance before and after the same global fallback.
Agreement with an unchanged S model suggests another input. Divergence rules out a single
shared value as a complete solution. All model targets counted for the example IDs below
were found as compiled `.vmdl_c` paths in the VPK index. Presence does not establish
precache or client acceptance.

### Owner-associated objects

- **Courier – plausible but untested.** S CDOTA_PlayerResource 59BC5F0 and C
  C_DOTA_PlayerResource 66807F0 have `m_hPlayerCouriers` +8A30/+2A20. S CDOTA_Unit_Courier
  5813F20 has `m_strCourierModel` +1A40 and `m_strFlyingCourierModel` +1A48. The C
  counterpart 651B830 shares `m_bFlyingCourier` +1B48 (S +1A30, network RTTI
  5AAB0D0/67D30C0). Drodo 10003 maps courier and courier_flying for radiant and dire, four
  model entries. Compare one owner's stock selection from ground through flight and
  respawn. Expect the corresponding model at each transition only on that courier. Precache
  both forms and particles, use the existing unit and check automatic resets. String fields
  could be caches.
- **Greevil parts – unknown.** Courier 10070 `courier_slots/greevil` separately defines
  slots 0–9 in this order, with counts from 52 `courier_wearable` records in `none`. Horns
  4, teeth 4, tail 4, hair 2, nose 3, ears 2, wings 4, eyes 1, effect 27, feathers 1. S
  4E74A40/C 59197E0 name the key, C 5921FB8 names a description generator. Compare two
  existing Greevils differing by one part (ears 10071) or system (10099). Expect a
  child/model or particle delta. Precache attachments and effects. Child creation, index
  storage and whether the client assembles them remain unknown.
- **Courier effect – unknown.** 18372 is a Diretide modifier with courier_material and
  courier_particles and a 2020 expiry. Check for an eligible event context before observing
  one courier with and without the effect. Expect a ghost material and particles on the
  same unit, beyond the courier model. Both assets need loading. Do not revive an expired
  entitlement.
- **Wards – plausible but untested.** Toxic Gaze 10002 has two `entity_model` entries
  targeting `npc_dota_observer_wards` and `npc_dota_sentry_wards`. Unit BaseClasses are
  `npc_dota_ward_base` and `npc_dota_ward_base_truesight`. Both entries point at the same
  Venomancer ward model. Precache it plus any effect, place one of each and compare with
  another player's default placement. Expect only the intended pair to change. Check
  purchaser versus placer, style, fog of war, placement ghost and expiry. Never spawn a
  second ward or reveal a hidden ward with a global particle.
- **Statue, hero_effigy, hero_effigy_persona_1 and pet_effigy – unknown.** All 17
  heroic_statue entries are `hero_statue_reforge` tools. 816/817 are shared default hero
  slots. The six pet_effigy wearables specify pet, portrait background and entity model
  (34018 references Poogie). S/C BaseNPC_Effigy_Statue 59E36F0/667CEA0 have network-wrapped
  `m_hEffigyParticleDef` +1B40/+1BB0 and `m_nEffigyLevel` +1B4C/+1BBC (RTTI 5B05DB0/681C900
  and 5B05EF0/681CA20). S CDOTABehaviorPoogie 59E00B0 has `m_hEffigy` +184. Compare stock
  selections at base creation, one pose or pet at a time. Expect a changed statue, particle
  or pet follower, not necessarily a hero wearable. Track its owner and destruction.
  Precache pose rig, pet, materials and systems. A separate prop/follower may be needed.
  Account reforge operations are excluded.

### Shared objects and client-side replacements

The tests use naturally spawned units. Precache both original and alternate resources
including every relevant tier, effect, sound and animation before a future server override.
No new S unit is expected. Test appearance, portrait and attack separately. Never silently
turn a per-player request into a change for everyone.

Category and status | Installed evidence and candidate | Smallest distinguishing observation
---|---|---
Radiant and Dire lane creeps, **unknown** | 12188/12187 each have nine client model entries across ranged, melee, flagbearer and upgrades. Same C replacement fields above. | Compare opposite teams on the next wave, then one upgraded spawn. Expect matching side and tier only. A server hook must tolerate continuous respawns.
Radiant and Dire siege creeps, **unknown** | 12463/12464 each have three client models, siege, upgraded and mega. BaseClass `npc_dota_creep_siege`. | Watch a siege wave with lane selection unchanged. Expect just the siege model and matching portrait. Check projectile attachments.
Radiant and Dire towers, **unknown** | 12936/12937 each target ten names from tier 1 through tier 4 and specify client particles/sounds. C C_DOTA_BaseNPC_Tower 667C890 `m_bClientSideCustomTower` +1C00. | Observe one tier 1 before its first attack and through destruction. Expect the correct side, projectile and sound. Verify visibility and no stale props.
Roshan, **unknown** | Four slot entries use client models. 24876 targets `npc_dota_roshan`, sets replace_animations and references roshan_greeviled. 801 is the outlying default. | Compare one eligible selection at spawn and respawn. Expect the right rig through attacks, relocation and death. Confirm who selects it.
Tormentor, **unknown** | 29339, 29588 and 34576 target `npc_dota_miniboss`. The first two have expiry dates. 34576 selects divine_sentinel_monster. | Observe the eligible model on one spawn and a shield reaction. Compare both viewpoints. Avoid confusing a particle with a full replacement.
Ancient, **unknown** | 34471 targets both forts with client models, 24119 specifies a model_player and particle/sound modifiers, 35950 includes event animation and monster assets. C has an additional decoration spawner. | Compare one eligible fort on load, then a stock decoration event. Expect a client prop or replacement and corresponding animation independent of fort health. Verify teardown. Avoid creating a duplicate structure.

**Proven offline for the Ancient event only.** `resource/game.gameevents` declares
`dota_ancient_decoration_event` with entindex, teamnumber and eventname. S 162D06E
references it before an indirect call. S 20AD903–20ADA09 references the event, three keys
and wisdom_shrine_activated. C 1FA33CD–1FA34E0 references those keys and defeat/victory. C
1FA8713–1FA88C5 references RadiantAncientDecoration, DireAncientDecoration, origin, angles,
owner and `CEntitySpawner<class C_DOTA_AncientDecorationProp>::Spawn`. This is evidence for
an animation/event and local prop path. The event has no item ID. Its transmission and the
selection source still need observation.

## Mode, team and client presentation

### Different numbering systems

**Proven offline.** The `DOTA_LOADOUT_TYPE_*` records have a 0x20 stride with numeric value
at +8. S 4E6D7E0/C 5912140 give COURIER 117, then ANNOUNCER 118 and MEGA_KILLS 119. MUSIC
through PET_EFFIGY are 120–148 in the order of [player slots](#player-slots) 3–31. NONE is
149. C 66FFED0 starts a corresponding string pointer sequence at announcer. The native hero
range includes ABILITY_ATTACK 24 and a second persona range, even though neither has a
matching 7052 item slot here. Never use a per-hero SlotIndex or player table index as a
native loadout type.

### Server inputs with specific client evidence

CDOTABaseGameMode (S 58ECB80) and C_DOTABaseGameMode (C 65F2070) have these corresponding
fields. A mode-level setting is a candidate for shared presentation. No player-specific
selector was established. The HUD, audio and weather tests require existing mode objects
and the corresponding client resources, with no new server presentation entity expected.

Field | S/C displacement | S/C network wrapper RTTI | Wrapped value
---|---|---|---
m_ForcedHUDSkin | +4B0/+5F0 | 5AD7540/67FE830 | CUtlString
m_nForcedMusicPackItemDef | +4B8/+5F8 | 5AD75B0/67FE8A0 | item_definition_index_t
m_nForcedAnnouncerPackItemDef | +598/+6D8 | 5AD7660/67FE950 | item_definition_index_t
m_bAreWeatherEffectsDisabled | +7C4/+904 | 5AD87D0/67FFB30 | bool
m_sCustomTerrainWeatherEffect | +7D8/+918 | 5AD8AD0/67FFE30 | CUtlString

S 1E94C5D–1E94D07 and C 1969118–19691C2 reference the OnForcedHUDSkinChanged,
OnForcedMusicPackChanged and OnForcedAnnouncerPackChanged names. C 194A8BD–194A9A3 supplies
function addresses 19714A0, 19714C0 and 19712F0 respectively. These specific callbacks are
stronger evidence than merely finding a field on both sides.

- **HUD skins – plausible but untested globally.** 95 of 96 have a hud_skin modifier. 10137
  uses `diretide`. S 1E71EBE references SetForcedHUDSkin, 1E71F0A and 1E71F15 register the
  script wrapper and 1EB38E0. The latter addresses +4B0, compares strings, calls DBBEB0 on
  difference and assigns via an import. C 19714A0 conditionally jumps to 3088440. Test one
  eligible token before HUD initialization, then clear it. Expect both clients to switch
  and revert while retaining their inventory. Check resolution and Panorama support. Legacy
  files under `resource/flash3/images/hud_skins/diretide/` alone cannot establish
  compatibility. Use the engine's string handling.
- **Music – plausible but untested globally.** 24 of 25 have sound mappings. 10850 maps the
  default music prefix to the TI4 prefix. C 19714C4 reads +5F8 and operates on +600, taking
  a reset branch to 388C4A0 on zero or calling 3889230 on nonzero. Verify an accepted ID
  and load dependencies before pregame, observe the transition into battle, then restore.
  Expect game music to follow that pack on eligible clients. Check local mute and spectator
  settings separately. Startup and menu music may precede the server connection.
- **Announcer and mega-kills – plausible but untested as a pair, independent forcing
  unknown.** 30 announcer and 29 mega-kill entries have announcer modifiers pointing to VO
  sound event files. C 1971330 reads +6D8, calls 3849120, iterates returned members and
  resolves their IDs again. At 19713A1–19713EF the value from virtual +48 branches on 0x76
  and 0x77 (118/119), selecting two outputs at +6E0 and +7B8. C 1971440/1971458 call
  19FE4F0 and 19FE590, which select normal and KillingSpree handles for team 2, 3 or
  spectator. See S CDOTAGameRules 594D0B0 +F50 through +F64 and C C_DOTAGamerules 6640F70
  +AB8 through +ACC, `m_hAnnouncerGood/Bad/Spectator` and their `_KillingSpree` variants.
  This suggests a **bundle** input. For example, 11870 names both 11089 and 11869. Test an
  eligible paired pack at mode setup, trigger a regular line and a spree, then clear.
  Expect different voices relative to baseline in both channels. A single leaf ID may have
  no members. Verify VO files, language, disabled flags, team and spectator separately. No
  supported S pack setter was identified. Preload the pack's sound events through the
  engine before the test.
- **Weather – plausible but untested for suppression or a custom effect, exact weather item
  unknown.** Default 555 plus nine weather_type values 1–9 with soundscapes. 10704 selects
  1 and day/night snow. S SetWeatherEffectsDisabled at 1E701B1 registers 1EB4C70, which
  compares DL with +7C4, calls DBC3B0 before changing it and stores one byte.
  SetCustomTerrainWeatherEffect at 1E73FEC registers 1EB2FF0 targeting +7D8, described at
  486E880 for units on non-default terrain. C C_DOTAPlayerController 6681B10 has
  `m_nWeatherType` +964 and dynamic flag +968. First suppress and restore owned snow. Then
  separately try one precached terrain effect on qualifying ground. Expect suppression and
  a local effect respectively. Neither demonstrates selection of a weather pack, matching
  soundscapes or control of dynamic weather.
- **Versus screen – plausible but untested by team.** S/C game rules `m_nTeamVersusScreen`
  +CA4/+82C, network array of item_definition_index_t at 5ADE800/6805AD0. 12535 references
  two sides' layouts, including
  `panorama/layout/hud/versus/dota_hud_versus_scene_winter.vxml_c` in the archive. First
  correlate array contents with an eligible team choice before the versus sequence. Only
  after verifying array bounds and team mapping try one team via a verified setter,
  expecting its scene to change and the other to stay stock. A late server change can miss
  UI caching. Use a shipped Panorama layout that the client can load before the intro. No
  new S unit expected.

### Terrain and client presentation

- **Terrain/maps – blocked server-side for direct per-viewer map selection on the
  identified paths.** 590 is default. Twelve `map_override` modifiers replace
  `maps/dota.vmap`. Their matching packages exist separately under
  `game/dota/maps/dota_<suffix>.vpk`. The ID/suffix pairs are 11171/spring, 11316/coloseum,
  11339/desert, 11444/winter, 11476/journey, 11904/autumn, 11946/reef, 12022/cavern,
  12289/summer, 12921/jungle, 21441/ti10 and 36257/carnival. There are also hero_demo_main
  and hero_demo_spring mappings and portrait preview maps. C 52D4E78 names
  C_DOTA_MapOverride, 52D5010 describes testing overrides at map load, 57C92B8 is
  map_override. E 5870C8 describes multiplayer changelevel. Changing the server level would
  affect the session, with potential navigation, version and gameplay differences. It does
  not select someone's equipped terrain. Compare two clients joining the same dota map with
  different owned terrain settings. Expect client-specific terrain with identical S map
  identity. No entity spawn can substitute for client map loading. Separately observe S/C
  DataNonSpectator 59AB740/667A1D0 `m_vecWorldTreeModelReplacements` +1500/+1658 and
  PlayerResource S `m_vecPendingTreeModelChanges` +C98. Test one supported tree replacement
  only after model precache, expecting a tree change without changing the map. **Unknown**
  for this partial path, including spectator scope.
- **Map effects – unknown.** 18380, 18713, 24892 and 29301 have expiry dates and
  map_shader, portrait_shader or post_effect_shader materials. S 4E6C670/C 5910FD0 identify
  the slot. These are client rendering inputs. No S selector established. Compare one
  eligible event against normal play, expecting a shader change on the map or portrait
  without a map change. Client material readiness is required, no S unit expected.
- **Cursor packs – blocked server-side on the examined paths.** 10540 points to
  `resource/cursor/workshop/berserker_centaur`, where the index includes icon.png. C
  5910E48 names cursor_pack and 57241E8 CursorPacks. Compare different client selections on
  the same connection. Expect a local pointer change only. A preview image cannot establish
  a loaded cursor. No server spawn, model precache or input-control workaround.
- **Loading screens – blocked server-side for the joining client's own pre-connect
  selection.** 10023 maps to
  `panorama/images/loadingscreens/infinite_waves_loading_screen/loadingscreen_tga.vtex_c`.
  C 5677620 names the picker, 5677740 the selected event and 57F5C48 the background image.
  Compare two joins with different client selections and record the time relative to the
  first plugin callback. Expect an already chosen local image. No server entity or
  post-connect precache can retroactively change it. 25 hero-slot definitions also have
  mvp_map_override modifiers. C 57C7258 names dota_override_mvp_map. **Unknown** for a
  server-driven end screen. Compare two owned MVP presentations at match end, checking
  scene and portrait separately.
- **Emoticons – blocked server-side for inventory unlock or picker changes.** No player
  slot. 65 `emoticon_unlock` tools (60 tool and five emoticon_tool prefabs) have slot none.
  Example 16780 names ID 101. `scripts/emoticons_definitions.txt` references 363 readable
  dictionaries with 1,990 distinct numeric keys in total, including the UTF-16LE default
  `scripts/emoticons.txt`. Decode BOMs before counting. C 58465A0 names
  DOTAEmoticonSelected. S/C 3828564/43BDB64 give the embedded CDOTAUserMsg_ChatWheel
  definition including emoticon_id, also field 5 in
  `game/shared/dota/dota_usermessages.proto` from local hl2sdk-dota 8dcbf239. A message is
  a **plausible but untested** display path. Observe one normal authorized use and compare
  the received image with the ID and picker before/after. Expect one transient display and
  unchanged entitlements. No server entity. Depend on client aliases/resources and account
  checks, never forge another player's chat.

### Effects and other inventory records

S 48D0468/48D04C8/48D0528 name CreateParticle, CreateParticleForPlayer and
CreateParticleForTeam. S 48D0B08/48D05C0 name DestroyParticle and ReleaseParticleIndex.
These are leads for **additional** scoped visuals. Validate calls, recipient filtering,
resource loading, attachment indices and cleanup first. Precache referenced particle
systems and any material, sound and snapshot dependencies. Use short-lived effects attached
to existing objects. A duplicate visual, leaked visibility, unsupported event or missed
cleanup is a failure.

Category and status | Control and evidence | Minimal test and expected observation
---|---|---
Teleport and blink, **plausible but untested** for an extra effect, **unknown** for replacement | 10954 and 11190 replace teleport_start and blink_dagger_start particle paths. C 5910E68/5910E88 identify the slots. Many definitions are expired. | Observe an eligible cast, cancellation and arrival. Compare a scoped effect at the same points with stock. Require a single start/end pair for real replacement. Do not expose unseen movement.
Emblem and head_effect, **unknown** for equip | 638 creates a hero particle. Some emblems have Diretide modifiers. 18371 requests a pumpkin head system via extra_cosmetic. C 5913A00/5913B48 give native type names. | Compare one eligible hero and a control at spawn, death and respawn. Expect the effect to follow only the intended visible hero, once. No new gameplay unit.
Kill and death, **unknown** for replacement | 863 is the single kill slot default. 18375 has death_effect_pre and related replacements. S/C BaseNPC_Hero `m_bCustomKillEffect` +1EF1/+1C09 has network RTTI 5B06CF0/681D500. S `m_strCustomKillEffect` +20C8 and 12 hero definitions with custom_kill_effect (5957 names a Terrorblade modifier) suggest another path. CDOTAUserMsg_KillEffect at S 382D10A/C 43C270A and the same SDK proto contain victim_ent_index and killer_player_id only. | Compare one ordinary and one eligible special kill. Log the killer flag, victim handle and observed pre/death effect. No effect ID in the message. Reject a gameplay modifier as a generic graphics setter.
multikill_banner, **plausible but untested** for hiding, **unknown** for choosing | 10731 and 11548 have no visual modifiers. C 531BA40 and 531BC10 name compendium16 and compendium14 first-blood particles. S/C game rules `m_bHideKillMessageHeaders` +4A4/+104 and S 48874C0 describe header visibility. | Compare one stock double kill with headers visible and hidden, then compare eligible client banners separately. Expect suppression independent of chosen artwork. No new S unit.
streak_effect, **unknown** | Four of five definitions have top bar, portrait and health bar keys. 13810 matches C 59066C8 top-bar particle. C 5903278 names dota_set_top_bar_streak_effect. Client UI consumption is likely. | Observe first threshold, next level and streak end for an equipped player. Expect matching UI transitions and reset. Verify local and observer views. A world particle cannot replace a HUD class.

Records outside the slot tables still matter for compatibility. Counts overlap where one
tool has several uses.

- **Seasonal tool effects – unknown.** 117 tool-prefab definitions have visual modifiers,
  56 with particle substitutions. 34243 tests effects_mask for fountain regeneration. S/C
  PlayerResourcePlayerEventData_t 59BAAF0/66A3BE0 `m_iEventEffectsMask` +40 has matching
  network RTTI 5AF9260/68263F0. Compare an eligible event player with a control at the
  fountain. Expect a mask/visual correlation only if this is the relevant input. Never set
  reward bits. 17253, 17480 and 17538 include older tower overrides. Bundle 34450 also has
  a Roshan client modifier. Apply the same world tests. Preview modifiers targeting
  npc_dota_loadout_generic are insufficient evidence of gameplay support.
- **River paint – plausible but untested as a temporary shared effect.** 14 expired River
  Vial tools in `none` (17022–17027, 17047, 17316–17322). S/C game rules `m_nRiverType`
  +C60/+7E8 has network RTTI 5ADE690/6805960. S 48866F8/4886740 name
  SetRiverPaint/ClearRiverPaint. Only in a mode supporting this operation, observe a
  permitted short paint and clear. Expect a shared river change and timed restoration, with
  stock materials and no new unit. Do not consume a tool or change an item ID.
- **Speech, stickers, showcases and unlocks.** 15 misc entries have speech modifiers
  (10001, TLK_DOTA_INTHEBAG, S 4E700B8/C 591B73C). Delivery **unknown**. Compare one
  permitted prediction with a normal response, expecting a scoped voice/chat line if
  supported. Preload VO, avoid impersonation. 1,506 stickers (232 with sticker_back), 28
  sticker capsules, 172 showcase decorations, 154 style_unlock tools, 16 hero_statue_forge
  and one hero_statue_reforgeitem are examples outside normal slot selection. C
  5919B00/5884328 identify dynamic_sticker and DOTAShowcaseDecoration. C 43AF5E0 and S
  3882C50 name ClientToGCEquipItems. **Blocked server-side** for account/profile changes.
  Compare a stock user-selected profile decoration (e.g. 27160) before and after a local
  match. Expect no account change from the server. No S asset creation. A capsule, bundle,
  league pass, autograph, card, key, pennant or recipe is not a new equip slot merely
  because it has an icon or preview model.

## Framework boundary and order of work

### Existing foundation and missing services

ABI 9 exposes console commands, map lifecycle, game time and timers, GameStateChanged,
EntityKilled and PlayerUsedAbility. [IEntities](../src/managed/DotaSharp.API/Entities.cs)
can page through 64 indices at a time, filter by designer name, capture a scoped EntityRef,
recheck it and read health. An entity snapshot contains index and designer name. A separate
wearable query reads the specific path above. The five-minute reference lifetime in
[entities.h](../src/native/entities.h) still applies. See
[entity design](ENTITIES.md) for generational invalidation and the proposed write limits.

Missing generic capability | Framework responsibility | Plugin responsibility
---|---|---
Typed observations | Verify nested schema types, base offsets, widths, array capacity, count and stride. Return bounded copies and validated handle references, including explicit unsupported, stale and absent results. If necessary add read-only bounded network table observations with a versioned decoder. | Supply the slot catalog, expected types and relevant fields. Correlate item and entity snapshots and report partial results without inventory dumps.
Players and lifetimes | Provide authenticated player/session identity, team and control relationships. Add scoped creation, spawn, removal, model-change, reconnect and precache callbacks. Support late attachment via bounded rescan and safe deferred work. | Decide owner versus controller, shared team/object policy, consent, eligible styles and conflicts. Track illusion, transformation, respawn and spectator rules. Never key by bare entity index or player slot.
Writes and resources | Gate each supported engine operation separately. Validate object, build, arguments and authority. Offer verified setters with correct notification and scoped precache, attachment, creation, destruction and restoration operations. No arbitrary pointer access. | Resolve dependencies, choose compatible models, materials, animation sets and event timing. Apply idempotent changes, restore only state still owned by this plugin and remove only its children.
Presentation | Verify typed game-mode inputs, recipient filters and temporary effect/sound lifetimes separately. Reject unavailable or unsafe scopes and expose reason counters. | Keep per-viewer, team and shared choices distinct. Preserve fog, accessibility, audio preferences and readability. Report unsupported UI choices explicitly.

The framework should keep all native access on the server thread. Revalidate each ref, full
serial, owner and map before use, including delayed work. Scope cleanup to plugin, map and
Meta lifetimes, including late loads, disconnect, replacement and cancellation. If a
necessary asset missed precache, wait for the next eligible map. Invalidate cached metadata
on build or schema change. A missing optional resolver should disable its own capability
and leave lower-level reads, events, timers and map names intact. Future build-specific
signatures belong in separate validated gamedata groups. Never require client.dll on a
dedicated host. Client RVAs in this document are evidence only.

**Replication check.** S DBBECC and DBC3CC recover the game-mode base by subtracting 4B0
and 7C4 respectively. S DBBF77/DBC477 put those displacements into separate one-element
paths and call the object's virtual +E8 at DBBF80/DBC480 before assignment. This agrees
with the slot 29 lead in the entity design. It does not supply the path for an embedded
item field, vector element or arbitrary network array. Prefer the actual supported
operation. Never double-notify, copy a live CUtlString, or write raw nested data.

**Resource check.** S 48D24A0/48D2510 name PrecacheResource/PrecacheModel. S 3775818 names
SpawnEntityFromTableSynchronous. The description at 48D1A50 for PrecacheItemByNameSync
refers to gameplay items. There is no evidence it accepts a cosmetic defindex. Validate
availability, allowed phase, parent/owner order, baseline publication, rollback and asset
limits on each host. Script labels do not establish that a console or native binding is
available.

### Recommended sequence

1. **Read only.** Test the ABI 9 checked handle vector and inline item-view
   reads on one manually identified hero with a known weapon and an owner
   cross-check. Record omissions. Later correlate legitimate loadout changes with the table.
   Stop if S has neither an applicable view nor a supported operation. Establish milestone
   11 identity before automatic targeting.
2. **Prove one reversible operation.** Finish milestone 10 slice 4 on a supported simple
   change and verify client receipt. A mode weather toggle has unusually clear offline
   evidence if a mode object and authorized setter can be validated. A scalar test does not
   qualify an embedded view. Add independent resource and lifecycle support. Test fake
   readers, malformed lengths, stale and reused handles, teardown mid-operation, reload,
   late join and missing data before live work.
3. **One physical part.** Use a permitted stock weapon and test the smallest safe change,
   readback, client rendering and restoration. Only escalate to supported re-equip or
   managed attachment lifecycle if the simple path fails. Recheck both local modes, owner
   and observer, respawn and map reset.
4. **Separate extensions.** Try couriers, wards and simple scoped particles. Test the mode
   HUD and audio paths and team versus screen independently. Add style dependencies,
   summons, arcana and persona only after the simple cases. Evaluate shared world models
   last with two viewpoints and gameplay invariants. Leave client-only UI and inventory
   operations unavailable unless a supported server mechanism emerges.

### Valve rules and release boundary

The [Steam Subscriber Agreement](https://store.steampowered.com/subscriber_agreement/) §2.E
covers hosting with included dedicated server software. §§2.G and 4 restrict reverse
engineering, modification, unauthorized interference and cheating, subject to the
applicable terms and legal exceptions. The
[Dota team warns about applications reading live client data](https://steamcommunity.com/games/dota2/announcements/detail/3677788723152833274?l=english).
Use stock clients and ordinary visual observations, never a live client memory reader.

Valve's
[server operator notice](https://www.mail-archive.com/csgo_servers@list.valvesoftware.com/msg11235.html)
and [historical operation guidelines](https://blog.counter-strike.net/server_guidelines/)
address **CS:GO**, including temporary access to unowned items and false inventories. The
old blog may redirect. I found no equivalent Dota-specific permission for this plugin.
Treat unowned items, false inventory, unlocking, rewards, sale and public deployment as
outside this plan. Keep tests local, authorized and noncommercial. LAN and `-insecure` are
test conditions, never evidence of permission. Resolve applicable terms with Valve before
deployment.

## Catalog evidence

### Build and reproducibility

Installed Windows x64 `game/dota/steam.inf` reports ClientVersion and ServerVersion 7052,
SourceRevision 11365878. All four PE machine types are 0x8664. Below and throughout, S and
C mean `game/dota/bin/win64/server.dll` and `client.dll`, E and SS mean
`game/bin/win64/engine2.dll` and `schemasystem.dll`. RVAs are hexadecimal relative to the
named image. These are inspection coordinates, never a portable ABI.

PE | TimeDateStamp | SizeOfImage | SHA-256
---|---|---|---
S | 6B2C2738 | 6CFC000 | `a56f3756d6d40df8d4a46b805efe6180d3c718fb3b794022e709eeae6a55339c`
C | 6B2C2739 | 7C9E000 | `7a52902d98fa9e688e7969288a4b465d10262ac49874aac4c06bf97643cf52f9`
E | 6B25CA1E | 972000 | `8f000c815a5a1e2bc36bfdc23dd3a86b32df616c79524fb68f7364d23d0f5a78`
SS | 6B1050DB | 74000 | `29e48f57db6e99d5826bcfdd810ec859dea604a575d36a184d8cb33cc260bf02`

S and E match `build`, SS matches `schema_module` in
[dota.gamedata](../gamedata/dota.gamedata). No C profile to compare. Recheck after any
update.

1. Walk the v2 directory tree in `game/dota/pak01_dir.vpk` (401,175 paths). Combine preload
   and archive bytes and check each read against the directory CRC32.
   `scripts/items/items_game.txt` (archive 244, 52,679,931 bytes) has SHA-256
   `042bfb227e98e7aa97b9ba4e8211872e707eb3e4f14c17a1914c15ab12b5a54a`. All item IDs below
   index its `items_game/items`. Keep duplicate KV keys, especially visual modifiers.
2. Count each numeric definition once, including defaults, expired and hidden entries. Use
   explicit `item_slot`, else its named prefab's slot (51 prefabs). Fold case for one
   `Legs` (5844, Death Shadow Boots). A separate line-based scan of top-level item blocks
   agreed by ID on all 26,809 slots including absences. These are data counts. Eligibility,
   active event, styles, bundles, availability, ownership and engine fallback rules can all
   change what can actually be selected.
3. Group by `player_loadout_slots` (0–31, 2,815 definitions), then the remaining named
   slots (11,787), literal `none` (12,065) and absent (142). Of the last two groups, `none`
   includes tools, bundles, leagues, chests, stickers, cards, showcases, courier parts and
   more. Missing slots are 56 socket gems and 86 dynamic recipes. Separate dictionaries
   such as `items_autographs` are outside the definition count.
4. Follow all 130 `#base` lines in `scripts/npc/npc_heroes.txt` (archive 701) into
   `scripts/npc/heroes/`. Read `DOTAHeroes/<hero>/ItemSlots`, excluding base and
   target_dummy which have no rows. Both the parsed rows and a separate count of SlotName
   lines give 1,553 across 128 enabled heroes, 62 distinct declared names. Check SlotIndex
   explicitly. Lich repeats three effect names at different indices. Seven item slot names
   have no declared row (`weapon2`, `offhand_weapon2`, persona ability effects 5–9).

### Edge cases to preserve

- `player_loadout` alone misses courier 12148 and includes 12 `none` entries (two leagues,
  three chests, seven tools). Default Cursor Pack 202, Default Roshan 801, versus screen
  13801 and leagues 17422/17427 explicitly say `weapon`. Loading screen 27299 says `head`.
  Thus prefab totals for cursor/roshan/versus/loading are 22/5/11/2,173 respectively. Even
  a socket gem, 3038, appears in a named slot.
- The hero slot totals include 22 shared `all` definitions, 14 without hero keys, and 25
  ambient definitions targeting nonheroes (e.g. wards 7555/7556 and towers 14293/14294).
  Ignore nested nonhero keys such as the two asset modifiers in 9634 when joining. 8316 and
  8366 each list multiple heroes.
- 22 explicit hero links have no matching declared slot. Keep them out of automatic
  selection pending live evidence. They are Keeper of the Light 256, Troll Warlord
  374/379/380, Luna 453, Gyrocopter 5971 and Tiny 493–496, 6866–6869, 6886, 6998–7000,
  7266–7268 and 7274.

### Player slots

Player slot | Name | Definitions | Example ID and internal name
---:|---|---:|---
0 | `announcer` | 31 | 10008 Announcer: Dr. Kleiner
1 | `mega_kills` | 30 | 10014 Mega-Kills: Juggernaut
2 | `courier` | 219 | 10003 Drodo the Druffin
3 | `music` | 25 | 10850 The International 2014 Music Pack
4 | `ward` | 86 | 10002 Toxic Gaze
5 | `hud_skin` | 96 | 10137 Cruel Diretide
6 | `loading_screen` | 2172 | 10023 Infinite Waves Loading Screen
7 | `weather` | 10 | 10704 Weather Snow
8 | `heroic_statue` | 17 | 10965 Heroic Effigy of Frost
9 | `multikill_banner` | 2 | 10731 Battle Glory Kill Banner
10 | `cursor_pack` | 21 | 10540 Unbroken Stallion Cursor Pack
11 | `teleport_effect` | 6 | 10954 Fantasy S2 Gold Teleport
12 | `blink_effect` | 1 | 11190 PC Bang Compendium 2015 Blink
13 | `emblem` | 11 | 638 Sunken Emblem
14 | `terrain` | 13 | 11171 Seasonal Terrain - Spring
15 | `radiant_creeps` | 7 | 12188 Cavernite Radiant Creeps
16 | `dire_creeps` | 7 | 12187 Cavernite Dire Creeps
17 | `radiant_towers` | 7 | 12936 Guardians of the Lost Path Radiant Towers
18 | `dire_towers` | 7 | 12937 Guardians of the Lost Path Dire Towers
19 | `versus_screen` | 10 | 12535 Winter Versus Screen
20 | `streak_effect` | 5 | 13810 Ice Kill Streak Effect
21 | `kill_effect` | 1 | 863 Default Kill Effect
22 | `death_effect` | 1 | 18375 Diretide Death Effect
23 | `head_effect` | 1 | 18371 Pumpkin Head
24 | `map_effect` | 4 | 18380 Diretide Shader Effect
25 | `courier_effect` | 1 | 18372 Ghostly Courier Effect
26 | `radiant_siege_creeps` | 4 | 12463 Woodland Warbands - Radiant Siege Creeps
27 | `dire_siege_creeps` | 4 | 12464 Woodland Warbands - Dire Siege Creeps
28 | `roshan` | 4 | 24876 Greevil Grief Roshan
29 | `tormentor` | 3 | 29339 10th Anniversary Tormentor
30 | `ancient` | 3 | 24119 Ancient Dragon King
31 | `pet_effigy` | 6 | 34018 Poogie - Memorial Stripes

### Hero slot totals

Slot | Declared rows | Definitions | Of which all
---|---:|---:|---:
`ability1` | 1 | 23 | 0
`ability2` | 5 | 54 | 0
`ability3` | 7 | 68 | 0
`ability3_persona_1` | 1 | 1 | 0
`ability4` | 3 | 34 | 0
`ability_effects_1` | 97 | 1 | 1
`ability_effects_1_persona_1` | 2 | 1 | 1
`ability_effects_2` | 87 | 1 | 1
`ability_effects_2_persona_1` | 2 | 1 | 1
`ability_effects_3` | 73 | 1 | 1
`ability_effects_3_persona_1` | 2 | 1 | 1
`ability_effects_4` | 81 | 1 | 1
`ability_effects_4_persona_1` | 2 | 1 | 1
`ability_effects_5` | 13 | 1 | 1
`ability_effects_5_persona_1` | 0 | 1 | 1
`ability_effects_6` | 8 | 1 | 1
`ability_effects_6_persona_1` | 0 | 1 | 1
`ability_effects_7` | 1 | 1 | 1
`ability_effects_7_persona_1` | 0 | 1 | 1
`ability_effects_8` | 1 | 1 | 1
`ability_effects_8_persona_1` | 0 | 1 | 1
`ability_effects_9` | 1 | 1 | 1
`ability_effects_9_persona_1` | 0 | 1 | 1
`ability_ultimate` | 5 | 71 | 0
`ambient_effects` | 62 | 83 | 0
`ambient_effects_persona_1` | 2 | 2 | 0
`armor` | 35 | 500 | 0
`armor_persona_1` | 7 | 36 | 0
`arms` | 73 | 1235 | 0
`arms_persona_1` | 8 | 17 | 0
`back` | 75 | 1283 | 0
`back_persona_1` | 11 | 16 | 0
`belt` | 48 | 772 | 0
`belt_persona_1` | 5 | 1 | 0
`body_head` | 19 | 81 | 0
`costume` | 24 | 51 | 0
`gloves` | 2 | 38 | 0
`head` | 121 | 2079 | 0
`head_persona_1` | 17 | 45 | 0
`hero_base` | 12 | 24 | 0
`hero_effigy` | 128 | 1 | 1
`hero_effigy_persona_1` | 17 | 1 | 1
`legs` | 19 | 327 | 0
`legs_persona_1` | 1 | 4 | 0
`misc` | 23 | 263 | 0
`misc_persona_1` | 4 | 8 | 0
`mount` | 9 | 176 | 0
`mount_persona_1` | 1 | 1 | 0
`neck` | 10 | 168 | 0
`neck_persona_1` | 3 | 2 | 0
`offhand_weapon` | 25 | 504 | 0
`offhand_weapon2` | 0 | 1 | 0
`offhand_weapon_persona_1` | 3 | 16 | 0
`persona_selector` | 17 | 34 | 0
`shapeshift` | 1 | 13 | 0
`shapeshift_persona_1` | 1 | 1 | 0
`shoulder` | 72 | 1286 | 0
`shoulder_persona_1` | 3 | 7 | 0
`summon` | 19 | 84 | 0
`summon_persona_1` | 2 | 5 | 0
`tail` | 15 | 205 | 0
`tail_persona_1` | 1 | 5 | 0
`taunt` | 127 | 123 | 1
`taunt_persona_1` | 17 | 2 | 1
`voice` | 4 | 9 | 0
`voice_persona_1` | 1 | 2 | 0
`weapon` | 104 | 1974 | 0
`weapon2` | 0 | 1 | 0
`weapon_persona_1` | 13 | 32 | 0

### Hero detail

Each entry is `SlotIndex/SlotName=count`. Prepend `npc_dota_hero_` to the row key. Counts
join an explicit hero key or `all=1` to a matching slot name. They include shared defaults,
repeat shared definitions and retain gaps and repeated names. Zero means no match by this
rule. The numbers are independent of hero ID.

Hero | Declared slots and matching definitions
---|---
abaddon | 0/weapon=31 1/head=21 2/back=21 3/shoulder=21 4/mount=24 5/taunt=2 6/ambient_effects=1 7/ability_effects_1=1 8/ability_effects_2=1 9/ability_effects_3=1 10/ability_effects_4=1 11/hero_effigy=1
abyssal_underlord | 0/weapon=9 1/head=9 2/armor=7 3/taunt=2 4/ambient_effects=1 5/body_head=1 6/ability_effects_1=1 7/ability_effects_2=1 8/ability_effects_3=1 9/ability_effects_4=1 10/hero_effigy=1
alchemist | 0/weapon=25 1/shoulder=20 2/body_head=2 3/back=21 4/arms=24 5/neck=22 6/armor=23 7/offhand_weapon=20 8/head=2 9/taunt=2 10/costume=2 11/ability_effects_3=1 12/ability_effects_5=1 13/ability_effects_2=1 14/hero_effigy=1
ancient_apparition | 0/head=13 1/shoulder=13 2/arms=13 3/tail=12 4/ambient_effects=1 5/taunt=2 6/ability_effects_1=1 7/ability_effects_2=1 8/ability_effects_3=1 9/ability_effects_4=1 10/hero_effigy=1
antimage | 0/weapon=28 1/offhand_weapon=28 2/head=24 3/armor=26 4/arms=24 5/belt=23 6/shoulder=22 7/taunt=3 8/weapon_persona_1=11 9/offhand_weapon_persona_1=11 10/head_persona_1=11 11/armor_persona_1=11 12/taunt_persona_1=1 13/ability_effects_1=1 14/ability_effects_2=1 15/ability_effects_3=1 16/ability_effects_4=1 17/ability_effects_1_persona_1=1 18/ability_effects_2_persona_1=1 19/ability_effects_3_persona_1=1 20/ability_effects_4_persona_1=1 21/persona_selector=2 22/hero_effigy=1 23/hero_effigy_persona_1=1
arc_warden | 0/arms=11 1/shoulder=12 2/back=11 3/head=12 4/taunt=2 5/ambient_effects=2 6/ability_effects_1=1 7/ability_effects_2=1 8/ability_effects_3=1 9/ability_effects_4=1 10/hero_effigy=1
axe | 0/weapon=51 1/head=38 2/armor=35 3/belt=34 4/taunt=2 5/misc=24 6/summon=2 7/costume=2 8/ability_effects_1=1 9/ability_effects_2=1 10/ability_effects_3=1 11/ability_effects_4=1 12/hero_effigy=1 13/weapon_persona_1=1 14/head_persona_1=1 17/back_persona_1=1 19/taunt_persona_1=1 20/hero_effigy_persona_1=1 21/persona_selector=2
bane | 0/taunt=2 1/head=9 2/shoulder=9 3/arms=8 4/back=8 5/ambient_effects=1 6/ability_effects_3=1 7/ability_effects_4=1 8/hero_effigy=1
batrider | 0/weapon=0 1/head=15 2/shoulder=14 3/belt=14 4/mount=23 5/taunt=2 6/ability_effects_1=1 7/ability_effects_2=1 8/ability_effects_3=1 9/ability_effects_4=1 10/hero_effigy=1
beastmaster | 0/weapon=18 1/head=17 2/shoulder=18 3/arms=16 4/belt=15 5/ability2=7 6/summon=10 7/taunt=2 8/ability_effects_1=1 9/ability_effects_4=1 10/hero_effigy=1
bex | 0/ambient_effects=1 9/hero_effigy=1
bloodseeker | 0/weapon=24 1/head=19 2/offhand_weapon=24 3/back=18 4/shoulder=17 5/arms=17 6/belt=16 7/taunt=2 8/costume=2 9/ability_effects_3=1 10/ability_effects_1=1 11/hero_effigy=1 12/ability_effects_4=1
bounty_hunter | 0/weapon=22 1/head=21 2/shoulder=24 3/offhand_weapon=23 4/back=18 5/armor=19 6/arms=2 7/taunt=2 8/ability_effects_1=1 9/ability_effects_2=1 10/ability_effects_3=1 11/ability_effects_4=1 12/hero_effigy=1
brewmaster | 0/weapon=19 1/offhand_weapon=18 2/head=11 3/shoulder=12 4/back=14 5/arms=13 6/taunt=2 7/ability_effects_1=1 8/hero_effigy=1
bristleback | 0/weapon=12 1/head=13 2/back=13 3/neck=11 4/arms=11 5/summon=2 6/taunt=2 7/ambient_effects=1 8/ability_effects_1=1 9/ability_effects_2=1 10/ability_effects_4=1 11/ability_effects_3=1 12/hero_effigy=1 13/weapon_persona_1=1 14/head_persona_1=1 15/back_persona_1=1 18/taunt_persona_1=1 19/hero_effigy_persona_1=1 20/persona_selector=2
broodmother | 0/head=22 1/body_head=1 2/back=24 3/legs=24 4/misc=20 5/taunt=2 6/ability1=23 7/ability_effects_2=1 8/ability_effects_1=1 9/ability_effects_3=1 10/ability_effects_4=1 11/ability_effects_5=1 12/ability_effects_6=1 12/hero_effigy=1
centaur | 0/weapon=29 1/head=24 2/shoulder=24 3/belt=23 4/arms=21 5/back=21 6/tail=21 7/summon=2 8/taunt=2 9/costume=2 10/ability_effects_1=1 11/ability_effects_2=1 12/ability_effects_4=1 13/ability_effects_3=1 14/hero_effigy=1
chaos_knight | 0/weapon=29 1/offhand_weapon=24 2/head=24 3/shoulder=21 4/mount=22 5/taunt=2 6/ability_effects_3=1 7/ability_effects_2=1 8/hero_effigy=1
chen | 0/weapon=15 1/head=14 2/shoulder=14 3/arms=14 4/mount=15 5/misc=4 6/taunt=2 7/ambient_effects=1 8/hero_effigy=1
clinkz | 0/weapon=21 1/body_head=1 2/head=15 3/gloves=15 4/back=16 5/shoulder=15 6/summon=4 7/taunt=2 8/ambient_effects=1 9/ability_effects_4=1 10/ability_effects_2=1 11/hero_effigy=1
crystal_maiden | 0/weapon=31 1/back=24 2/arms=23 3/shoulder=24 4/head=28 5/taunt=3 6/ambient_effects=1 7/ability_effects_1=1 8/ability_effects_2=1 9/ability_effects_3=1 10/ability_effects_4=1 11/head_persona_1=5 12/tail_persona_1=5 13/armor_persona_1=5 14/misc_persona_1=5 15/taunt_persona_1=1 16/ambient_effects_persona_1=1 17/summon_persona_1=2 18/persona_selector=2 19/hero_effigy=1 20/hero_effigy_persona_1=1
dark_seer | 0/weapon=0 1/head=14 2/arms=14 3/belt=12 4/shoulder=13 5/back=12 6/taunt=2 7/ambient_effects=1 8/ability_effects_2=1 9/ability_effects_4=1 10/hero_effigy=1
dark_willow | 1/head=16 2/armor=14 3/back=14 4/offhand_weapon=16 5/belt=15 6/taunt=2 7/ambient_effects=1 8/costume=2 9/ability_effects_1=1 10/ability_effects_2=1 11/ability_effects_3=1 12/ability_effects_4=1 13/hero_effigy=1
dawnbreaker | 0/head=9 1/arms=9 2/armor=9 3/weapon=9 4/taunt=2 5/hero_effigy=1
dazzle | 0/weapon=17 1/arms=14 2/back=16 3/legs=14 4/misc=16 5/taunt=1 6/costume=2 7/ability_effects_1=1 8/ability_effects_2=1 9/ability_effects_3=1 10/hero_effigy=1
death_prophet | 0/head=38 1/legs=35 2/body_head=1 3/armor=33 4/belt=33 5/misc=17 6/ability_ultimate=31 7/taunt=2 8/ambient_effects=1 9/costume=0 10/ability_effects_1=1 11/ability_effects_2=1 12/ability_effects_3=1 13/ability_effects_4=1 14/hero_effigy=1
disruptor | 0/weapon=22 1/head=19 2/shoulder=19 3/back=21 4/arms=19 5/legs=25 6/taunt=1 7/ambient_effects=1 8/ability_effects_1=1 9/ability_effects_3=1 10/ability_effects_4=1 11/hero_effigy=1
doom_bringer | 0/weapon=33 1/head=22 2/arms=22 3/shoulder=21 4/back=21 5/belt=21 6/tail=21 7/taunt=2 8/ability_effects_1=1 9/ability_effects_3=1 10/hero_effigy=1
dragon_knight | 0/weapon=33 1/head=27 2/offhand_weapon=29 3/back=25 4/shoulder=26 5/arms=26 6/shapeshift=13 7/taunt=1 8/head_persona_1=2 9/armor_persona_1=2 10/weapon_persona_1=2 11/shapeshift_persona_1=1 12/taunt_persona_1=1 13/ability_effects_2=1 14/persona_selector=2 15/hero_effigy=1 16/hero_effigy_persona_1=1
drow_ranger | 0/weapon=43 1/back=36 2/arms=31 3/shoulder=30 4/legs=31 5/head=39 6/misc=30 7/taunt=3 8/costume=2 9/ability_effects_2=1 10/ability_effects_4=1 11/ability_effects_1=1 12/hero_base=2 13/hero_effigy=1
earth_spirit | 0/weapon=13 1/neck=10 2/head=10 3/belt=10 4/arms=9 5/body_head=1 6/ability4=6 7/taunt=2 8/ambient_effects=1 9/ability_effects_2=1 10/hero_effigy=1
earthshaker | 0/weapon=27 1/head=23 2/arms=22 3/belt=21 4/summon=2 5/taunt=2 6/ability_effects_1=1 7/ability_effects_2=1 8/ability_effects_3=1 9/ability_effects_4=1 10/hero_base=2 11/hero_effigy=1
elder_titan | 0/weapon=11 1/head=8 2/back=9 3/shoulder=8 4/arms=8 5/taunt=2 7/summon=0 8/ability_effects_1=1 9/ability_effects_4=1 10/hero_effigy=1
ember_spirit | 0/weapon=19 1/offhand_weapon=19 2/head=19 3/shoulder=17 4/arms=16 5/belt=16 6/taunt=2 7/ability_effects_3=1 8/hero_effigy=1
enchantress | 0/weapon=16 1/head=17 2/belt=16 3/neck=16 4/arms=14 5/taunt=2 6/costume=2 7/ability_effects_1=1 8/ability_effects_3=1 9/ability_effects_4=1 10/hero_effigy=1
enigma | 0/weapon=0 1/head=12 2/arms=13 3/armor=12 4/ability2=11 5/taunt=2 6/ambient_effects=1 7/ability_effects_4=1 8/hero_effigy=1
faceless_void | 0/weapon=24 1/arms=19 2/body_head=19 3/belt=16 4/shoulder=18 5/taunt=2 6/ability_effects_2=1 7/ability_effects_4=1 8/ability_effects_1=1 9/hero_effigy=1
furion | 0/weapon=33 1/head=24 2/back=23 3/neck=21 4/shoulder=23 5/arms=21 6/taunt=4 7/ability3=20 8/ability_effects_4=1 9/ability_effects_2=1 10/hero_effigy=1
grimstroke | 0/weapon=8 2/belt=7 3/armor=7 4/head=8 5/taunt=2 6/ambient_effects=0 7/ability_effects_1=1 8/ability_effects_4=1 8/hero_effigy=1
gyrocopter | 0/weapon=20 1/head=18 2/back=17 4/misc=17 5/offhand_weapon=20 6/body_head=1 7/taunt=2 8/ambient_effects=1 9/ability_effects_1=1 10/ability_effects_2=1 11/ability_effects_3=1 12/ability_effects_4=1 13/hero_effigy=1 14/ability3=3
hoodwink | 0/back=7 1/armor=7 2/tail=7 3/weapon=9 4/taunt=3 5/ambient_effects=0 6/ability_effects_3=1 7/ability_effects_4=1 8/hero_effigy=1
huskar | 0/weapon=19 1/head=19 2/offhand_weapon=16 3/arms=16 4/shoulder=17 5/taunt=1 6/ability_effects_1=1 7/ability_effects_2=1 8/ability_effects_3=1 9/ability_effects_4=1 10/hero_effigy=1
invoker | 0/head=26 1/shoulder=25 2/body_head=1 3/back=23 4/arms=24 5/summon=15 6/belt=17 7/taunt=2 8/head_persona_1=7 9/shoulder_persona_1=6 10/back_persona_1=6 11/arms_persona_1=6 12/summon_persona_1=3 13/armor_persona_1=6 14/taunt_persona_1=2 15/voice_persona_1=2 16/ability_effects_1=1 17/ability_effects_2=1 18/ability_effects_3=1 19/ability_effects_4=1 20/ability_effects_5=1 21/ability_effects_6=1 22/ability_effects_7=1 23/ability_effects_8=1 24/ability_effects_9=1 25/persona_selector=2 26/hero_effigy=1 27/hero_effigy_persona_1=1
jakiro | 0/head=9 1/body_head=9 2/back=9 3/tail=8 4/ambient_effects=1 5/taunt=2 6/ability_effects_1=1 7/ability_effects_2=1 8/ability_effects_4=1 9/hero_effigy=1
juggernaut | 0/weapon=41 1/head=32 2/arms=26 3/back=27 4/legs=21 5/taunt=3 6/ability2=14 7/summon=2 8/voice=2 9/ability_effects_1=1 10/ability_effects_4=1 11/hero_base=2 12/hero_effigy=1
keeper_of_the_light | 0/weapon=27 1/head=13 2/belt=12 3/mount=16 4/taunt=2 5/ambient_effects=1 6/ability_effects_1=1 7/ability_effects_2=1 8/hero_effigy=1
kez | 0/head=1 1/shoulder=1 2/belt=1 3/weapon=1 4/offhand_weapon=1 5/taunt=1 6/hero_effigy=1
kunkka | 0/weapon=29 1/head=24 2/legs=21 3/gloves=23 4/back=18 5/shoulder=20 6/neck=18 7/belt=18 8/taunt=2 9/ability_effects_1=1 10/ability_effects_4=1 11/ability_effects_2=1 12/ability_effects_3=1 13/hero_effigy=1
largo | 0/weapon=1 1/head=1 2/shoulder=1 3/legs=1 4/ability2=0 5/taunt=1 6/hero_effigy=1 7/ambient_effects=1
legion_commander | 0/weapon=33 1/head=31 2/back=31 3/shoulder=29 4/arms=29 5/legs=17 6/taunt=2 7/summon=2 8/costume=2 9/ability_effects_1=1 10/ability_effects_2=1 11/ability_effects_3=1 12/ability_effects_4=1 13/ability_effects_5=1 14/hero_effigy=1 15/weapon_persona_1=1 16/head_persona_1=1 19/back_persona_1=1 21/misc_persona_1=1 22/taunt_persona_1=1 23/hero_effigy_persona_1=1 24/hero_base=2 25/persona_selector=2
leshrac | 0/misc=11 1/head=14 2/back=11 3/tail=11 4/weapon=9 5/taunt=2 6/ambient_effects=1 7/ability_effects_1=1 8/ability_effects_2=1 9/hero_effigy=1
lich | 0/neck=19 1/arms=19 2/belt=18 3/back=18 4/head=15 5/taunt=2 6/ambient_effects=1 7/ability_effects_1=1 8/ability_effects_3=1 9/ability_effects_4=1 10/hero_effigy=1 11/neck_persona_1=1 12/arms_persona_1=1 13/belt_persona_1=0 14/back_persona_1=0 15/head_persona_1=1 16/misc_persona_1=1 17/taunt_persona_1=1 18/hero_effigy_persona_1=1 19/weapon_persona_1=1 20/ability_effects_1=1 21/ability_effects_3=1 22/ability_effects_4=1 23/persona_selector=2
life_stealer | 0/weapon=0 1/head=13 2/back=13 3/arms=14 4/belt=12 5/taunt=2 6/ambient_effects=1 7/costume=2 8/ability_effects_1=1 9/ability_effects_3=1 10/ability_effects_4=1 11/hero_effigy=1 12/head_persona_1=1 13/back_persona_1=1 14/arms_persona_1=1 15/belt_persona_1=0 16/neck_persona_1=0 17/taunt_persona_1=1 18/hero_effigy_persona_1=1 19/persona_selector=2
lina | 0/head=30 1/neck=26 2/arms=25 3/belt=28 4/taunt=2 5/ambient_effects=1 6/ability_effects_2=1 7/ability_effects_4=1 8/hero_effigy=1
lion | 0/weapon=15 1/head=13 2/arms=17 3/back=16 4/shoulder=12 5/taunt=2 6/ability_effects_1=1 7/ability_effects_2=1 8/ability_effects_3=1 9/ability_effects_4=1 10/hero_effigy=1
lone_druid | 0/head=7 1/shoulder=10 2/arms=9 3/back=9 4/ability_ultimate=8 5/summon=8 6/weapon=11 7/taunt=1 8/ability_effects_1=1 9/ability_effects_2=1 10/hero_effigy=1
luna | 0/weapon=31 1/head=31 2/offhand_weapon=30 3/shoulder=28 4/mount=29 5/taunt=3 6/costume=2 7/ability_effects_2=1 8/ability_effects_1=1 9/hero_effigy=1
lycan | 0/head=13 1/shoulder=13 2/armor=12 3/weapon=12 4/belt=12 5/ability4=13 6/summon=12 7/body_head=1 8/taunt=1 9/ability_effects_2=1 10/hero_effigy=1
magnataur | 0/weapon=16 1/misc=16 2/head=17 3/belt=15 4/arms=15 5/taunt=2 6/costume=2 7/ability_effects_4=1 8/ability_effects_1=1 9/hero_effigy=1
marci | 0/head=10 1/armor=10 2/shoulder=10 3/back=10 4/taunt=3 5/summon=2 6/ability_effects_1=1 7/ability_effects_2=1 8/ability_effects_3=1 9/ability_effects_4=1 10/ability_effects_5=1 11/hero_effigy=1
mars | 0/head=1 1/armor=12 2/legs=12 3/weapon=13 4/offhand_weapon=13 5/taunt=2 6/costume=2 7/ability_effects_1=1 8/ability_effects_2=1 9/hero_effigy=1
medusa | 0/weapon=14 1/tail=14 2/head=12 3/arms=12 4/armor=13 5/taunt=2 6/ambient_effects=1 7/ability_effects_2=1 8/ability_effects_3=1 9/hero_effigy=1
meepo | 0/weapon=15 1/head=17 2/shoulder=15 3/back=18 4/arms=14 5/tail=12 6/taunt=2 7/costume=2 8/ability_effects_2=1 9/ability_effects_1=1 10/hero_effigy=1
mirana | 0/weapon=19 1/head=21 2/arms=17 3/back=17 4/shoulder=17 5/mount=24 6/misc=17 7/taunt=2 8/weapon_persona_1=1 9/head_persona_1=1 10/armor_persona_1=3 11/back_persona_1=3 12/mount_persona_1=1 13/taunt_persona_1=1 14/ability_effects_1=1 15/ability_effects_2=1 16/ability_effects_3=1 17/ability_effects_4=1 18/persona_selector=2 19/hero_effigy=1 20/hero_effigy_persona_1=1
monkey_king | 0/weapon=15 1/head=12 2/armor=11 3/shoulder=11 4/taunt=2 5/ability_effects_1=1 6/ability_effects_4=1 7/hero_base=2 8/hero_effigy=1
morphling | 0/head=19 1/shoulder=17 2/back=14 3/arms=18 4/misc=9 5/taunt=2 6/ambient_effects=1 7/ability_effects_1=1 8/ability_effects_2=1 9/hero_effigy=1 10/head_persona_1=0 13/arms_persona_1=1 15/taunt_persona_1=1 16/neck_persona_1=1 17/hero_effigy_persona_1=1 18/persona_selector=2
muerta | 0/head=4 1/back=4 2/armor=4 3/weapon=4 4/ability_ultimate=4 5/taunt=1 6/hero_effigy=1
naga_siren | 0/weapon=24 1/head=23 2/armor=22 3/legs=22 4/offhand_weapon=24 5/taunt=1 6/ambient_effects=1 7/costume=2 8/ability_effects_3=1 9/ability_effects_4=1 10/hero_effigy=1
necrolyte | 0/head=20 1/body_head=20 2/shoulder=20 3/legs=9 4/weapon=25 5/taunt=1 6/ambient_effects=1 7/ability_effects_1=1 8/ability_effects_2=1 9/ability_effects_3=1 10/ability_effects_4=1 11/hero_effigy=1
nevermore | 0/weapon=0 1/shoulder=14 2/arms=15 3/head=14 4/misc=0 5/hero_base=2 6/taunt=2 7/ambient_effects=1 8/hero_effigy=1
night_stalker | 0/weapon=0 1/head=13 2/back=13 3/arms=16 4/legs=13 5/tail=12 6/taunt=2 7/ability_effects_2=1 8/ability_effects_1=1 9/hero_effigy=1
nyx_assassin | 0/weapon=29 1/head=26 2/back=29 3/misc=22 4/taunt=1 5/ability_effects_1=1 6/ability_effects_2=1 7/ability_effects_3=1 8/ability_effects_4=1 9/ability_effects_5=1 11/ability_effects_6=1 12/hero_effigy=1 13/hero_base=2
obsidian_destroyer | 0/weapon=15 1/back=10 2/head=9 3/armor=9 4/taunt=2 5/body_head=1 6/ambient_effects=1 7/ability_effects_2=1 8/ability_effects_4=1 9/hero_effigy=1
ogre_magi | 0/weapon=15 1/back=12 2/head=12 3/belt=13 4/arms=11 5/taunt=2 6/ambient_effects=1 7/voice=2 8/ability_effects_3=1 9/ability_effects_4=1 10/hero_base=2 11/hero_effigy=1
omniknight | 0/weapon=29 1/head=17 2/shoulder=18 3/arms=16 4/back=15 5/body_head=1 6/taunt=2 7/misc=3 8/ability_effects_1=1 9/ability_effects_3=1 10/ability_effects_4=1 11/ability_effects_2=1 12/hero_effigy=1
oracle | 0/weapon=13 1/head=13 2/armor=12 3/back=12 4/taunt=2 5/ambient_effects=1 6/ability_effects_1=1 7/ability_effects_2=1 8/ability_effects_3=1 9/ability_effects_4=1 10/ability_effects_5=1 11/ability_effects_6=1 12/hero_effigy=1 13/costume=0 14/weapon_persona_1=1 15/head_persona_1=1 17/back_persona_1=1 18/taunt_persona_1=1 19/hero_effigy_persona_1=1 20/persona_selector=2
pangolier | 0/weapon=8 1/head=9 2/armor=8 3/offhand_weapon=8 4/taunt=2 5/ambient_effects=0 6/ability_effects_1=1 7/ability_effects_2=1 8/hero_effigy=1
phantom_assassin | 0/weapon=38 1/head=25 2/shoulder=26 3/back=24 4/belt=23 5/taunt=2 6/ability_effects_1=1 7/ability_effects_3=1 8/head_persona_1=4 9/armor_persona_1=4 10/legs_persona_1=4 11/weapon_persona_1=4 12/taunt_persona_1=1 13/persona_selector=2 14/hero_effigy=1 15/hero_effigy_persona_1=1
phantom_lancer | 0/weapon=34 1/head=12 2/shoulder=19 3/arms=18 4/belt=18 5/taunt=2 6/body_head=1 7/ability_effects_1=1 8/ability_effects_2=1 9/ability_effects_3=1 10/ability_effects_4=1 11/hero_effigy=1
phoenix | 0/head=11 1/back=12 2/taunt=3 3/ambient_effects=1 4/ability_ultimate=10 5/ability_effects_1=1 6/ability_effects_2=1 7/ability_effects_3=1 8/ability_effects_4=1 9/hero_effigy=1
primal_beast | 0/head=11 1/arms=10 2/back=10 3/legs=10 4/taunt=2 5/ability_effects_1=1 6/ability_effects_2=1 7/ability_effects_3=1 8/ability_effects_4=1 9/ability_effects_5=1 10/ability_effects_6=1 11/hero_effigy=1
puck | 1/head=16 2/tail=17 3/back=18 4/taunt=1 5/ambient_effects=1 6/ability_effects_1=1 7/ability_effects_4=1 8/hero_effigy=1
pudge | 0/weapon=47 1/head=31 2/offhand_weapon=35 3/arms=31 4/shoulder=32 5/back=32 6/taunt=4 7/belt=28 8/ambient_effects=1 9/weapon_persona_1=6 10/offhand_weapon_persona_1=5 11/head_persona_1=6 12/armor_persona_1=5 13/arms_persona_1=6 14/ambient_effects_persona_1=1 15/taunt_persona_1=1 16/costume=2 17/ability_effects_1=1 18/ability_effects_2=1 19/ability_effects_3=1 20/ability_effects_4=1 21/ability_effects_1_persona_1=1 22/ability_effects_2_persona_1=1 23/ability_effects_3_persona_1=1 24/ability_effects_4_persona_1=1 25/hero_base=2 26/persona_selector=2 27/hero_effigy=1 28/hero_effigy_persona_1=1
pugna | 0/weapon=10 1/back=9 2/head=13 3/belt=9 4/arms=10 5/shoulder=9 6/ability3=11 7/taunt=2 8/ambient_effects=1 9/ability_effects_1=1 10/ability_effects_4=1 11/hero_effigy=1 11/weapon_persona_1=1 12/back_persona_1=0 13/head_persona_1=1 14/belt_persona_1=0 15/arms_persona_1=1 16/shoulder_persona_1=0 17/ability3_persona_1=1 18/misc_persona_1=1 19/taunt_persona_1=1 20/hero_effigy_persona_1=1 21/persona_selector=2
queenofpain | 0/weapon=26 1/head=23 2/back=26 3/shoulder=23 4/legs=6 5/taunt=2 6/ability_effects_1=1 7/ability_effects_2=1 8/ability_effects_3=1 9/ability_effects_4=1 10/hero_effigy=1
rattletrap | 0/weapon=28 1/head=29 2/armor=26 3/misc=27 4/ability2=21 5/taunt=2 6/costume=2 7/ability_effects_3=1 8/ability_effects_4=1 9/hero_effigy=1
razor | 0/weapon=17 1/head=19 2/armor=16 3/arms=16 4/belt=16 5/taunt=2 6/ambient_effects=1 7/ability_effects_1=1 8/ability_effects_2=1 9/hero_effigy=1
riki | 0/weapon=23 1/offhand_weapon=22 2/head=20 3/shoulder=20 4/arms=16 5/tail=16 6/taunt=2 7/summon=2 8/ability_effects_1=1 9/ability_effects_2=1 10/ability_effects_3=1 11/hero_effigy=1
ringmaster | 0/head=6 1/armor=5 2/belt=5 3/weapon=5 4/taunt=1 5/ambient_effects=0 6/hero_effigy=1 7/ability_effects_1=1 8/ability_effects_2=1 9/ability_effects_3=1 10/ability_effects_4=1
rubick | 0/weapon=31 1/shoulder=25 2/back=28 3/head=24 4/taunt=2 5/ambient_effects=1 6/voice=2 7/ability_effects_1=1 8/ability_effects_2=1 9/hero_effigy=1
sand_king | 0/body_head=16 1/shoulder=16 2/legs=15 3/arms=18 4/back=19 5/taunt=2 6/ability_effects_3=1 7/ability_effects_1=1 8/hero_effigy=1
shadow_demon | 0/weapon=0 1/back=13 2/belt=10 3/armor=10 4/tail=10 5/taunt=1 6/ambient_effects=1 7/ability_effects_1=1 8/ability_effects_3=1 9/hero_effigy=1
shadow_shaman | 0/head=20 1/arms=16 2/belt=18 3/weapon=19 4/offhand_weapon=19 5/body_head=1 6/summon=14 7/taunt=2 8/ability_effects_1=1 9/ability_effects_2=1 10/ability_effects_3=1 11/ability_effects_4=1 12/hero_effigy=1
shredder | 0/offhand_weapon=20 1/weapon=18 2/head=17 3/shoulder=17 4/back=17 5/armor=17 6/belt=1 7/taunt=1 8/ambient_effects=1 9/ability_effects_2=1 10/ability_effects_4=1 11/hero_effigy=1
silencer | 0/weapon=21 1/offhand_weapon=19 2/head=18 3/shoulder=16 4/arms=16 5/belt=16 6/taunt=1 7/ability_effects_1=1 8/ability_effects_2=1 9/ability_effects_3=1 10/hero_effigy=1
skeleton_king | 0/weapon=37 1/head=22 2/back=22 3/shoulder=22 4/arms=24 5/taunt=3 6/misc=1 7/armor=18 8/ability_effects_1=1 9/ability_effects_3=1 10/ability_effects_2=1 11/hero_effigy=1
skywrath_mage | 0/weapon=29 1/head=23 2/back=25 3/belt=20 4/shoulder=20 5/arms=20 6/taunt=2 7/costume=2 8/ability_effects_1=1 9/ability_effects_4=1 10/hero_effigy=1
slardar | 0/weapon=18 1/head=12 2/back=13 3/arms=11 4/misc=0 5/ambient_effects=1 6/taunt=2 7/costume=2 8/ability_effects_1=1 9/ability_effects_2=1 10/ability_effects_4=1 11/hero_effigy=1
slark | 0/weapon=27 1/head=14 2/arms=12 3/back=13 4/shoulder=12 5/summon=2 6/taunt=2 7/ambient_effects=1 8/ability_effects_1=1 9/ability_effects_2=1 10/ability_effects_4=1 11/hero_effigy=1
snapfire | 0/head=9 1/costume=9 2/armor=9 3/mount=9 4/weapon=9 5/taunt=2 6/ambient_effects=0 7/ability_effects_3=1 8/ability_effects_4=1 9/hero_effigy=1
sniper | 0/weapon=34 1/head=29 2/shoulder=26 3/arms=27 4/back=32 5/taunt=2 6/ability_effects_1=1 7/ability_effects_2=1 8/ability_effects_4=1 9/hero_effigy=1
spectre | 0/head=17 1/shoulder=18 2/belt=16 3/misc=14 4/weapon=20 5/voice=3 6/taunt=2 7/ambient_effects=1 8/ability_effects_1=1 9/hero_effigy=1
spirit_breaker | 0/weapon=24 1/head=25 2/shoulder=22 3/body_head=1 4/tail=20 5/arms=22 6/belt=22 7/taunt=2 8/ability_effects_3=1 9/ability_effects_1=1 10/hero_effigy=1
storm_spirit | 0/head=21 1/armor=15 3/arms=17 5/misc=0 5/ability_effects_3=1 6/taunt=2 6/ability_effects_4=1 7/hero_effigy=1
sven | 0/weapon=46 1/head=29 2/belt=27 3/arms=26 4/shoulder=28 5/taunt=1 6/back=24 7/summon=2 8/ability_effects_2=1 9/ability_effects_4=1 10/ability_effects_3=1 11/hero_effigy=1 13/weapon_persona_1=1 14/head_persona_1=1 15/belt_persona_1=1 16/arms_persona_1=0 17/shoulder_persona_1=1 18/back_persona_1=1 19/taunt_persona_1=1 20/hero_effigy_persona_1=1 21/persona_selector=2
techies | 0/weapon=13 1/head=14 2/back=14 3/shoulder=14 4/arms=11 5/mount=14 6/belt=11 7/misc=4 8/taunt=3 9/ability_effects_2=1 10/ability_effects_3=1 11/ability_effects_4=1 12/ability_effects_1=1 13/hero_effigy=1 14/ability_effects_5=1
templar_assassin | 0/weapon=9 1/head=34 2/shoulder=29 3/armor=27 4/taunt=2 5/ambient_effects=1 6/ability_effects_1=1 7/ability_effects_2=1 8/ability_effects_3=1 9/ability_effects_4=1 10/hero_effigy=1
terrorblade | 0/weapon=9 1/back=9 2/armor=8 3/head=9 4/ability3=8 5/taunt=1 6/ambient_effects=1 7/ability_effects_1=1 8/ability_effects_2=1 9/ability_effects_3=1 10/ability_effects_4=1 11/ability_effects_5=1 11/ability_effects_6=1 13/hero_base=2 14/hero_effigy=1
tidehunter | 0/weapon=22 1/offhand_weapon=19 2/belt=14 3/arms=15 4/head=22 5/back=19 6/taunt=5 7/costume=2 8/ability_effects_1=1 9/ability_effects_4=1 10/hero_base=2 11/hero_effigy=1 12/weapon_persona_1=1 13/offhand_weapon_persona_1=0 14/belt_persona_1=0 15/arms_persona_1=1 16/head_persona_1=1 17/back_persona_1=1 18/taunt_persona_1=1 19/hero_effigy_persona_1=1 20/persona_selector=2
tinker | 0/weapon=8 1/offhand_weapon=7 2/body_head=1 3/head=8 4/back=7 5/shoulder=7 6/taunt=2 7/ambient_effects=1 8/misc=2 9/ability_effects_1=1 10/ability_effects_2=1 11/ability_effects_5=1 12/hero_effigy=1
tiny | 0/weapon=12 1/shoulder=12 2/belt=12 3/neck=12 5/back=12 6/taunt=2 7/ambient_effects=1 8/ability_effects_1=1 9/ability_effects_2=1 10/ability_effects_3=1 11/ability_effects_4=1 12/hero_effigy=1
treant | 0/weapon=0 1/head=22 2/shoulder=23 3/arms=21 4/legs=21 5/taunt=1 6/costume=2 7/ability_effects_1=1 8/ability_effects_3=1 9/ability_effects_4=1 10/ability_effects_2=1 11/ability_effects_5=1 12/ability_effects_6=1 13/hero_effigy=1
troll_warlord | 0/weapon=8 1/head=7 2/armor=7 3/shoulder=7 4/taunt=2 5/ability_effects_1=1 6/ability_effects_2=1 7/hero_effigy=1
tusk | 0/weapon=16 1/head=13 2/back=15 3/neck=13 4/shoulder=13 5/arms=19 6/ability3=6 7/taunt=2 8/ambient_effects=1 9/ability_effects_1=1 10/ability_effects_2=1 11/ability_effects_3=1 12/ability_effects_4=1 13/hero_effigy=1
undying | 0/head=18 1/armor=17 2/arms=17 3/ability3=5 4/ability4=15 5/taunt=2 6/ambient_effects=1 7/ability_effects_1=1 8/ability_effects_2=1 9/ability_effects_3=1 10/ability_effects_4=1 11/hero_effigy=1
ursa | 0/weapon=6 1/arms=18 2/belt=17 3/back=18 4/taunt=2 5/head=17 6/ability_effects_1=1 7/hero_effigy=1
vengefulspirit | 0/weapon=22 1/head=21 2/shoulder=21 3/legs=19 4/taunt=2 5/ambient_effects=1 6/ability_effects_1=1 7/ability_effects_2=1 8/hero_effigy=1
venomancer | 0/shoulder=14 1/head=14 2/tail=14 3/arms=14 4/misc=0 5/taunt=3 6/ability3=15 7/ambient_effects=1 8/ability_effects_1=1 9/ability_effects_2=1 10/ability_effects_4=1 11/ability_effects_5=1 12/hero_effigy=1
viper | 0/head=12 1/back=10 2/tail=10 3/taunt=1 4/ambient_effects=1 5/ability_effects_1=1 6/ability_effects_2=1 7/hero_effigy=1
visage | 0/summon=9 1/head=8 2/armor=8 3/taunt=1 4/ambient_effects=1 5/ability_effects_4=1 6/hero_effigy=1
void_spirit | 0/weapon=7 1/armor=7 2/head=7 3/belt=6 5/taunt=2 6/ambient_effects=1 7/ability_effects_4=1 8/hero_effigy=1
warlock | 0/weapon=19 1/head=14 2/arms=14 3/back=13 4/ability_ultimate=18 5/offhand_weapon=19 6/shoulder=14 7/belt=13 8/taunt=1 9/ability_effects_1=1 9/ability_effects_3=1 10/ability_effects_2=1 12/hero_effigy=1
weaver | 0/head=13 1/legs=11 2/arms=12 3/back=12 4/misc=9 5/taunt=2 6/ability_effects_1=1 7/ability_effects_2=1 8/hero_effigy=1
windrunner | 0/weapon=34 1/head=32 2/back=26 3/shoulder=27 4/offhand_weapon=26 5/taunt=2 6/ability_effects_1=1 7/ability_effects_2=1 8/ability_effects_3=1 9/hero_base=2 10/hero_effigy=1
winter_wyvern | 0/weapon=0 1/head=13 2/back=13 3/taunt=2 4/ambient_effects=1 5/ability_effects_3=1 6/hero_effigy=1 7/ability_effects_2=1
wisp | 0/head=4 1/taunt=2 2/ambient_effects=1 3/ability_effects_1=1 4/ability_effects_2=1 5/ability_effects_6=1 6/hero_effigy=1
witch_doctor | 0/weapon=28 1/head=30 2/belt=21 3/shoulder=21 4/back=24 5/summon=9 6/taunt=2 7/ability_effects_1=1 8/ability_effects_2=1 9/ability_effects_3=1 10/hero_effigy=1
zuus | 0/weapon=2 1/head=12 2/taunt=2 3/ambient_effects=1 4/arms=13 5/belt=11 6/back=15 7/ability_effects_1=1 8/ability_effects_2=1 9/ability_effects_3=1 10/hero_effigy=1

# Warcraft III JASS Groups

## Ownership and lifecycle

`CreateGroup` returns a light handle to a heap-allocated `ggroup_t`. `level.groups` is a growable table of pointers to those objects; `level.num_groups` is the high-water handle ordinal and `level.group_capacity` is only pointer-table capacity. Growing the table never moves an existing `ggroup_t`, so live JASS handle addresses remain stable.

`DestroyGroup` releases the logical slot by clearing its `ggroup_t`; `G_AllocJassGroup()` always searches inactive slots before appending another handle ordinal. `GroupClear` is deliberately different: it removes members but keeps the group handle live. Map replacement and game shutdown free the pointer table plus every allocated group object after the JASS VM is closed.

All implemented group natives validate handles with `G_JassGroupValid()`. A destroyed group therefore behaves as invalid until its slot is reused. As with Warcraft native handles generally, scripts must not retain and use a handle after calling `DestroyGroup`.

## Enumeration during mutation

`ForGroup` snapshots member identities before invoking callbacks. Clearing or destroying the group and nested
enumeration still visit the snapshot's original members once. A unit a callback removes with `RemoveUnit` retains
its handle and membership until the current frame retires it. This applies to `FirstOfGroup`, `ForGroup` and
`IsUnitInGroup`. A type or player filter that has started can still visit a candidate removed by an earlier filter
callback. Fresh type and owner queries also visit script removals until retirement, with or without a filter
([#2436](https://github.com/saschb2b/open-work-work/issues/2436)). `G_JassGroupCanVisitUnit` excludes other
deferred frees. Area and selection queries still exclude all pending removals.
[Human07's building count](human07-troubleshooting.md) runs on a later death event.

After retirement, the member's position holds null. `FirstOfGroup` returns null for an expired head, even when
`ForGroup` still visits later members. Reusing the edict cannot fill the old position. Explicit removal of the
expired handle leaves the position in place. `GroupClear` releases it. A corpse created by `KillUnit` remains a
member while its handle is live. A null position counts against the first 12 slots for point and target group
orders. Immediate orders still reach every live recipient. [Measured controls](https://github.com/saschb2b/open-work-work/issues/1968)

The [NightElfX01 cleanup regression](nightelfx01-flow.md) covers removing each tracker from a `ForGroup` callback.

## Group enumerations

The ten `GroupEnumUnits*` natives (`games/warcraft-3/game/api/api_group.h`, one `group_enum` over a `groupEnum_t`
query) behave as Warcraft III 1.29.2's do. Read from the 1.29.2 Legacy `Warcraft III.exe` (virtual addresses; the
natives are registered at `0x0049CD20..0x0049CE30` as `push signature; push name; push function; call 0x008CCC80`):

| Natives | Function | Enumerator |
|---|---|---|
| `InRange`, `InRangeCounted`, `InRangeOfLoc`, `InRangeOfLocCounted` | `0x498000`, `0x498040`, `0x498080`, `0x4980E0` | range `0x502460` |
| `InRect`, `InRectCounted` | `0x498140`, `0x4981B0` | rect `0x5024D0` |
| `OfPlayer` | `0x498220` | every unit, by owner `0x502540` |
| `OfType`, `OfTypeCounted` | `0x498280`, `0x4982E0` | every unit, by type `0x502580` |
| `Selected` | `0x498340` | its own walk of the player's selection |

- **The group is replaced.** The four enumerators share setup `0x00503310`, which first calls the member list's
  clear (vtable slot `+0xC`, `0x4F14F0`, the method `GroupClear` uses), then stores the filter, limit, type and
  player for the shared per-unit callback `0x005028E0`. `Selected` calls `GroupClear`'s method `0x502350` itself.
  Before this, every native here appended to what the group held.
- **`...Counted` limits take no effect.** The callback stops once `limit != 0 && failed >= limit` (unsigned, so -1
  never stops it), and `failed` grows only when the list's add (`0x4EF7D0`: 0 for null or a unit already present,
  1 after adding) returns 0 (`test eax,eax; jne` at `0x005029AC`). Right after the clear, an add fails only when the
  filter itself put the candidate into the same group; only then does a limit act. Blizzard.j and Cheats.j never
  call a `...Counted` native, and jassdoc reports the limit as not working. Before this, the limit capped the units
  the filter accepted.
- **Unresolved arguments leave the group alone.** These natives return before the setup: an invalid group, a null
  rect (`InRect*`), a null location (`InRangeOfLoc*`), a null player (`OfPlayer`, `Selected`), or a unit name no
  row has (`OfType*` looks it up with `0x4770C0` before the group). `Selected` clears once its player resolves, so
  a player with nothing selected gets an empty group.
- **Trainees first appear at train finish.** The engine allocates a queue entry for each training order.
  `group_enum_matches` skips `UNIT_FLAG_TRAINING` before running filters. Given two queued Footmen and a
  script-hidden Footman, 1.29.2 lists one Footman in the type and owner queries until the first completes
  (`t_group_enum_training.c`). This matters for [tower sales](tower-defense.md).
- **Area queries skip hidden units.** The range and rect enumerators skip a hidden unit (`ShowUnit(false)`
  and the Gold Mine under an Entangled Gold Mine, both measured). Owner and type queries still list it. Open Work Work tests
  `RF_HIDDEN`, so a worker inside a mine, site or transport is skipped too; that is not measured in 1.29.2.
  Measured with `tools/parity/probes/entangled-mine.j` on a flat map (`python3 tools/oww.py retail`). The kept
  handle of an entangled `ngol` stays alive and an `ngol`, with its gold, hidden at its point; the enums round it
  list the `egol` and the Tree of Life. Once the Tree dies the mine is shown and listed again. Before this, every
  enumerator listed hidden units (`t_entangled_mine_enum.c`, issue #769).
- **Area queries skip Locust units.** In `tools/parity/probes/jass-groups.j`, the Footman given `Aloc` was absent from
  range and rectangle results. `OfPlayer` and `OfType` still found it, and area queries still found corpses (#1967).
- **Rectangles take the strict interior.** A unit centre on any edge is outside and a zero-width or zero-height
  rectangle is empty. Range queries include the exact radius and use centre-to-centre distance. The same probe found
  units at 499 and 500 with a radius of 500 and excluded the unit at 501 (#1969, `t_group_enum_area.c`).
- The filter is evaluated with each candidate as `GetFilterUnit()`; a null boolexpr accepts every candidate. It runs on
  the calling thread's own VM state, without a copy of the VM per candidate
  ([boolexpr filters](https://github.com/saschb2b/open-work-work/blob/dev/games/warcraft-3/jass-native-coverage.md#boolexpr-filters)).
- **Type and player filters visit the initial candidates newest first.** A unit keeps its creation rank after movement
  and ownership transfer. The engine sorts by the edict lifetime serial so a newly reused slot takes its new rank.
  An accepted unit enters the destination before the next callback. A unit a callback creates can enter the next
  query. Automatic additions still insert in edict order, which preserves the measured uniform player and type
  results and the mixed Footman type result. Explicit group operations still run during the callback.
  The [Lost Temple controls](https://github.com/saschb2b/open-work-work/issues/2035) distinguish these results from
  the unresolved general mixed membership order and area visitation.
- **Explicit groups can visit identical unit types in either direction.** On Lost Temple, add four Footmen
  tagged by creation rank in the order 3, 1, 4, 2. In 1.29.2, `FirstOfGroup` and `ForGroup` started at 1
  and visited 1, 2, 3, 4 for units created at initialization. At 0.5 seconds the same group kept that order,
  even after clearing and rebuilding it with those units. Four new Footmen created in that timer visited
  4, 3, 2, 1, including after removing and readding 1. Separate runs at the same coordinates reproduced the
  two directions by moving only the setup into the timer. The time of the query alone cannot explain this.
  Neither a fixed creation sort nor reversing insertion matches both. The engine visits explicit members in
  insertion order. Reproduce the five differences with
  `python3 tools/oww.py parity tools/parity/probes/group-order-timing.j --record --timeout 60`.

No stock script relied on appending: Blizzard.j enumerates into fresh groups or calls `GroupClear` before reusing
one (`PauseAllUnitsBJ`, `GetUnitsOfTypeIdAll`). `wc3_group_enum.*` in `games/warcraft-3/game/tests/t_group_enum.c`
covers all ten natives in both engine shards.

## Why the registry is dynamic

The original Open Work Work registry used `level.groups[MAX_GROUPS]` with `MAX_GROUPS == 1024`. Reusing `DestroyGroup` holes fixed ordinary temporary-group churn, but real Blizzard campaign JASS can intentionally or accidentally retain more than 1024 group handles.

Prologue02 provides a concrete compatibility case. `Trig_Shaman_Acquired_Conditions` runs every 0.50 seconds and contains:

```jass
CountUnitsInGroup(GetUnitsOfPlayerAndTypeId(udg_AP1_Player, 'oshm')) > 0
```

The authored function does not set `bj_wantDestroyGroup` and does not call `DestroyGroup`, so each false poll leaves the group returned by `GetUnitsOfPlayerAndTypeId` live. `Trig_Subgroup_Event` independently creates another group on its 1.00-second poll path. Runtime diagnostics showed roughly 502 live groups from each trigger before the old 1024-slot registry failed.

Do not special-case these map functions, auto-destroy arbitrary `CountUnitsInGroup` arguments, or merely raise a fixed `MAX_GROUPS`. The compatible model is a growable handle registry that still recycles explicitly destroyed slots. Warsmash follows the same broad model: its `CreateGroup` native allocates new `UnitGroup` objects with increasing handle IDs rather than enforcing a 1024-group table.

Each `ggroup_t` grows a member-pointer array as units are added, so a group can hold every live unit on the map. This matters for campaign scripts that build a combined group from several player groups: a fixed 256-member array silently truncated UndeadX06's intro hide group, leaving some nearby creeps visible.

UndeadX06 also calls Blizzard.j's `PauseAllUnitsBJ(true)` before unpausing its three cinematic actors. That helper loops from player slot 0 to `GetBJMaxPlayerSlots()`. The native must return all 16 slots, including Neutral Hostile (slot 12); returning 12 left those creeps unpaused, so they could keep attacking while hidden. The intro regression exercises the stock wrapper against a Neutral Hostile unit. Group objects are still allocated only as handle ordinals are exposed, and the growable handle table starts at `JASS_GROUP_INITIAL_CAPACITY` and doubles as needed.

## Leak diagnostics

Set `wc3_group_debug 1` to retain non-persistent ownership diagnostics for live JASS groups. Diagnostics are allocated in a parallel growable side table only when debugging is enabled; normal gameplay does not pay that per-slot metadata cost.

The side table records the immediate creator, active JASS call chain, and trigger ordinal. Pointer-table expansion emits `WC3_GROUP_DEBUG grow old_capacity=... new_capacity=... highwater=...`, which is the expected confirmation when a map legitimately passes the former 1024-handle boundary. `DestroyGroup` records a matching free and clears that slot's metadata. If a real allocation failure occurs, Open Work Work emits one `WC3_GROUP_DEBUG allocation-failed` summary followed by grouped `WC3_GROUP_DEBUG chain ...` lines with live, allocated, freed, outstanding, trigger, and call-path counts. There is no longer a synthetic `registry is full` failure at 1024 groups.


## Save/load

JASS `group` handles serialize as stable ordinal IDs in the dynamic pointer table. The save stream writes the complete prefix through `level.num_groups`; each record persists `inuse`, `num_units`, and entity-index membership. Destroyed holes remain present so later live handle ordinals do not shift.

Load first ensures that the pointer table contains the saved number of stable group objects, then restores each group's live flag and counted entity-index membership before the JASS VM snapshot resolves group handle IDs. Member storage is allocated to fit the saved count. `G_SaveJassHandle()` and `G_LoadJassHandle()` use `G_JassGroupIndex()` / `G_JassGroupByIndex()` rather than pointer arithmetic because the group objects are no longer contiguous.

Save format version 13 introduced the group registry outside the inline `level_fields` schema and writes it explicitly. Version 140 changes each group record to store a dynamic member count followed by that many entity indexes; older saves are intentionally rejected by the exact-version guard. Later format changes are documented in [Save/Load](save-load.md). Runtime creation has no 1024-style handle ceiling; the save reader/writer separately rejects more than 65,536 group ordinals as a corrupt/oversized-save safety bound.

## Verification

Regression coverage should include:

- repeated allocate/destroy cycles thousands of times without growing beyond one reusable slot;
- more than 1024 simultaneously live groups, including stable handle IDs above the former limit;
- JASS `CreateGroup` -> `DestroyGroup` returning the slot to the allocator;
- `GroupClear` keeping a live handle;
- JASS enumeration and a `ForGroup` aggregation callback retaining more than 256 members;
- Blizzard.j `PauseAllUnitsBJ` pausing Neutral Hostile units in slots above the 12 active player slots;
- save/load retaining dynamic membership above 256 members;
- save/load retaining live group identity and membership while rejecting destroyed handles.

### Prologue02 subgroup diagnostics

With `+set wc3_quest_debug 1`, trigger ordinals 208-213 emit `WC3_SUBGROUP` lines for definitions, registrations, enable/disable transitions, direct evaluation/execution, and dispatcher matches/results. Use these together with `wc3_group_debug 1` when diagnosing future campaign script behavior.

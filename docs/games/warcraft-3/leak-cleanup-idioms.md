# Leak cleanup idioms

Nearly every custom map cleans up after itself the way emjlr3's tutorial "Triggers - Memory Leaks and Custom Scripts"
teaches: `DestroyGroup` after a pick, `RemoveLocation` after a point, `DestroyTrigger(GetTriggeringTrigger())` in a
run-once trigger, `DestroyEffect(AddSpecialEffect(...))`, a dummy caster with an expiration timer, text tags that
fade by themselves. Many other maps never clean up at all. 1.29.2 plays both kinds without an error; this page holds
what it does for each idiom, what this engine does and the test that pins it.

The rule behind every row: **a destroyed handle is dead.** Natives given it do nothing and return zero, `false` or
`null`; it stays equal to every variable that holds it and unequal to every handle made after it, even one that
takes its slot. 1.29.2 assigns IDs across object types. A replacement group had an ID five higher in the
Lost Temple probe, which created four intervening objects.

## The idioms

Measured on 1.29.2 with `tools/parity/probes/leak-cleanup.j` (see [Measuring](#measuring)). Tests are in
`games/warcraft-3/game/tests/t_leak_cleanup.c` (`wc3_leak_cleanup.*`) unless named otherwise.

| Idiom | 1.29.2 | Here | Test |
|---|---|---|---|
| `DestroyGroup` after `ForGroup` / GUI "Pick every unit", `RemoveLocation` of the point | both dead; `ForGroup` on the dead group picks nothing, the point reads 0, 0 | the same | `picked_group_and_point_are_destroyed_after_forgroup` |
| A destroyed group, then `CreateGroup` | the new group is not equal to the old handle, its id is old + 5, a dead group picks 0 units | the same; before group lifetimes (December 2026) the new group took the old slot and the old variable named it (adds and picks reached the new group) | `destroyed_group_is_not_the_group_made_after_it`, `group_lifetimes_survive_a_save` |
| `GroupAddUnit` on a destroyed group | **ends 1.29.2 with an error dialog** (found by bisecting the probe) | does nothing | `destroyed_group_is_not_the_group_made_after_it` |
| `RemoveLocation` on a location another variable still holds | both read 0; a new location is not equal to it | the same | `removed_location_is_removed_for_every_variable` |
| `DestroyForce` | the force holds no player and takes none | the same; before, the force kept its players | `every_destroy_native_takes_a_dead_or_null_handle` |
| `RemoveRect` | center and corners read 0 | the same; before, the rect kept its bounds | `every_destroy_native_takes_a_dead_or_null_handle` |
| `DestroyLightning`, `DestroyTextTag`, a second destroy, a `null` handle | nothing happens, no error | the same | `every_destroy_native_takes_a_dead_or_null_handle` |
| `DestroyTimer` on a running timer, and from its own callback | the callback never runs again; a self-destroying periodic timer fires once | the same | `timer_destroyed_running_or_from_its_callback_fires_no_more` |
| `DestroyGroup` of the group `ForGroup` is walking, from its callback | the walk visits all 3 units | the same: `ForGroup` walks a copy | `group_destroyed_inside_its_own_forgroup` |
| Run-once trigger: `DestroyTrigger(GetTriggeringTrigger())`, actions after it | runs once, the actions after it run | the same | `run_once_trigger_destroys_itself_while_it_runs` |
| `DestroyEffect(AddSpecialEffect(...))`; an array of effects destroyed after 2 s | models with or without Death can draw after same-frame destruction | Death plays when present, otherwise same-frame point art plays its initial sequence once, and the five array-held effects are reclaimed after explicit destruction | `effect_destroyed_at_once_plays_its_death_and_is_freed`, `wc3_effect_destroy_same_frame.*` |
| Dummy caster with a timed life | Stock Sorceress casts Slow with 2 s but dies before casting with 0.01 s. A zero cast point lets her cast immediately in both cases. | Zero cast point matches all three timers below (#2258). | `dummy_caster_casts_before_its_expiration_timer`, `instant-dummy.j` |
| Text tags: `SetTextTagPermanent(false)` + lifespan versus `DestroyTextTag` | both free the tag's slot of 100; a full pool returns `null` | the same since #2260 | `wc3_texttag_expiry.*` ("Text tag lifetime" in [multiboard and texttag](multiboard-and-texttag.md)) |
| A map that never cleans up | plays on, no cap | plays on; 100,000 locations and 10,000 groups leaked at once | `leaked_locations_and_groups_keep_playing` |

## Same-frame point effects

In the locked-camera 1.29.2 probe for [#2257](https://github.com/saschb2b/open-work-work/issues/2257), four effects
were created and destroyed in one callback at 3.0 s. A second row was left alive until 13.0 s. Thunder Clap
Caster has only a usable Stand, and Holy Bolt Special Art and Stampede Missile Death have only Birth. All three
show art immediately in the destroyed row. Flame Strike Target has Death and first shows its Death art about
1.2 s after destruction. The bright parts of each effect finish at different times.

The retail X-coordinate reads remained at the placement point for all four destroyed effects at +5.00 s and
returned zero by +5.25 s. Their numeric handle IDs were still readable. In Open Work Work the position reads
follow the live edict, including while its final sequence plays. Exact retail visual tails and coordinate
lifetime remain separate from the initial playback rule.

## How a dead handle is told apart

`jass_checkhandle` returns NULL for a dead handle, so a native given one does what it does with `null`. Each kind of
handle ends its own way (`games/warcraft-3/jass/jdo.c`):

- **Handles the VM owns** (locations, rects, forces, ...: `API_ALLOC`) are marked `invalid` by
  `jass_destroyownedhandle`. `RemoveRect` and `DestroyForce` did not mark theirs and only emptied the object.
- **Light handles** (groups, units, timers, text tags) record the host's serial when pushed
  (`G_JassHandleSerial` in `script/handle_serial.c`, given the type the handle was pushed with: only a `group` is looked up as a group, since some light handles are encoded values, not pointers), and `jass_handleended` compares it with the object's current
  one. Handle equality compares the numbers, the pointer and the serial. A group's serial is `ggroup_t.serial`: 1 for a new slot,
  one more each time `G_AllocJassGroup` gives the slot out again, `~serial` while the slot is free
  (`core/g_utils.c`). It is not saved: a load rebuilds the groups and the script's handles together, so both start
  over at the same lifetime.

All JASS agent handle families (units, items, destructables, timers, groups, locations, triggers, forces, rects,
effects, dialogs, buttons, multiboards, multiboard items, leaderboards, quests, quest items, regions, fog
modifiers, hashtables, gamecaches, sounds, camera setups, timer dialogs, item pools, boolexprs, trigger
conditions/actions, and events) receive a public ID from one `0x100000+` creation counter
([#1917](https://github.com/saschb2b/open-work-work/issues/1917)). A retired handle held in a script variable
retains that ID without access to the old object or its replacement, including across save/load. A hashtable entry
retains it too, but [loads as null](hashtables.md#when-an-entry-loads-as-null). Once no variable or entry names a
destroyed object, [the next one gets its ID](handle-numbers.md#when-a-number-is-used-again), so a map that cleans up
keeps its IDs low. An integer that kept the old ID can then find the new object's data.
Non-agent graphical pools (`texttag` 99..0, `lightning`, `weathereffect`,
`image`, `ubersplat`, `terraindeformation`) stay outside `0x100000+`. Covered by `wc3_jass_handle_ids.*`.

## Leaking costs

Measured with `tools/oww.py tick` (debug build, 2,650 ticks, two runs each) on Lost Temple with a probe spliced in
whose periodic 0.1 s timer makes 200 locations and 20 groups (each enumerating the units within 512 of the last
location) and then leaks them, removes and destroys them, or does nothing. By the last tick the leaking run holds
530,000 locations and 53,000 groups.

| Script | JASS ms per tick, p50 of the first sixth | p50 of the last sixth |
|---|---:|---:|
| none | 0.00 | 0.00 |
| leaks every handle | 1.15, 1.44 | 1.27, 1.32 |
| cleans up | 1.14, 1.39 | 1.17, 1.22 |

Leaking costs no time: the script's share of the tick stays flat while the handles pile up, and is the same as the
cleaning script's. Leaked handles cost memory only (a `jassref_t` and the object). `--profile` on the leaking run
puts no handle-table function in the top of the tick (`group_enum_matches`, the enumeration itself, is 4 %
self time). The whole tick was noisy in these runs (the machine's load was 37 on 16 CPUs), so compare only the JASS
column. To repeat, pack a probe with `prepare` in `tools/oww_parity.py` into a map under `HOME/warcraft-3/Maps` and run:

```bash
python3 tools/oww.py tick Maps/leak-leak.w3m --home build/tickleak/home --debug --runs 2 [--profile]
```

### A script that cleans up keeps its size

What the values that name one object share is a `jassref_t`, counted by those values. The last one frees it
(`jass_freeref` in `jdo.c`), and with it the object when the VM owns that. Until December 2026 that held only for
the VM's own objects. The record of a host's object (a unit, player, group, timer or trigger) stayed behind each time
a native returned one, however well the map cleaned up. Measured on Lost Temple (release build, the process's
resident memory once a second) with a 0.02 s timer that passes units and points through variables, arguments, arrays
and a hashtable 200 times and makes and removes 200 locations and 5 groups:

| Run | Memory at the start | Memory at the end |
|---|---:|---:|
| before, 160 s of game time | 477 MiB | 813 MiB, growing by 2 MiB each game second |
| now, 160 s | 474 MiB | 501 MiB |
| now, 610 s | 472 MiB | 500 MiB, the same for the last 500 s |

`wc3_jass_handle_memory.*` counts the allocations that 200 more runs of a function leave, for each way a script gets
or passes a handle. It has to be none.

## Measuring

For #2258, clone `hsor` as `h000` with Locust and Slow, no model, zero cast point
and zero backswing. Two 1.29.2 runs and the native replay agreed on all 12 rows.
All orders succeeded and `Bslo` was present inside the issuing trigger and at 4 s.
The 2 s and 0.01 s dummies were dead then. The 0 s dummy still had 325 life.
Generate the unit override locally before running the probe.

```sh
python3 -c '
from pathlib import Path
from struct import pack
fields = [(b"ucpt", 1, pack("<f", 0)), (b"ucbs", 1, pack("<f", 0)),
          (b"uabi", 3, b"Aloc,Aslo\0"), (b"umdl", 3, b".mdl\0")]
unit = pack("<III4s4sI", 2, 0, 1, b"hsor", b"h000", len(fields))
Path("build/instant.w3u").write_bytes(unit + b"".join(pack("<4sI", k, t) + v + b"h000" for k, t, v in fields))'
python3 tools/oww.py parity tools/parity/probes/instant-dummy.j --import war3map.w3u=build/instant.w3u --record
```

```bash
python3 tools/oww.py parity tools/parity/probes/leak-cleanup.j --record   # 1.29.2 through tools/oww.py retail, and ours
```

The probe writes `PROBE ...` lines with `Preload`. A probe that touches a destroyed group with `GroupAddUnit` stops
1.29.2 before the first line is written; bisecting the probe's functions (halving the calls `Probe_Start` makes)
found it.

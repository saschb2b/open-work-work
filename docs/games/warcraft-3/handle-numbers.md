# Handle numbers

Which number `GetHandleId` gives each object in 1.29.2, where the count starts, what uses up a number and when a number
goes to another object. The contract that all agents share one sequence is in
[custom-map-script-contracts.md](custom-map-script-contracts.md).

Maps depend on the exact numbers. Random Farm TD 0.47a makes a location in a 0.00 s trigger and, at 0.80 s, compares
its number with 1050546 (`0x100000 + 1970`). On any other number it fades the screen to black and never back
([#2897](https://github.com/saschb2b/open-work-work/issues/2897)).

## The sequence

Measured in 1.29.2 on Lost Temple and Booty Bay with `tools/parity/probes/handle-numbers.j`.

| Step | Numbers |
|---|---|
| Blizzard.j's globals (4 timers, 3 groups) | `0x100000` + 1 to 7 |
| `config` | from + 8 |
| A player | its number comes when the script first uses it, in the same sequence |
| Placed trees and other destructables | after `config` and before `main`, in `war3map.doo`'s order |
| `main` and everything later | the number [that came free last](#when-a-number-is-used-again), else the next one |

Destructables with flags 3 in `war3map.doo`, the ones outside the playable area, are no script objects and take no
number: 3177 of Lost Temple's 4459 placements are numbered and 1408 of Booty Bay's 1411. Doodads and start locations
take none.

Ours numbered players first, then every placement before `config`, so all later numbers were wrong.
`G_NumberPlacedObjects` (`handle_ids.c`) now runs after `G_RunMapConfig`. The map reader puts each placement in front
of the last, so it walks the entities backwards to get the file's order.

## What a call takes

Every constructor takes one number. These took none in ours and now take one each:

- `TriggerRegisterGameEvent` for the tournament and victory events, `TriggerRegisterPlayerAllianceChange`,
  `TriggerRegisterFilterUnitEvent`
- `CreateTrackable`, `TriggerRegisterTrackableHitEvent`, `TriggerRegisterTrackableTrackEvent`
- `CreateDefeatCondition`, `CreateUnitPool`

Of these the alliance change event [fires](load-events.md#alliance-changes) and the filtered unit events
[do too](event-filters.md). The other events never do and the objects do nothing yet. Only their numbers are right.

`CreateBlightedGoldmine` takes one number, not two. `GetUnitRallyPoint` returns null, and takes none, for a unit that
has no rally point ([rally points](rally-points.md)).

A native called once for every machine takes one number for what each machine makes, as 1.29.2 takes for the local
player's: `GetCameraTargetPositionLoc`, `GetCameraEyePositionLoc`, and `Location` or `Rect` given a camera coordinate.
Ours runs such a call once per player and took one number in each run, 16 for one call. Now each player's run gives
its objects the numbers the first run gave its objects of the same type, in the same order (`jassLaneIds_t`, `jdo.c`).

## When a number is used again

Measured with `handle-reuse.j`, `handle-reuse-when.j`, `handle-reuse-globals.j` and `handle-reuse-events.j` in
`tools/parity/probes/`. Ours never used a number again.

A number has one count: 1 for its object and 1 for each variable, argument, array element and hashtable entry that was
set to it. At 0 it is free, and the next object made gets the number that came free last.

| What happens | What it does to the count |
|---|---|
| A variable, array element or hashtable entry gets another value, or the entry is removed or flushed | its 1 goes at once, so the next object of the same function can get the number |
| A function returns | its arguments' go. A local that was not set to null keeps its 1 for the rest of the map, also when the function returned it. That is the leak map makers know |
| An object is destroyed | its own 1 goes at the next whole 5 ms of the clock after the call. A second call on the same handle changes nothing |
| `DestroyEffect` | the same, 5 s later |
| The last variable of a living object is set to null | the object keeps its own 1, so nothing gets the number |

What several calls ended at one step comes free in the order of the calls. Removed units come after that, each just after
the items it carried, and the events and conditions of destroyed triggers come last (`hashtable-ended.j`).

A flush can free many numbers at once. Its order is [that of the table's chains](hashtables.md#in-which-order-a-flush-lets-go).
An entry can also outlive the object it names, and [the load gives null](hashtables.md#when-an-entry-loads-as-null) then.

These end more or less than the object they are given:

| Call | Whose numbers come back |
|---|---|
| `DestroyTrigger` | the trigger's, then its events' and its conditions'. Not its actions' |
| `TriggerRemoveAction`, `TriggerRemoveCondition`, `TriggerClearConditions` | the actions' and conditions'. `TriggerClearActions` gives none back |
| `DialogClear`, `DialogDestroy` | the buttons', then the dialog's |
| `DestroyQuest` | its items', never the quest's own |
| `DestroyBoolExpr` | the expression's, also that of `And`, `Or` and `Not`. `DestroyCondition` and `DestroyFilter` give none back. After any of the three, the next `Condition` or `Filter` of that function is a new object |
| `RemoveUnit` | the unit's and those of what it carries |
| `KillUnit`, a timed life | the unit's when its corpse is gone, never a Hero's |
| An item's last charge | the item's. A tome that was picked up and a killed item or tree never give theirs back |
| `KillSoundWhenDone`, `StopSound` | none |

An event about a unit, item, tree or region outlasts it: its number comes back with its trigger's. The number of
`TriggerRegisterTimerExpireEvent`, `TriggerRegisterDialogEvent` and `TriggerRegisterDialogButtonEvent` never does.
Neither a group nor an event holds the number of its unit.

A thread holds the number of its trigger and of its event's trigger unit until it ends. So a trigger that destroys itself
and then waits gives its number back after the wait. A thread that it starts with `ExecuteFunc` holds them too. The expired
timer, the region, the order's target, the killer and the item of an event are not held.

### Globals with a first value

1.29.2 does not count what a `globals` block sets. `timer t = CreateTimer()` leaves only the timer's own 1. The first time
the script sets `t` to something else, that takes it and the next object gets the number of a living timer. A variable or
an entry that copied `t` counts as usual.

Blizzard.j declares `bj_lastStartedTimer` so. When a map starts its first timer with `CreateTimerBJ`, the event that
`TriggerRegisterTimerExpireEventBJ` makes for it right after gets the number of Blizzard.j's own timer. Random Farm TD's
1970 depends on it. Ours read 1971.

An object that lost its number so goes on, but the script cannot reach all of it any more:

| Object | After it lost its number |
|---|---|
| Timer | never expires |
| Region | its enter event never fires |
| Trigger | still runs. `GetTriggeringTrigger()` has a new number |
| Player | has a new number at its next use |

## How it is counted

`jassNumber_t` (`jass_api.h`) is a number with its `life`, how many objects have had it. Every handle value carries one,
so a value that names a number's former object does not count for the next one.

- The VM counts its values (`jass/jnumber.c`): `jass_copy` holds, `jass_setnull` drops and `jass_deletelocals` leaves the
  count of a local that was not nulled. `jass_finishassign` does not count what a `globals` block sets. The
  [return-bug table](custom-map-script-contracts.md) is ours, so it counts nothing.
- `script/handle_reuse.c` keeps the counts, the free numbers and the destroyed objects that wait for their step.
  `G_AllocJassObjectId` gives a number. Every destroy native calls `G_EndJassNumber`, or `jass_destroyownedhandle` for an
  object that the VM owns. That also sets from when on hashtables give null for the object (`gone_at`).
  `G_JassNumberSlot` (`handle_ids.c`) says where an object keeps its number.
- `jass_holdthreads` gives a sleeping thread its hold when its trigger or unit goes.

## Still different

- When a global with a first value still names an object that is gone, 1.29.2 lets it name the number's next owner, and
  setting it to null takes 1 from that owner's count. A living object can lose its number by that. Ours lets such a
  value name nothing (`wc3_handle_reuse.a_stale_global_does_not_touch_the_next_owner`).
- Until 16 ms into the map 1.29.2's steps are at 6, 11 and 16 ms. Ours are at 5, 10 and 15 ms.
- Corpses go at our 0.1 s frames, so their numbers come back up to 0.1 s later. Those that go together give them back in
  the order of the entity slots, in 1.29.2 in the order of the deaths.

## Saves

`level.player_script_ids` keeps the players' numbers since version 294 of the [save](save-load.md). The counts, the free
numbers and the ones that wait for their step are in it since version 324, and `gone_at` since version 325.

## Tests

`wc3_handle_id_start.*`, `wc3_jass_handle_ids.*`, `wc3_jass_handle_ids_lanes.*` and `wc3_handle_reuse.*`. For another map,
`python3 tools/oww.py parity handle-numbers --ensure --stock Maps/NAME` measures the first two sections there.
`handle-reuse-when` runs for about two minutes and needs `--timeout 240` to record.

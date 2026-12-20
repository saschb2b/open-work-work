# Handle numbers

Which number `GetHandleId` gives each object in 1.29.2, where the count starts and what uses up a number. The contract
that all agents share one sequence is in [custom-map-script-contracts.md](custom-map-script-contracts.md).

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
| `main` and everything later | the next number for each object made |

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

## Still different

- 1.29.2 gives the number of a destroyed object whose variables are all null to a later object, last freed first. Ours
  never reuses a number.

## Saves

`level.player_script_ids` keeps the players' numbers. It is in the [save](save-load.md) since version 294.

## Tests

`wc3_handle_id_start.*`, `wc3_jass_handle_ids.*`, `wc3_jass_handle_ids_lanes.*`. For another map, `python3 tools/oww.py parity handle-numbers --ensure
--stock Maps/NAME` measures the same rows there.

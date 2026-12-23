# Unit types marked as a building that can walk

A map can mark a unit type with a speed as a building (`ubdg`, `isbldg` = 1) or give a stock building a speed (`umvs`).
LegoWars Classic 42o has both: the Lesser Graveyard, a hovering Demolisher marked as a building, and the Siege Tower, a
Guard Tower with speed 10. 1.29.2 lets both walk. Here every building type kept to its place, so neither could be
moved (#3245). Measured in 1.29.2 on (4)LostTemple.w3m, December 2026.

```sh
python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/moving-building.j            # orders, walk, who is in the way
python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/moving-building-footprint.j  # the cells a footprint holds
python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/moving-building-others.j     # stacks, sites, follow, combat
python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/moving-building-work.j       # construction, upgrade, training
python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/moving-building-held.j       # orders it cannot carry out
python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/no-footprint-build.j         # where one without a footprint is built
```

`input-moving-building.j` with `input-moving-building.txt` (card, clicks, boxes, groups) and
`input-moving-building-ground.txt` (ground texture, shadow, fog) are [input probes](../../retail-measurement.md).

## What decides whether it walks

A speed above 0, as for every other unit. `IsUnitType(u, UNIT_TYPE_STRUCTURE)` stays true, `Amov` has level 1, and the
card has Move, Stop, Hold Position and Patrol, with Attack for an armed one. Without speed the type takes Stop only. No
stock building has a speed except the Ancients, whose speed is for their [uprooted form](race-mechanics.md#the-root-order).

With LegoWars' own `war3map.w3u` both of its types walk here as in 1.29.2, and none of its 35 other building types takes
a Move in either. The Siege Tower goes at 10, below the 25 of a building, because its own maximum is 10
([limits](unit-stat-modifiers.md#movement-speed-and-its-limits)).

| Movement type and footprint (`upat`) | 1.29.2 |
|---|---|
| `foot`, `hover` and the like, no footprint | Walks and turns as a unit. Others walk round it, as round a unit, also when its speed is 0. `CreateUnit` puts two on one point beside each other |
| `fly`, no footprint | Flies. Ground units pass below |
| None, no footprint | Walks straight through everything, as every [unit without a movement type](empty-unit-fields.md#the-way-without-pathing) |
| None or `fly`, with a footprint | Walks off its footprint, which [stays behind](#what-stays-where-it-was-made) |
| `foot`, with a footprint | Takes every order, turns to its point and never leaves its own footprint. A Footman type and a Barracks dropped a Move and an Attack-Move after 0.2 to 0.4 s and kept a Patrol. A Guard Tower type kept them all; why is not known, and here it drops them too |

## What stays where it was made

The footprint, the ground texture and the building shadow belong to the place, not to the walking building.

- The cells stay closed at the old place and open at the new one. `SetUnitPosition` moves all three along. Death and
  `RemoveUnit` open the cells at once, and the texture fades out in about 6 s.
- A melee attacker hits it from the edge of the footprint it left: a Footman did from 380 away. Here too, but only where
  the attacker's way to the building meets that edge. Otherwise it walks on to the building.

## Work holds it

| State | Move order in 1.29.2 |
|---|---|
| Under construction | Refused |
| Upgrading | Refused. Taken as soon as the upgrade is done |
| Training | Refused. A unit trained during a walk ends the walk |

A right click on the ground sets the rally point of a producer, also of one that can walk.

## The rest

- A type without a footprint, `upat` "_", can be ordered anywhere: on ground closed to building or walking, on a Farm, a
  paused enemy or a tree. Its builder begins if it gets there, so on open ground and on ground closed to building alone.
  Ours refused all but open ground (#3252, `G_EvaluateBuildPlacementPolicy`).
- The player's other buildings can be placed on one that can walk: it gives way as a unit does.
- An idle armed one walks to the enemy it acquires.
- A follow of it goes on after the arrival, as one of a unit does. A follow of a standing building ends there.
- Selection, control groups and the minimap treat it as a building.
- An enemy's that walks off in the fog stays drawn where it was last seen. Here it is no longer drawn once it steps out
  of sight, as a known building is drawn where it is, which would give its way away
  ([#3249](https://github.com/saschb2b/open-work-work/issues/3249)).

## In the engine

- `games/warcraft-3/game/units/moving_building.c` holds the rules: `G_BuildingTypeStays` (no speed, or an Ancient) gives
  a type `AI_IMMOBILE` at its spawn, `G_UnitStandsFast` adds a building at work, and `G_BlocksByFootprint` tells the
  buildings others meet at their footprint from those they meet as a unit.
- The first step hands the footprint, the ground texture and the shadow to an edict of its own
  (`left_footprint_think`), which the router treats as it does a destructable's. It is no unit and goes with its owner.
  A snapshot holds only entities with a model, a sound or an event, so it has the building's model at alpha 0.
- A save names no footprint, as the unit types do. `G_RestoreFootprints` reads them again after a load. Before, no
  building blocked any way in a loaded game, stock ones included.

Tests: `games/warcraft-3/game/tests/t_moving_building.c`.

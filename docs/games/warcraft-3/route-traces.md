# Routes traced against 1.29.2

Open Work Work's router is its own ([pathfinding](pathfinding.md)), so its routes were traced against 1.29.2 on stock
melee maps (December 2026, #594). Up to the goal they match; arrival, group orders, structure placement and
unreachable points differ, each with its issue below.

## Running it

```bash
python3 tools/parity/route_probe.py build
python3 tools/parity/route_probe.py oww
python3 tools/oww.py retail build/parity/routes/routes-lt.w3m --result routes-lt.txt --timeout 310
python3 tools/parity/route_probe.py compare build/retail/routes-lt.txt build/parity/routes/oww/routes-lt.txt
```

- `build` splices `tools/parity/probes/routes.j` into a copy of each map's `war3map.j` (`maptool -script`), into
  `build/parity/routes/`: `(4)LostTemple.w3m` as `routes-lt.w3m`, `(2)EchoIsles.w3x` as `routes-echo.w3x`. The map's
  own triggers are dropped; no map copy is committed.
- The probe removes non-structures from every slot through `bj_MAX_PLAYER_SLOTS`, sets the fastest game speed
  and gives its orders at fixed game seconds. Through
  `Preload` it records each probe unit's position every 0.1 s (when it moved more than 1), each order's point, and at
  a scene's end each unit's place, `GetUnitCurrentOrder` and life. Intermediate scenes write `routes-<map>-part.txt`
  so the runner waits for the last scene. `PreloadGenEnd` writes `routes-<map>.txt` to
  `CustomMapData` ([Preload files](preload-files.md)); a line reads `PROBE t=<s> <scene> <P|O|E|B|S> <unit> ...`.
- `oww` plays both copies hidden in Open Work Work with a private home in `build/parity/routes/oww-home` and copies the
  traces to `build/parity/routes/oww/`. For Echo Isles use `routes-echo.w3x` and `routes-echo.txt` above.
- `compare` prints for each unit and order the seconds to come within 300 of the point, the seconds to its last move,
  the path length, the end point and the widest distance between the two paths; for each group given one order, how
  far its end points lie from their centre on average; for each structure, where it stands.
  It reports a dead unit and fails the comparison. Older traces lack life and cannot distinguish death from arrival.

## Scenes

| Scene | Map | Units and orders |
|---|---|---|
| s1 | (4)LostTemple | A Footman from each start location to the centre, where the Fountain of Health stands |
| s2 | both | 12 Footmen in a 3x4 block, 72 apart, by `GroupPointOrder`: out of LostTemple's start-0 base and back; on (2)EchoIsles, which has no ramps (every base is on one cliff level), from the start-0 base to the south island |
| s7 | (2)EchoIsles | The same block, each Footman ordered on its own |
| s3 | (4)LostTemple | A Footman (collision 31) and a Knight (32) through a 64-wide gap between two rows of Farms, and both round a row's corner |
| s4 | (4)LostTemple | A Peasant behind a tree line, into a forest, into an enclosed pit and into deep water |
| s5 | (4)LostTemple | Two groups of eight crossing, 2400 apart, by `GroupPointOrder` |
| s6 | (4)LostTemple | 24 Farms, Ziggurats and Lumber Mills created off the 64 grid |

`CreateUnit` snaps a structure in 1.29.2, so the Farm rows of s3 are placed on multiples of 64; a first run that asked
for a 32-wide gap got none.

## What matches

- **Route and speed.** Up to 300 from the point the paths are the same length within 1% (means of 6861 and 6851 in s1,
  4986 and 4982 in s2 on EchoIsles, 4999 and 4979 in s7) and take the same time within a second (s1: 26.2 and 25.4 s).
- **The order after arrival.** `GetUnitCurrentOrder` reads 0 for every stopped unit in both games
  ([#683](https://github.com/saschb2b/open-work-work/issues/683)).
- **Gaps and corners.** Neither game lets the Knight through the 64 gap: both walk round the row (3082 and 3031
  units). The Footman's walk through it and both corner walks end within 21 units of each other.
- **Pit.** With the camp cleared, the Peasant walks southwest first. Taking the
  [shared route around the pit](pathfinding.md#wc3-mover-owned-retained-routes-patch-2) cut the walk from
  4366 units in 23.0 s to 3582 in 19.1 s, against 3580 in 19.4 s in 1.29.2.
- **Trees.** Behind a tree line and into a forest, both games end within 16 units of each other.
- **Arrival.** Once within 300 of a crowded point, a unit stops 1 to 4 s later in 1.29.2 and 1.0 to 2.4 s later in
  Open Work Work ([arriving at a crowd](move-crowd-arrival.md), issue
  [#681](https://github.com/saschb2b/open-work-work/issues/681)).
- **Crossing groups.** Up to 300 from their points the two groups of eight walk 2253 units on average in 1.29.2 and
  2327 in Open Work Work, at most 2418 and 2646 ([groups crossing](group-crossing.md),
  [#686](https://github.com/saschb2b/open-work-work/issues/686)).
- **Group orders spread.** After a group order the 12 Footmen end 224 from their centre on average in 1.29.2 and 225
  in Open Work Work; the groups of eight in s5 184 and 183 against 194 and 206
  ([how a group order spreads](group-order-spread.md), [#682](https://github.com/saschb2b/open-work-work/issues/682)).
  Ordered one by one: 86 against 117.
- **A block converging on one point.** The 12 Footmen come within 300 of the point after 21.9 s on average in 1.29.2
  and 22.3 s in Open Work Work ordered one by one (s7), 20.7 s in both by `GroupPointOrder` (s2):
  [walkers standing aside](move-yield.md) and a group's
  [wait for a straggler](formation-movement.md#waiting-for-a-straggler)
  ([#718](https://github.com/saschb2b/open-work-work/issues/718)).
- **Structures snap.** All 24 structures of s6 stand where 1.29.2 put them: a Farm (4x4 cells) asked for at
  (-3560, -3256) at (-3520, -3200), a Ziggurat (6x6) asked for at (-3152, -2928) at (-3168, -2912), and a Lumber Mill
  whose snapped place overlapped unbuildable ground at (-3936, -2656) from (-3968, -2560)
  ([where CreateUnit puts a structure](create-structure-snap.md), [#684](https://github.com/saschb2b/open-work-work/issues/684)).

## Checking the original endpoints

The original s4 probe cleared only slots 0 to 15. On this copy of Lost Temple, Neutral Hostile is
[slot 24](reforged-maps.md#player-slots). Replaying the full sequence with life recorded reproduced both early
endpoints in 1.29.2. The pit Peasant at (-2261.3, 324.3) and the shore Peasant at (1803.0, -6734.7) both had
**zero life**. The two tree orders ended with 220 life each. See the [shore controls](move-unreachable-goal.md#the-shore)
and [remaining square cases](move-unreachable-goal.md#open) for [#685](https://github.com/saschb2b/open-work-work/issues/685).

Clearing all slots before s1 left all four Peasants alive with full health and order zero at second 192.
The water paths measured 1241 units in 1.29.2 and 1240 here. The pit endpoints were 13 units apart,
though the walks to them were 3580 and 4366 units respectively.

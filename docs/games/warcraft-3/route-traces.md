# Routes traced against 1.29.2

Open Work Work's router is its own ([pathfinding](pathfinding.md)), so its routes were traced against 1.29.2 on stock
melee maps (December 2026, #594). Up to the goal they match; arrival, group orders, structure placement and
unreachable points differ, each with its issue below.

## Running it

```bash
python3 tools/parity/route_probe.py build
python3 tools/parity/route_probe.py oww
python3 tools/parity/route_probe.py compare RETAIL/routes-lt.txt build/parity/routes/oww/routes-lt.txt
```

- `build` splices `tools/parity/probes/routes.j` into a copy of each map's `war3map.j` (`maptool -script`), into
  `build/parity/routes/`: `(4)LostTemple.w3m` as `routes-lt.w3m`, `(2)EchoIsles.w3x` as `routes-echo.w3x`. The map's
  own triggers are dropped; no map copy is committed.
- The probe removes the map's units, sets the fastest game speed and gives its orders at fixed game seconds. Through
  `Preload` it records each probe unit's position every 0.1 s (when it moved more than 1), each order's point, and at
  a scene's end each unit's place and `GetUnitCurrentOrder`. `PreloadGenEnd` writes `routes-<map>.txt` to
  `CustomMapData` ([Preload files](preload-files.md)); a line reads `PROBE t=<s> <scene> <P|O|E|B|S> <unit> ...`.
- `oww` plays both copies hidden in Open Work Work with a private home in `build/parity/routes/oww-home` and copies the
  traces to `build/parity/routes/oww/`. Retail plays the same copies under Wine as in
  [pathing footprint](pathing-footprint.md#measured-in-1292); its trace is in that prefix's
  `Documents/Warcraft III/CustomMapData/`.
- `compare` prints for each unit and order the seconds to come within 300 of the point, the seconds to its last move,
  the path length, the end point and the widest distance between the two paths; for each group given one order, how
  far its end points lie from their centre on average; for each structure, where it stands.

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
- **Gaps and corners.** Neither game lets the Knight through the 64 gap: both walk round the row (3082 and 3208
  units). The Footman's walk through it and both corner walks end within 21 units of each other.
- **Trees.** Behind a tree line and into a forest, both games end within 16 units of each other.

## What differs

- **Arrival** ([#681](https://github.com/saschb2b/open-work-work/issues/681)). Once within 300 of an occupied or
  crowded point, a retail unit walks 220 to 430 units more and stops 1 to 4 s later. Open Work Work's units walk 2800
  to 4400 more, until the scene ends: Move's near-goal settle only takes a unit within a step and its radius of the
  goal, which the outer units of a crowd never reach.
- **Group orders spread** ([#682](https://github.com/saschb2b/open-work-work/issues/682)). After a group order the
  12 Footmen end 224 from their centre on average in 1.29.2, out to 320 and not in the block's shape; ordered one by
  one, 86. Open Work Work: 102 and 94, since `GroupPointOrder` gives every unit the same point. The groups of eight in
  s5: 184 and 183 against 78 and 91.
- **The order after arrival** ([#683](https://github.com/saschb2b/open-work-work/issues/683)). `GetUnitCurrentOrder`
  reads 0 for every stopped unit in 1.29.2 and 851986 (`move`) in Open Work Work.
- **Structures snap** ([#684](https://github.com/saschb2b/open-work-work/issues/684)). 1.29.2 keeps the corners of
  the footprint on the 64 grid, rounding the centre up: a Farm (4x4 cells) asked for at (-3560, -3256) stands at
  (-3520, -3200), a Ziggurat (6x6) asked for at (-3152, -2928) at (-3168, -2912). A Lumber Mill whose snapped place
  overlapped unwalkable ground was moved to (-3936, -2656) from (-3968, -2560). Open Work Work keeps the asked point.
- **Unreachable points** ([#685](https://github.com/saschb2b/open-work-work/issues/685)). Into the pit, retail stops
  after 7.6 s and 1369 units, 916 from the point; Open Work Work walks 5237 units and is still walking at 30 s. Into
  deep water: 2.3 s and 401 units against 6.9 s and 1240. Retail does not end at the closest reachable point.
- **Crossing groups** ([#686](https://github.com/saschb2b/open-work-work/issues/686)). Up to 300 from their points,
  the two groups of eight walk 2253 units on average in 1.29.2 and 3022 in Open Work Work.

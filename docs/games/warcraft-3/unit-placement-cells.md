# Where CreateUnit puts a unit next to units

`CreateUnit` and `SetUnitPosition` keep a walking unit off the other walking units by their squares of 32-unit
pathing cells, not by their collision circles. The squares are the
[footprint classes](pathing-footprint.md#the-rule) that static pathing already uses:

| Collision | Square |
|---|---|
| 0-15 | the unit's own cell |
| 16-31 | its own cell and the ones west, south and south-west |
| 32-47 | one cell round its own |
| 48 and up | two cells west and south, one east and north |

A spot of the [free-spot search](custom-map-compatibility.md#footmen-frenzy) is free when the mover's square there
shares no cell with a standing unit's square. Squares that only touch do not block.

## Measured in 1.29.2

December 2026, `tools/parity/probes/zero-collision-cells.j` (batch letters in brackets):

- **Collision 0 still takes a cell.** Ten Peasants of collision 0 made on (0,0) take the point and then the first
  ring's cells, one each. Ten more on (10,10), off the grid, start in the second ring (P, Q). The cell is the one
  holding the position, so a unit on (0,0) holds the cell to its north-east. A unit of another owner holds its cell
  too (R).
- **Collision 16 and 31 take two cells by two.** Ten stock Footmen (16), or ten Ghouls (31), made on one point take
  every other cell: the second goes to (-16,-48) from the point, where circles put it beside the first (W, O).
- **The mover's square counts too.** Beside a cell a zero-collision Peasant holds, a Footman asked for a point 4 below
  the cell keeps the point (its square lies south and west). A Ghoul asked for a point 15.25 east of the cell, or 12
  east and 12 north of its north-east corner, is moved (Z). A Ghoul made on the Peasant takes the cell south of it, its square
  touching the held cell (H).
- **What holds no place:** a unit with Ghost (`Agho`), Ghost (Visible) (`Aeth`) or Locust (`Aloc`), whatever its
  collision: ten made on one point all stay there (G, V, F, E, L).
  The stock Shade has Ghost, so stock Shades stack (S). The mover's own Ghost does not matter: a Shade made on a
  Peasant moves off it (N).
- **Movement type None** (#964) leaves the cell free. Ten Knights with `umvt` cleared and collision 0 all
  stay on the same point (K). A Peasant created on such a Knight keeps the point too (M).
- **What still holds:** `SetUnitPathing(u, false)` keeps the square held (U).

Wintermaul DV 4 sets its Shades' collision to 0 and clears their abilities, so they have no Ghost. Issue
[#703](https://github.com/saschb2b/open-work-work/issues/703) saw its waves as one dot per lane on the minimap. Its
first wave is 490 Shades from 14 spawns, created in one frame at 62 s:

| | Distinct spots | Largest stack | Same spot as 1.29.2 |
| --- | --- | --- | --- |
| 1.29.2 | 490 | 1 | |
| Circles (before) | 14 | 35 | 14 |
| Squares | 490 | 1 | 480 |
| Squares on one cliff level (now) | 490 | 1 | 490 |

With squares alone, 10 Shades differed: the last five of each east spawn went to the ring's east column at x=5072.
That column is the top of a ramp, on the next cliff level down
([#968](https://github.com/saschb2b/open-work-work/issues/968), [the cliff level](#the-search-keeps-to-one-cliff-level)).

## The search keeps to one cliff level

The free-spot search takes no cell whose cliff level differs from that of the point it starts from. The level of a
spot is its nearest terrain corner's. A requested point that is free is kept on any level.

December 2026, `tools/parity/probes/free-spot-cliff-level.j` in Wintermaul DV 4's own script. A ramp runs east of
its east spawn (4960,-592): terrain corner x=4992 is cliff level 2, x=5120 level 1, and the height falls 8 every 16
units from x=5008. `GetTerrainCliffLevel` read 2 up to x=5040 and 1 from x=5056, so it rounds to the nearest
corner. Ours floors to the corner below
([#1076](https://github.com/saschb2b/open-work-work/issues/1076)); the search rounds as 1.29.2 does.

- **Pile A**, twelve Shades made on (5040,-592), 48 east of the level 2 corner, took the cells round it in ring
  order but skipped every cell at x=5072. Such a cell is 16 lower than the point. The cells at x=5008, also 16 off
  in height but on level 2, were taken.
- **Pile B**, on (5072,-592), level 1, skipped every cell at x=5040 and took the ring's east side and then ring 2.
- **Pile C**, on flat level 4 ground, took the rings in order.
- One Shade made on (5072,-592) or (5104,-592) with no other unit there stayed on its point.

The rule is `G_UnitFitsAt` (`games/warcraft-3/game/g_spawn.c`), and its test `t_free_spot_cliff_level.c` stacks piles
A and B on a test map with a cliff edge.

## In the engine

`G_CanRepositionUnitAt` (`games/warcraft-3/game/g_spawn.c`) asks `gi.BoxEdicts` for the units near a spot, three
cells wider than the mover's circle, since units link by their circles. For two units, `G_UnitSquaresOverlap`
compares `G_FootprintBox` squares built from `CM_FootprintCells` (`server/sv_routing.c`), the same classes static
pathing uses. Cells are counted from the map's minimum corner.

Not measured yet, so still circles: an item placed off a unit, and a unit off a structure's collision circle (a
structure also holds its pathing footprint in the static map). Flying units use the same squares among themselves;
1.29.2's air placement is not measured.

Tests in `games/warcraft-3/game/tests/` include `t_zero_collision_cells.c` and `t_no_movement_type.c`.
The latter applies the map edits to a Footman because the fixture has no Knight row.

## What still differs

- **Walking.** 1.29.2's Shades crowd each other on the way: the left lane's median advanced about 50 units a second
  between 65 s and 120 s, at a move speed of 200, in heaps of 5 to 8. Ours walk through each other at full speed: at
  75 s the lane's median is at y=-2056, 1.29.2's at y=4092
  ([#969](https://github.com/saschb2b/open-work-work/issues/969)).
- **Order timing.** In 1.29.2, ten stock Shades given `IssuePointOrder` "attack" one by one walk as two stacks 21
  units apart, because two start a frame late; here they walk as one stack. "move" gives one stack in both games, and
  one `GroupPointOrder` spreads them into a formation in both (`zero-collision-walk.j`).

Burbenog TD, the map in #703, sends Dogs of collision 16. Its minimap colours were fixed by
[#824](minimap-markers.md#ordinary-contact-colours).

## Running it

`zero-collision-cells.j` runs on a flat map with the collision of the Peasant, the Shade and the Knight set to 0 and
the Knight's movement type set to none; its header lists the batches.

```sh
D=$(python3 -c "import sys; sys.path.insert(0,'tools'); import oww; print(oww.data_dir())")
build/bin/maptool -newmap -data "$D/War3.mpq" -data "$D/War3x.mpq" -save flat.w3x
build/bin/maptool -objects flat.w3x -data "$D/War3.mpq" -data "$D/War3x.mpq" \
    -obj 'ushd.ucol=0' -obj 'hpea.ucol=0' -obj 'hkni.ucol=0' -obj 'hkni.umvt=' -save flat-col0.w3x
build/bin/maptool -script flat-col0.w3x -data "$D/War3.mpq" -data "$D/War3x.mpq" \
    -j tools/parity/probes/zero-collision-cells.j -save cells.w3x
python3 tools/oww.py retail cells.w3x --result cells.txt
```

Our side runs the same map with `+map Maps/cells.w3x` and writes `cells.txt` to `CustomMapData`. Each row reads
`PC <batch> <n> x=.. y=..`.

Wintermaul was measured with its own script plus two additions. A "unit enters the playable map" trigger writes each
Shade's spot with `Preload`, and the difficulty dialog stays hidden (it pauses a single-player game). The map defeats
Player 0 at 111 s, so the dump ends before that. Retail waits at the loading screen's "press any key", so the run
needs a `--driver` that clicks (512,605) every few seconds (`oww_clicks.Clicker`).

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
| Squares (now) | 490 | 1 | 480 |

The 10 that differ are the last five of the two east spawns. We put them in the ring's east column at x=5072. 1.29.2
skips that column, though the map's pathing (`war3map.wpm`) marks it walkable and no doodad or placed unit stands
there ([#968](https://github.com/saschb2b/open-work-work/issues/968)).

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

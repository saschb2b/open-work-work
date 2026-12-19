# Pathing footprint size classes

How many 32-unit pathing cells a ground or air mover needs free, measured against 1.29.2 for #403.

## The rule

Every static pathability test (`is_pathable_node_*_for_radius_cells_flags` in `server/sv_routing.c`) asks whether a
square of pathing cells is free. `footprint_cells()` gives its side from the mover's collision, in the classes 1.29.2
uses:

| Collision | Cells | Square, relative to the mover's own cell |
|---|---|---|
| 0-15 | 1 | its cell |
| 16-31 | 2 | its cell and the ones west, south and south-west |
| 32-47 | 3 | one cell round it |
| 48 and up | 4 | two cells west and south, one east and north |

An even square reaches one cell further west and south than east and north. `radius_cells` in that file holds this
side, not a radius. Before #403 the square was a ring of `ceil(collision / 32)` cells round the mover's cell (3x3 for
collision 1..32, 5x5 up to 64), so a collision-20 mover stood a cell further from a wall than in 1.29.2. A circle of
collision 31 on two cells pokes 15 units into the next cell east or north; 1.29.2 lets it (it stopped at y 496 under a
wall at 512).

Every search that takes a mover size uses the same square: point-order destinations
(`CM_ClosestPathablePointForRadiusFlags`), move-time steps (`CM_PointIsPathableForRadiusFlags`), routing fields and
the bounded A*, connected regions, footprint approach points, and `CreateUnit`/`SetUnitPosition`'s free-spot search
(`G_FindUnitUnstuckPosition`), which also keeps a placed unit's square off other units' squares
([where CreateUnit puts a unit next to units](unit-placement-cells.md)). A structure walks the same 32-unit rings
round its snapped centre, snaps each cell to the build grid and tests its footprint there
([where CreateUnit puts a structure](create-structure-snap.md)).

Return Resources' innermost ring (`CM_FindInnerApproachPointToFootprintForRadius`) ranks a cell by the closest cell
of the mover's whole square to the building, not by its own cell. Ranked by its own cell, the innermost cells of an
even square all lay on the building's south and west faces, and a worker coming from the north-east walked round the
hall (`wc3_movement.gold_return_reselects_footprint_edge_after_displacement`).

## Measured in 1.29.2

Three runs of `Warcraft III.exe -window -graphicsapi OpenGL2 -loadfile <map>` under Wine (GE-Proton, a private
prefix, Xvfb), with the results written by `PreloadGenEnd` to the prefix's
`Documents/Warcraft III/CustomMapData/`. `tools/oww.py retail` runs this now
([measuring retail](../../retail-measurement.md)). The test map, made with `maptool -newmap`, `-objects` (sixteen custom
footmen with `ucol` 8 to 64) and `-script`, creates a Forcewall (`Dofw`, 90 degrees) at (-640, 640), which blocks
[-1024, -256) x [512, 768).

Point orders (`IssuePointOrder(u, "move", ...)` to a point just inside the wall, read 7 s later; collision 8, 20, 40
and 48 on the left and right, every listed collision below and above):

| Collision | Below the wall | Above | Left | Right |
|---|---|---|---|---|
| 8, 12, 15 | 496 | 784 | -1040 | -240 |
| 16, 17, 20, 24, 28, 31 | 496 | 816 | -1040 | -208 |
| 32, 33, 40, 47 | 464 | 816 | -1072 | -208 |
| 48, 63, 64 | 464 | 848 | -1072 | -176 |

Every stop is a cell centre, or up to 16 units short of it on the side the mover came from, where it ends its walk.

`CreateUnit` and `SetUnitPosition` at (-640, 530), in the wall's bottom row: collision 8, 16 and 20 at (-624, 496),
the first ring's first cell; 32 and 48 at (-656, 464), the second ring's. With the old 3x3 square collision 16 and 20
would have gone to the second ring.

## Model and selection circle

The footprint also affects where a ground unit appears (#2516). On flat terrain at 1024×768,
create the unit at (0, 0), then use `SetUnitPosition` to move it to (261, 5) and centre the camera
on each point. Both engines report those exact coordinates. In 1.29.2 the model and circle move
together when only the collision changes. The offset persists away from the cell corner.

| Unit | Stock collision | Retail circle x | Edited collision | Retail circle x |
|---|---:|---|---:|---|
| Footman | 31 | 483–522 | 32 | 492–531 |
| Priest | 16 | 483–522 | 15 | 492–531 |
| Archer | 32 | 492–531 | 48 | 483–522 |

Both positions give the same spans. The bottom is y 336 for even footprints and 328–329 for odd
ones. Count pixels near the unit with G > 100 and G more than 42 above R and B.

`CL_GamePositionModel` (`WC3_PositionModel` in `common/build_grid.h`, which the game also uses for [art on the
unit](ability-and-item-effects.md#size-and-place-on-a-unit)) centres the render copy on the footprint. Its extra cell to the west and south
puts the centre half a cell in each direction from the interpolated position, without snapping it.
`V_PositionEntity` applies this once per sample, including cached moving frames. Buildings, units above
ground and water-supported rings keep their original positions. The snapshot still drives orders and
`CL_AddBuildingPlacementGrid`. The unshifted interpolated XY in `ground_origin` keeps boundary tint,
minimap contacts, support queries and area targeting at the game position.

On TFT Lost Temple, run `input-cards.j` with `s2`, `s5`, `s96` and 1.4 seconds per stage. Footman and
Priest now span x 483–522, bottom 344 at 1024×768 (retail 483–521, 343), and 613–649, bottom 323
at 1280×720 (retail 613–649, 322). The Archer stays at 492–531 and 621–658 respectively.

Run the [flat map recipe](move-unreachable-goal.md#running-it) through `-jassgen` with output
`build/gen.w3x`. Use the same data folder `D` for the collision control.

```sh
P=tools/parity/probes
build/bin/maptool -objects build/gen.w3x -data "$D/War3.mpq" -data "$D/War3x.mpq" \
  -obj hfoo.ucol=32 -obj hmpr.ucol=15 -obj earc.ucol=48 -save build/edited.w3x
for map in gen edited; do
  python3 "$P/input-probe.py" "$P/input-anchors.j" "$P/input-anchors.txt" --stock "$PWD/build/$map.w3x" --timeout 150
  cp -r build/parity/input-anchors "build/anchors-$map"
done
```

## Not matched yet

1.29.2 ranks the free cells for a blocked point order by their distance from the **target's cell centre**, and in a
tie keeps the side the mover comes from. Ordered to the wall's centre line (-640, 640), whose cell centre is 656,
collision 8 and 40 went over the wall to the nearer cell above (784, 816) even from below; collision 20 and 48, whose
two cells lie equally far, stayed on their side. A target on a cell boundary keeps the target's own cell (x -640 gave
-624). Our search measures from the exact point and keeps the lower-left cell of a tie. Measuring from the cell
centre in `closest_pathable_node_flags` sent a crowd of workers ordered to one tree onto the same cell
(`wc3_lumber_crowd.group_ordered_to_one_tree_reaches_chop_range`), because a unit escaping blocked ground
(`move_egress_begin`) uses the same search from its own position; the tie rule needs the mover's position, which the
query does not take.

## Tests

`games/warcraft-3/game/tests/t_footprint_classes.c` holds the measured cells, the free-spot search, and Pokemon
Defense FINAL's lane 3 (epicwar 153487), whose collision-20 creeps now walk into the leak rect `Qr` under its
Forcewall instead of stopping at y 2512, one cell below it.

# Where CreateUnit puts a structure

Where `CreateUnit` (and every native that ends in `unit_create`: `CreateUnitAtLoc`, `BlzCreateUnitWithSkin`,
`CreateUnitByName`) places a structure, measured in 1.29.2 on a flat map and on (4)LostTemple (December 2026,
[#684](https://github.com/saschb2b/open-work-work/issues/684)). Open Work Work now places it the same way; before, it
kept the asked point exactly. A player's build order snaps its centre by the same step 1 (`G_SnapBuildingPoint`, `G_PlaceCreatedStructure`
and the client's build ghost all call `WC3_SnapBuildPoint` in `games/warcraft-3/common/build_grid.h`,
[measured](#build-orders)) but never searches: a spot that does not fit is refused by its own
placement check ([building construction](building-construction.md)).

## The rule

1. **Snap.** Each axis of the asked centre is truncated toward zero to a multiple of 64. On an axis whose path texture
   is an odd number of 64-unit steps wide (6 or 10 texels: Ziggurat, Lumber Mill) it then moves 32 further from zero,
   so the footprint's corners stay on the 64 grid; 0 counts as positive. A Farm (4x4) asked for at (-1016, 1087) stands
   at (-960, 1024), a Ziggurat (6x6) at (-992, 1056), a Ziggurat asked for at (0, 0) at (32, 32).
2. **Fit.** The footprint fits where every used texel's 32-unit cell is clear of the type's `preventPlace` and carries
   its `requirePlace` (UnitBalance, or UnitUI), and no ground unit's collision circle reaches into the footprint's
   rectangle. Another structure blocks through the cells its footprint stamps unbuildable; footprints that only touch
   do not block. Every stock structure prevents "unbuildable" only, so unwalkable but buildable ground keeps a Farm;
   Undead structures but the Necropolis also require "blighted". A flyer does not block, nor does a unit with
   "Does Not Block Buildings". A used texel is any texel that stamps anything, blue-only ring texels included
   (`WC3_PathTexelUsed`, `games/warcraft-3/common/build_grid.h`, shared with the build order's check). A Gold Mine's
   `16x16Goldmine.tga` is an 8x8 red and blue centre inside a four-texel blue ring; until #1787 only texels with the
   file's red were checked (`color32_t.b`), so a created mine's ring could lie on unbuildable ground.
3. **Search.** When the snapped centre does not fit, the unit free-spot search's 31 rings of 32-unit cells round it
   are walked ([pathing footprint](pathing-footprint.md)): each ring from its south-west corner east along the south
   row, north up the east column, west along the north row and south down the west column, testing each cell after
   its step. A cell is snapped to the build grid as the request was (step 1), and the first one whose snapped
   footprint fits is taken ([#2125](https://github.com/saschb2b/open-work-work/issues/2125)). Because the snap
   truncates toward zero, the order of the 64-unit spots this yields turns with the quadrant: north of y 0 a Farm boxed
   in on every side goes first to (-64, -128) on the second ring, south of it and east of x 0 to (64, 128), south of it
   and west of x 0 to (128, -64), and on y 0 east of x 0 to (-128, 64). At (0, 0) the order is (0, -64), (64, -64),
   (64, 0), (64, 64), (0, 64), (-64, 64), (-64, 0), (-64, -64).
4. **Cliff level.** A cell on another cliff level than the snapped request, read at its nearest terrain corner, does
   not fit, as in the unit search ([#968](unit-placement-cells.md)). On (4)LostTemple's unbuildable high ground round
   (1472, -1664) no Barracks site on that level lies in reach, so 1.29.2 kept a Barracks, a Lumber Mill, an Altar and a
   Town Hall where they were asked, even a second Barracks on a first; only a Farm and a Scout Tower found a site there.
5. **Search limit.** The last ring's cells lie 992 from the request; snapped toward zero they reach a site 1056 away
   from a request at 32 but not one 1056 away from a request at 2080 ([#1077](#the-last-ring-in-1292)). A structure
   with no fitting spot keeps its snapped centre.

`G_PlaceCreatedStructure` (`games/warcraft-3/game/units/g_create_structure.c`) does this in `unit_create` before the
structure spawns, so its own footprint is not baked under the search. The ring walk is `G_WalkFreeSpotRings`
(`games/warcraft-3/game/core/g_spawn.c`), shared with the unit search. The test is
`games/warcraft-3/game/tests/t_create_structure_snap.c`, with the boundary cases in `t_create_structure_spot_limit.c`
and the quadrant order and cliff level in `t_create_structure_ring_order.c`.

## A building that a script moves

`SetUnitPosition` and `SetUnitPositionLoc` put a standing building where `CreateUnit` would put a new one of its type.
Its own footprint does not count, and the point is first brought inside the map. `SetUnitX` and `SetUnitY` put it exactly
where the script says, on top of another building too
([#3143](https://github.com/saschb2b/open-work-work/issues/3143)). Ours treated it as a unit: it stood off the build grid,
or on the first free 32-unit cell, across its neighbour's footprint.

From `tools/parity/probes/building-set-position.j` on an empty map, 64 rows, of which 61 match now and 13 did before:

| What is moved | Where 1.29.2 puts it |
| --- | --- |
| Farm, Barracks, Town Hall, Haunted Gold Mine, Gold Mine, Necropolis to (1016, -1087) | (960, -1024) |
| Lumber Mill to the same point | (992, -1056) |
| Farm to (640, 640), (704, 640) and (768, 640), a Farm standing at the first | (576, 512), (768, 576), (768, 640) |
| Farm to (-640, -640), a paused Footman standing there | (-512, -704), and the Footman stays |
| Barracks at (640, 640) by 64, then by 128 on both axes | (704, 704), (768, 768) |
| Tree of Life, rooted and uprooted, a paused Farm, a hidden Farm | as the Farm |
| Farm to (90000, 640), beyond the edge | (3264, 1408), ours (3264, 1344) |

The other two rows that differ are Ziggurats, which look for a place on the Blight that the rows before them left.
`G_PlaceMovedStructure` (`games/warcraft-3/game/units/g_create_structure.c`) lifts the building's footprint and asks
`G_PlaceCreatedStructure`. Tests: `python3 tools/oww.py test wc3-engine 'wc3_move_structure.*'`.

## Measured

| Scene | What | 1.29.2 | Rows that match now |
| --- | --- | --- | --- |
| grid | Farm, Ziggurat, Lumber Mill, Barracks, Town Hall at offsets 0 to 63 from a multiple of 64, both signs | the rule's snap | 90 of 90 |
| zero | Farm and Ziggurat near 0; Necropolis, Haunted Gold Mine, Gold Mine, Guard Tower | the same snap for every type | 11 of 11 |
| blocked | a 128x128 unbuildable patch on each side of a Farm and a Lumber Mill | the rule's ring order | 11 of 11 |
| kind | the centre patch unwalkable only, then unbuildable only | stays, then moves to (-64, -128) | 2 of 2 |
| building | a Farm beside a Farm at (0, 0) | (64, 0) goes to (128, -64), (128, 0) stays | 2 of 2 |
| unit, units | a Footman at 0, 70, 90 and 100 from the Farm's centre, a Gryphon Rider at 0 | moves while the circle reaches in, the flyer does not block | 6 of 6 |
| a to d | a night elf melee start beside a Gold Mine, four layouts | Tree of Life 448 to 480 from the mine, mine entangled | 4 of 4 |
| s6 of the [route traces](route-traces.md) | 24 Farms, Ziggurats and Lumber Mills on (4)LostTemple | snapped, a Lumber Mill moved off a cliff | 24 of 24 |

Four "zero" rows are Ziggurats. In 1.29.2 they went to Blight that the grid scene's Ziggurats had left about 1000
away, although each was removed the moment it was created. Open Work Work lays that first step of Blight too
([#768](https://github.com/saschb2b/open-work-work/issues/768)) and reads it over the four tiles round its corner, so a
Ziggurat fits on it ([#932](https://github.com/saschb2b/open-work-work/issues/932); the test's
`a_blight_structure_goes_to_blight` is that row). The grid scene's Lumber Mills, made on the same spots in the same
frame, keep it: a removed Ziggurat still counts as a living Blight source until the frame ends
([#984](https://github.com/saschb2b/open-work-work/issues/984),
[Blight](blight.md#blight-dispel-keeps-a-living-sources-blight)).

### The last ring in 1.29.2

`tools/parity/probes/create-structure-limit.j` leaves exactly one buildable footprint. This prevents a Ziggurat's
own Blight changing the next trial. Run it on the generated flat map with `route_probe.splice` without a map name,
then `python3 tools/oww.py retail MAP --result spot.txt`. The probe requests a structure from each cardinal and
diagonal direction at 14 through 18 steps. Change the four probe globals to repeat these runs. Each coordinate
applies to both axes.

| kind | centre | size | blight | Requests that reached the site on ring 16 |
| --- | ---: | ---: | ---: | --- |
| uzig | 1056 | 6 | 1024 | west, south and south-west |
| uzig | 32 | 6 | 0 | west, south and south-west |
| uzig | -992 | 6 | -1152 | east, north and north-east |
| hhou | 0 | 4 | unused | all eight |

All reached the site on rings 14 and 15. None reached it on 17 or 18. The negative Blight point paints
corner -1024 because of [the cast in SetBlightPoint](blight.md). These observations fit the 31 rings of 32-unit
cells: the last ring's cell 992 east of a request at 32 lies at 1024 and snaps to the site at 1056, while the nearest
last-ring cell of a request at 2080 lies at 1088 and snaps to 1120. That explains why the Ziggurat in `create-dispel-grid.j` stays at (2080, 2080) even though a Ziggurat
near zero can reach the same patch ([#1077](https://github.com/saschb2b/open-work-work/issues/1077)).

### Build orders

A peasant's `IssueBuildOrderById` at an off-grid point, on walkback.w3m in 1.29.2, started its construction at the
point step 1 gives (December 2026, [#1645](https://github.com/saschb2b/open-work-work/issues/1645)). Open Work Work
floored instead, so every order at a negative coordinate stood one step lower; the client's build ghost
(`CL_AddBuilding` in `client/cl_view.c`) floored the same way and now truncates too. The test is
`games/warcraft-3/game/tests/t_build_order_snap.c`.

| Structure | Ordered at | 1.29.2 | Floored (before) |
| --- | --- | --- | --- |
| Farm | (-2696, -5672) | (-2688, -5632) | (-2752, -5696) |
| Farm | (-2808, -5560) | (-2752, -5504) | (-2816, -5568) |
| Altar of Kings | (-2752, -5632) | (-2784, -5664) | (-2720, -5600) |
| Scout Tower | (-2720, -5600) | (-2688, -5568) | (-2752, -5632) |
| Farm | (3816, 5736) | (3776, 5696) | the same |
| Altar of Kings | (3776, 5696) | (3808, 5728) | the same |

### Gold Mines by the edge of buildable ground

### The ring order and the cliff level (#2125)

`tools/parity/probes/create-structure-walk.j` runs on (4)LostTemple (`python3 tools/oww.py parity
tools/parity/probes/create-structure-walk.j --record`). Until #2125 the search walked rings of 64-unit grid steps
with no cliff test: it found the mirror spot of 1.29.2's south of y 0, and moved a Barracks asked for on the high ground
round (1472, -1664) about 700 down the cliff. Scratch probes for the same change, all matching after it:

| Probe | What | Rows |
| --- | --- | --- |
| struct-reach | Farm and Barracks in unbuildable squares of half-size 128 to 1024 round (2496, -1920) | 16 |
| struct-fine | a Farm boxed in on a 256 grid over the whole map: the first spot of ring 2 per site | 305 |
| struct-sides | a patch east, west, north, south or over a Farm at sites in each quadrant | 60 |
| struct-pairs | two ring-1 sites carved into an unbuildable square, at six sites | 156 |
| barracks-grid | Barracks and Farm on a 64 grid round (1472, -1792) | 98 |
| site-zone | two Barracks on the same point on a 128 grid round the high ground | 255 |

On flat open ground a single unbuildable cell anywhere under a Barracks' 12x12 texture moved it (struct-texels), so
the fit reads the whole texture as step 2 says; the high ground keeps big structures only because no site on its level
is in reach.

`tools/parity/probes/create-mine-edge.j` creates a Gold Mine at each (4)LostTemple start plus eight offsets of up to
1500. With the ring checked, 31 of the 32 placements matched 1.29.2, and with only the centre checked, 14. Since the
cell walk and the cliff-level test (#2125) all 32 match: the mine asked for 1100 north-east of start 0 had gone 12 rings
toward the start, down off its level, where 1.29.2 kept it one ring from the request
([#2150](https://github.com/saschb2b/open-work-work/issues/2150)).

## Not matched yet

- **Not measured:** Naga structures in
  shallow water (the player's build check exempts them; this one does not), and a structure on a build-on target (a
  Haunted Gold Mine without a mine stands where it snapped in both games).

## Running it

`tools/parity/probes/structure.j` holds the scenes. It is spliced into the flat map as the
[unreachable-point probe](move-unreachable-goal.md#running-it) is (`structure.j` for `unreachable.j`, result
`structure-flat.txt`). A `C` line is one structure created and removed again: type, asked point, placed point. `B`
names the patch of the next line, `A` and `U` a structure or unit left standing for the next lines, `M` a gold mine and
the night elf start beside it, `N` a unit within 900 of that mine 4 s later. Pair the `C`, `A` and `U` lines of the two
traces by order and compare the last two numbers.

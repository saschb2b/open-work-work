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
3. **Search.** When the snapped centre does not fit, rings of 64-unit steps round it are walked in the order of the
   unit free-spot search ([pathing footprint](pathing-footprint.md)): each ring from its south-west corner east along
   the south row, north up the east column, west along the north row and south down the west column, testing each spot
   after its step. The first spot that fits is taken: (0, -64), (64, -64), (64, 0), (64, 64), (0, 64), (-64, 64),
   (-64, 0), (-64, -64), then the second ring from (-64, -128).
4. **Search limit.** A structure searches at most 16 rings of 64. On each axis, truncate the candidate centre
   toward zero to a multiple of 64. It must be within 1024 of the snapped request. A structure with no fitting
   spot inside this limit keeps its snapped centre. Walking units still search 31 rings of 32.

`G_PlaceCreatedStructure` (`games/warcraft-3/game/units/g_create_structure.c`) does this in `unit_create` before the
structure spawns, so its own footprint is not baked under the search. The ring walk is `G_WalkFreeSpotRings`
(`games/warcraft-3/game/core/g_spawn.c`), shared with the unit search. The test is
`games/warcraft-3/game/tests/t_create_structure_snap.c`, with the boundary cases in `t_create_structure_spot_limit.c`.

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
corner -1024 because of [the cast in SetBlightPoint](blight.md). These observations fit the per-axis limit
above. At site 1056 the grid coordinate is 1024. It lies 992 from a request at 32, but 1056 from one at
2080. That explains why the Ziggurat in `create-dispel-grid.j` stays at (2080, 2080) even though a Ziggurat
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

`tools/parity/probes/create-mine-edge.j` creates a Gold Mine at each (4)LostTemple start plus eight offsets of up to
1500. With the ring checked, 31 of the 32 placements match 1.29.2. With only the centre checked, 14 matched.

## Not matched yet

- **Lost Temple start 0, (1100, 1100):** 1.29.2 puts the mine one ring from the request. Open Work Work puts it 12 rings
  toward the start (#2150).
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

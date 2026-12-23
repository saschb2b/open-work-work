# Where a computer builds

Where 1.29.2's AI puts a structure that a script asks for with `SetProduce`, measured on a flat map (#1414).
`G_BotBuildNearTown` in `games/warcraft-3/game/ai/g_bot.c` passes the centre and the free workers to
`G_BotOrderBuilding` in `g_bot_site.c`. Run `python3 tools/oww.py test wc3-engine 'wc3_bot_*'` for
the order, tie, route and occupancy checks.

## The rule

1. **Centre.** The point halfway between the town's hall and its gold mine (`G_BotTownMine`). A town with no mine
   uses its own origin. A `ShiftTownSpot` spot replaces the centre ([town spot](ai-upgrade-costs-and-town-spot.md)).
2. **Walk.** Visit the centre first. Walk the 32-unit path cells breadth first, adding neighbours west,
   southwest, northwest, east, southeast, northeast, south and north. Each raw offset enters the queue once.
   The offset order can be shared by all requests.
3. **Snap.** Apply [the structure's snap](create-structure-snap.md) to each point and test each resulting
   site on its first visit. A Farm truncates toward world zero on the 64 grid. An Altar of Kings stands
   another 32 away from zero on each axis. Snapping the centre before the walk loses the order of ties.
4. **Clearance.** Reject sites inside a rectangle around each structure. The left and bottom edges belong
   to the rectangle, the right and top edges are free. Each half-width is half the standing footprint
   plus its AI placement radius. Use the same rule for height.
5. **Route.** Estimate a trip from the unsnapped centre to the site. Try sites reached within 15 queue
   removals first. Keep the others in walk order for a second pass.
6. **Worker and ground.** Check actual reachability from the worker using `CM_StaticRegionForRadius`.
   Check the ground and the footprint again when issuing the order. The town can prefer a site that
   this worker cannot use.

`ai/g_bot_route.c` also estimates [woodcutting trips](player-ai-gathering.md#the-woodcutting-list).
It takes a local copy of terrain no-walk cells and the solid parts of live footprints. A blue
building margin counts for clearance but admits walkers. On the 64 grid an aligned 512-unit square
is a single node until an obstacle splits it into quarters, recursively down to one cell. Enter an
edge from its low end first when it splits. Try south, east, north and west, then open corners.
The first entry point into each square stays fixed for that trip. A woodcutting trip takes an entrance
of one cell. A site search and [the way to an enemy](player-ai-enemy-targets.md#the-way-on-foot) take
one of two: the cells east, north and north-east of it are free as well, without those that 1.29.2
takes for granted from the square left, and at the end of an edge the way round the corner is open
too (`br_rooms`, 0x8a2ed0 to 0x8a5200).

The priority is the cost so far plus the estimate to the goal, truncating each Euclidean segment
at 24 units per cell. Equal priorities rise on insertion and the right child wins ties on removal.
Count superseded entries against the budget. The visited squares, queue and occupancy copy last
only for this search. Worker movement uses the ordinary route finder.

Read `UnitData.slk` with `python3 tools/oww.py data slk UnitData hwtw pathTex buffType buffRadius`.
The radius is in 32-unit path cells. An ordinary building without a radius gets six cells.
When both the existing and requested buildings have type `buffer`, the measured margin is five cells.
The search itself extends 50 cells from the centre on each axis.

| Standing structure | Half footprint | Radius in cells | Clearance in world units |
|---|---:|---:|---:|
| Town Hall | 256 | 8 | 512 |
| Gold Mine | 256 | 7 | 480 |
| Farm | 64 | 6 | 256 |
| Barracks | 192 | 9 | 480 |
| Altar of Kings | 160 | 9 | 448 |
| Scout Tower | 64 | 15 | 544 |
| Scout Tower beside another tower | 64 | 5 | 224 |

Place one building at (256,1792), then at (-256,1792). Ask for a Farm at `ShiftTownSpot(0,1792)`.
A Farm there gave x = -64 and 0, a Scout Tower -320 and 320, a Barracks -256 and 256.
The tower and Farm share a 4×4 path texture. A Scout Tower request beside another tower gave
x = 0 on both sides. An Altar request beside the Farm gave x = -32 and 32. The requested size
changes snapping and legal placement, while the standing building determines clearance.
See `t_bot_site_clearance.c`. In repeated trials stop the builder and return it to its original
position after each order so it cannot start construction during a later trial.

Check the blocker's actual position before comparing AI orders. Replacing a Ziggurat after
half a second moved its successor from (-288,1824) to (-160,1696) in Open Work Work (#2726).
This also happened without workers or orders. The 100 trials with a Farm of either owner, a
neutral Footman or a Guard Tower at the same 25 positions agreed on every order.

Before this rule, Open Work Work searched 32-unit rings round the hall. Every site needed a straight walkable line
from the worker. The first Farms went against the hall, in the Peasants' path to the mine: (-320,-320) where 1.29.2
took (-576,64).

## Measurements

The setup:

- A flat map with one Human computer (`Player(1)`), a Town Hall at (0,0), a Gold Mine at the run's position and five
  Peasants 320 from the hall toward the mine.
- 50000 gold and lumber.
- An AI script that calls `ClearHarvestAI` and then `SetProduce(12, KIND, -1)` every second.
- `EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER` and `EVENT_PLAYER_UNIT_CONSTRUCT_START` logged each build order and each
  construction start through `Preload`.
- Run with `tools/oww.py retail MAP --result NAME.txt`.

The map came from `maptool -newmap`, then `maptool -scenario` with `-player 1,2,1 -force 1,0 -team 1,1`. The script
came from `maptool -jassgen`, with the melee initialization removed and player 0's start moved away. The model column
is the rule above, run on the same layout.

| Run | Mine | Kind | 1.29.2's sites in order | Model |
|---|---|---|---|---|
| fbB | (-640,-448) | Farm | (-576,64) (-128,-576) (128,-576) (-832,320) (-576,320) (-128,-896) (128,-896) (384,-576) (384,-896) (-1024,-960) (-768,-960) (-512,-960) | 12/12 |
| fbBbar | (-640,-448) | Barracks | (-576,64) (-128,-576) (384,-576) (-1024,-960) (-64,512) | 5/5 |
| fbBalt | (-640,-448) | Altar | (-544,32) (-160,-544) (288,-544) (-992,480) (-544,480) | 5/5 |
| fbS | (0,-768) | Farm | (-512,-576) (-512,-896) (512,-384) (512,-128) (512,-704) (512,128) (-576,-320) (-576,-64) (-576,192) | 9/9 |
| fbE | (768,0) | Farm | (512,-512) (768,-512) (-128,512) (128,512) (384,512) (640,512) (896,512) (-192,-576) (64,-576) | 9/9 |
| fbN | (0,768) | Farm | (-512,512) (-512,768) (512,384) (512,640) (512,64) (512,896) (-576,192) (-576,-128) (512,-256) | 9/9, predicted before the run |
| fbW | (-768,0) | Farm | (-896,-512) (-640,-512) (-896,512) (-640,512) (-384,512) (-128,512) (128,512) (-384,-576) (-128,-576) | 9/9, predicted |
| fbM | (1152,-1152) | Farm | (576,-576) (512,-320) (768,-320) (832,-640) (256,-640) (512,-896) (192,-960) (1024,-384) (1024,-128) | 9/9, predicted |
| fbA | (512,576) | Farm | (0,512) (512,64) (-192,768) (768,64) (512,-256) (768,-256) (-320,1024) (-64,1024) (-512,512) | 9/9 |
| fbAalt | (640,-448) | Altar | (544,32) (32,-544) (992,32) (544,480) (992,480) | 5/5, predicted |
| fbFar | (1600,-1600) | Farm | (768,-768) (1024,-768) (512,-512) (768,-512) (1024,-512) (512,-1088) (768,-1088) (1024,-1088) (448,-832) (1280,-768) | 10/10 |
| fbP1 | (1472,-1472) | Farm | (704,-704) (960,-704) (512,-448) (768,-448) (448,-1024) | 5/5 |
| fbP2 | (1472,1472) | Farm | (704,704) (512,960) (768,960) (960,640) (1024,896) | 5/5 |
| fbP3 | (-1472,1472) | Farm | (-704,704) (-960,960) (-704,960) (-448,704) (-448,960) | 5/5, predicted |
| fbP4 | (-1472,-1472) | Farm | (-704,-704) (-960,-448) (-704,-448) (-448,-704) (-1024,-768) | 5/5, predicted |

1.29.2 issues the build orders on whole seconds of the script's loop. The first order comes at 0 s, and the
construction starts 1.2 to 5 s later, when the Peasant arrives. The run on Plunder Isle's two Human starts
(`human.ai`) took the same sites as fbB and fbA.

### Ties and occupied sites

The centre of fbFar (800,-800) lies between four sites. It snaps to (768,-768). The walk reaches
the top row before the bottom row on later ties too. Earlier versions added a small shift to the
centre to reproduce this case. Walking before snapping also covers the single-axis and translated
controls below. See `t_bot_build_site.c` and `t_bot_site_ties.c`.

Three runs of fbB parked a unit on the first site, (-576,64) (#1480, #1512).
Two more (foP, foM) had one Peasant at (-272,-80) and called `IssueBuildOrderById` for a Farm there over a Footman
of its own, logging the Peasant's order every 0.25 s:

| Run | Unit at (-576,64) | 1.29.2 |
|---|---|---|
| fbBparkN | a neutral Sheep, paused | sites (-128,-576) (-704,64) (128,-576) (-832,320) (-576,320) |
| fbBparkM | a Footman of the computer's own | sites (-576,64) at 1.5 s, then as fbB: (-128,-576) (128,-576) (-832,320) (-576,320) |
| fbBpark | a Footman of the computer's own, paused | (-576,64) asked for 12 times every second for 40 s; no Farm started, the Peasants kept harvesting |
| foM | a Footman of the Peasant's own | the order taken; the Footman ordered to (-573,298) in the same call; the Farm started at 1.9 s |
| foP | the same Footman, paused | `IssueBuildOrderById` false; the Peasant went on harvesting |

So the search passes over a site another player's unit stands on, and the next Farm went to (-704,64), the next grid
point after (-576,64) once no Farm stood there. It does not pass over a site the computer's own unit stands on. A
build order [sends its own units off the footprint](building-construction/site-clearing.md) when it is given, and is refused over one that is
paused; the computer then asks for the same site again and builds nothing while the unit stays. fbBpark's
`EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER` fired for each refused AI order, foP's refused order fired none. fbA's sites
had only the computer's own Peasants near them, which can move.

In Open Work Work, `bsite_try` checks each site with `G_EvaluateBotSitePlacement`, the build placement check
with every own unit but structures let through, and goes on to the next site if it fails. It gives the order at the
first site that passes. If the order's own check, `G_EvaluateBuildPlacement`, refuses it for a unit on the footprint,
the search ends there and returns `BOT_BUILD_HELD`, and `G_BotProduce` searches again for each building the request
still asks for, as 1.29.2 asked 12 times a second for SetProduce's 12 Farms. Each held attempt fires
`EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER` for the worker with the building's id and the site (#1522); a script's refused
`IssueBuildOrderById` goes through `G_IssueBuildOrder`, which fires the event only for an accepted order.
`G_BuildUnitCanDisplace` (`g_building.c`) lets a builder shove only its own mobile units that are not paused; a paused
unit hidden in a transport or inside its site is off the map and does not count. Tests: `t_bot_build_site.c`
(`a_neutral_unit_on_a_site_keeps_the_farm_off_it`, `its_own_unit_on_a_site_does_not`,
`a_paused_own_unit_refuses_a_build_order`, `a_paused_own_unit_holds_the_site`,
`a_held_site_reports_each_refused_ai_order`).

**Farms 7 and 8 in fbA (#1513).** From (256,288), the first three clear sites on the north row are
(-448,1024), (-384,1024) and (-320,1024). With six Farms standing the route search needs 19, 16 and
10 queue removals respectively if allowed to finish. Only the third fits the budget. Removing the
Farm at (0,512) brings the first trip down to 13. Moving it east by 64 gives 15, moving it south
by 64 gives 13. These controls distinguish the 15th removal from the 16th.

1.29.2 ordered (-320,1024) at 44 s and never ordered (-448,1024). The Farm at (-192,768) it touches
diagonally had started 34.7 s before, short of its 35 s build. A finished structure is not kept clear otherwise:
fbBdone made a finished Farm at (-576,64) with `CreateUnit`, and 1.29.2 took (-128,-576) (128,-576) (-832,320)
(-576,320) (-128,-896), the diagonal (-832,320) included, as the rule predicts.

More runs narrowed fbA down (2026-12-14, `build/probe/flatbuild.py` with `PARK`, `PREBUILD`, `AIDELAY` and `PTS`):

- **It is static.** fbAstatic and fbAlong made fbA's first six Farms finished with `CreateUnit` before the AI started.
  1.29.2 again took (-320,1024) first, then (-64,1024) (-512,512) (1024,256) (1024,512) (1024,-64) (192,1088)
  (448,1088) (704,1088) (-576,192). `t_bot_site_search.c` checks all ten and the first nine from
  an empty town. The old ring order started at (-448,1024) and (-192,1024).
- **Two earlier sites are still skipped.** (-448,1024) is the upper-left diagonal of the Farm at (-192,768),
  a gap of 128 on both axes. (-384,1024) has gaps of 64 and 128 from that Farm.
- **The ground is fine.** `IsTerrainPathable` reported every point of those footprints buildable and walkable, and the
  playable area runs to (-3328,-3584) (3328,3072).
- **Not the construction.** fbBcon had a Peasant start a Farm at (-576,64) at 0.7 s and started the AI at 6 s. 1.29.2
  took (-128,-576) (128,-576) and then the diagonal (-832,320) at 12 s, as in fbB.
- **No other centre fits.** No shift of the centre within 64 on either axis keeps more than the first two of
  fbAlong's sites.

So fbB's upper-left diagonal is taken and fbA's identical one is not, with nothing but other structures farther away
differing. Eight more fbAlong runs found the structure (`build/probe/fbx.sh`, `build/probe/fby.sh`):

| Run | fbAlong's six Farms, but | 1.29.2's first Farm |
|---|---|---|
| fbAx1 | without (0,512) | (-448,1024), the diagonal |
| fbAx2, fbAx4 | without (512,64), without (512,-256) | (-320,1024), as fbAlong |
| fbAx3, fbAx5 | without (768,64), without (768,-256) | that Farm again, then as fbAlong |
| fbAy1 | (0,512) moved to (64,512) | (-448,1024) |
| fbAy2 | (0,512) moved to (0,448) | (-448,1024) |
| fbAy3 | (0,512) moved to (-512,512) | (-448,1024) |

The diagonal (-448,1024) is refused only with a Farm exactly at (0,512): 64 right of (-192,768) and 128 below it,
nowhere near the site (320 and 384 apart). That Farm 64 farther right, 64 lower or gone frees the site.
In fbB the Farm at (-576,64) is 192 above the mine, as (768,64) is 192 below it here.
The route from fbB's centre reaches its diagonal (-832,320) within budget.

Ten more runs moved that Farm over a grid round (-192,768) (`build/probe/fbz.sh`, fbAz): at offsets (0,-192)
(64,-192) (128,-192) (192,-192) (256,-192) (0,-256) (64,-256) (128,-256) (128,-320) (64,-320) from (-192,768),
1.29.2 took (-448,1024) first every time. Of the fourteen places tried, only the original offset (192,-256) refuses
the diagonal: a Farm 64 apart from (-192,768) on x and 128 on y. The other skipped site, (-384,1024), stands to
(-192,768) at those same gaps, 64 and 128, on its other side.

Three flat-map controls (#1513) kept all six finished Farms and changed only the worker or the search
centre. One Peasant at (-1408,1280) still received (-320,1024) at time zero. From there the direct walk
to (-448,1024) stays north of the pair, ruling out a straight walk through their gap as the cause.
With one Peasant at (304,144), calling `ShiftTownSpot` immediately before `SetProduce(1,'hhou',-1)`
at (-448,1024) and (1024,320) in separate runs gave the requested site in each. Both sites can take
an AI order with the original structures present. The ordinary search still skips them.

To vary only the centre, stop the Peasant after each order and ask every 0.5 s with
`ShiftTownSpot(x,y)` just before `SetProduce`. Sweep x = 128 to 448 by 64 for each y = 160 to
480 by 32. Run once with all six Farms and again without (0,512). Both engines gave the same
132 orders. With all six, first shifting to (256,288), (-448,1024) and back to (256,288)
gave (-320,1024), (-448,1024), (-320,1024). No failed or preferred site carries into the next request.

In another pair of runs, mark a cell in each chosen footprint unbuildable before asking again.
With and without the first Farm, all 42 orders in each run agreed. When (-448,1024) was the only
buildable Farm site, both engines took it on the first request. The route budget defers that site
until the other choices have failed.

**The eastern column is a tie.** In every fbAx and fbAy run (1024,256) preceded (1024,320).
Both are 32 from y=288. The following 1.29.2 controls isolate that choice. Use the same flat map,
log the first Farm order, and place the blocker with `CreateUnit` before starting the AI.

| Hall | Mine | Existing Farm | First Farm |
|---|---|---|---|
| (0,0) | (1408,±64) or (1408,±192) | none | (704,0) or (704,±64) respectively |
| (0,0) | (±64,1408) or (±192,1408) | none | (0,704) or (±64,704) respectively |
| (0,0) | (1408,±64) | (576,0) | (832,0) |
| (0,0) | (-1408,±64) | (-576,0) | (-896,0) |
| (0,±1024) | (1408,±960) | (576,±1024) | (832,±960) |
| (0,-1024) | (1408,-960) or (1472,-960) | none | (704,-960) |

Moving the hall separates world zero from the hall, which coincided in fbFar and fbP1–4. The nearest
site follows zero on both sides. Shifting every ring when only y is off-grid breaks fbB,
placing (-320,512) before (-1024,-960). Tests in `t_bot_site_ties.c`
check the 16 first orders, and `t_bot_build_site.c` checks the longer sequences.

1.29.2 also gave each order to the newest free Peasant (handles 1048701, 1048700, ... in creation order 1048697 up).
`G_BotBuildNearTown` gives it to the newest free worker that can reach the site, by `serial` (#1481; it took the
oldest before). Test: `t_bot_build_site.c` (`the_newest_free_peasant_builds`).

### Not measured

- the other races' structures and workers;
- a hall with its mine more than about 1600 away;
- terrain that blocks part of a ring. The build order's own checks refuse such a site, and the search goes on.

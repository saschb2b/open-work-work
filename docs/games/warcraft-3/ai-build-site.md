# Where a computer builds

Where 1.29.2's AI puts a structure that a script asks for with `SetProduce`, measured on a flat map (#1414).
The code is `G_BotBuildSites` in `games/warcraft-3/game/ai/g_bot_site.c`, called by `G_BotBuildNearTown` in `g_bot.c`.
The tests are in `games/warcraft-3/game/tests/t_bot_build_site.c`.

## The rule

1. **Centre.** The point halfway between the town's hall and its gold mine (`G_BotTownMine`). A town with no mine
   uses its own origin. A `ShiftTownSpot` spot replaces the centre ([town spot](ai-upgrade-costs-and-town-spot.md)).
   A centre off the grid on both axes, between four sites, leans toward world zero (`BOT_SITE_TIE`, 0.5). The lean is
   smaller than the 32 between two rings, so it only breaks ties between sites at the same distance: the site of the
   four toward zero comes first, and every later tie goes the same way. A centre halfway between two sites
   tries the one toward zero first, without shifting the outer rings.
2. **Sites.** Points of the 64-unit build grid, searched in square rings of growing Chebyshev distance from the centre.
3. **Order within a ring.** The left column, then the bottom row, then the top row, then the right column.
   - A row runs left to right and owns the corners at its left end.
   - The right column owns both of its corners.
   - A column runs outward from the middle. A pair 32 above and below the centre starts toward world zero.
     For other equal distances the upper site comes first.
4. **Clearance.** A site is taken only if it keeps all three distances:
   - from the town hall's centre: Chebyshev distance 512;
   - from the town mine's centre: 480;
   - from every other structure: a footprint gap of 128.
5. **The tie rule.** A site may sit exactly at the limit when it is to the right of or above the other structure.
   To the left or below, it must be past the limit.
6. **Odd footprints.** A structure whose footprint is an odd number of 64-unit steps wide (an Altar of Kings, 10×10
   cells) stands 32 off its grid site toward the centre. The distances are taken from where it stands.
7. **The builder and the ground.** A worker that can reach the site takes it, round buildings and trees: the same
   static region, `CM_StaticRegionForRadius`. The build order then checks the ground and the footprint as a player's
   order does.

| Constant (`g_bot_site.c`) | Value | Evidence |
|---|---|---|
| `BOT_SITE_HALL` | 512 | Farms 512 to the right of and above the hall were taken; 512 to its left and below were not |
| `BOT_SITE_MINE` | 480 | An Altar 480 above the mine was taken and one 480 below it was not; no Farm stood 448 from a mine |
| `BOT_SITE_GAP` | 128 | Farms 128 to the right of and above another were taken; 128 to its left and below were not |
| `BOT_SITE_RINGS` | 24 | Reach of 1536; the 12th Farm of run B stood in ring 736 |

The hall and mine distances do not depend on the structure's size: a Farm (4×4 cells) and a Barracks (12×12) took the
same first two sites. The gap between structures does: two Barracks stood 512 apart where two Farms stood 256 apart.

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
| fbA | (512,576) | Farm | (0,512) (512,64) (-192,768) (768,64) (512,-256) (768,-256) (-320,1024) (-64,1024) (-512,512) | 7/9, predicted |
| fbAalt | (640,-448) | Altar | (544,32) (32,-544) (992,32) (544,480) (992,480) | 5/5, predicted |
| fbFar | (1600,-1600) | Farm | (768,-768) (1024,-768) (512,-512) (768,-512) (1024,-512) (512,-1088) (768,-1088) (1024,-1088) (448,-832) (1280,-768) | 10/10 with the lean (#1513) |
| fbP1 | (1472,-1472) | Farm | (704,-704) (960,-704) (512,-448) (768,-448) (448,-1024) | 5/5 |
| fbP2 | (1472,1472) | Farm | (704,704) (512,960) (768,960) (960,640) (1024,896) | 5/5 |
| fbP3 | (-1472,1472) | Farm | (-704,704) (-960,960) (-704,960) (-448,704) (-448,960) | 5/5, predicted |
| fbP4 | (-1472,-1472) | Farm | (-704,-704) (-960,-448) (-704,-448) (-448,-704) (-1024,-768) | 5/5, predicted |

1.29.2 issues the build orders on whole seconds of the script's loop. The first order comes at 0 s, and the
construction starts 1.2 to 5 s later, when the Peasant arrives. The run on Plunder Isle's two Human starts
(`human.ai`) took the same sites as fbB and fbA.

### What the rule does not explain

- **fbA, picks 7 and 8.** 1.29.2 passed (-448,1024), which touches the Farm at (-192,768) diagonally. fbB took the
  same diagonal case at (-832,320).

fbFar is explained by the lean (#1513). Its centre (800,-800) lies between four sites, and its first Farm went to
(768,-768), the one toward the hall, where the rule without the lean took (768,-832). Every later tie went the same
way, so its top rows filled before its bottom rows. A replay of the rule in Python over every run tried other
explanations first: the centre snapped to the grid (floor, ceiling, nearest), every order of a ring's sides, both row
directions, the centre moved by 16 or 32, and a tiny shift of each sign on each axis. A shift toward the hall on both
axes fitted fbFar but broke fbS and fbW, whose centres are on the grid. A shift toward the even grid neighbour fitted
all eight runs and failed both of fbP1 and fbP2, run to test it. The lean was then fitted to fbP1 and fbP2 and
predicted fbP3 and fbP4. Test: `t_bot_build_site.c` (`a_centre_between_four_sites_leans_toward_the_hall`).

Units on a site do not explain them (#1480, #1512). Three runs of fbB parked a unit on the first site, (-576,64).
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
build order shoves its own units that can move off the footprint when it is given, and is refused over one that is
paused; the computer then asks for the same site again and builds nothing while the unit stays. fbBpark's
`EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER` fired for each refused AI order, foP's refused order fired none. fbA's sites
had only the computer's own Peasants near them, which can move.

In Open Work Work, `G_BotBuildNearTown` checks each site with `G_EvaluateBotSitePlacement`, the build placement check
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

fbA's picks 7 and 8 stay unexplained (#1513). Its centre (256,288) is off the grid on one axis, so the lean does not
apply. 1.29.2 ordered (-320,1024) at 44 s and never ordered (-448,1024). The Farm at (-192,768) it touches
diagonally had started 34.7 s before, short of its 35 s build. A finished structure is not kept clear otherwise:
fbBdone made a finished Farm at (-576,64) with `CreateUnit`, and 1.29.2 took (-128,-576) (128,-576) (-832,320)
(-576,320) (-128,-896), the diagonal (-832,320) included, as the rule predicts.

More runs narrowed fbA down (2026-12-14, `build/probe/flatbuild.py` with `PARK`, `PREBUILD`, `AIDELAY` and `PTS`):

- **It is static.** fbAstatic and fbAlong made fbA's first six Farms finished with `CreateUnit` before the AI started.
  1.29.2 again took (-320,1024) first, then (-64,1024) (-512,512) (1024,256) (1024,512) (1024,-64) (192,1088)
  (448,1088) (704,1088) (-576,192). The rule now gives (-448,1024) (-192,1024) (-512,512) (1024,256)
  (1024,512) (1024,-64) (1024,768) (1024,-384) (1024,1024) (64,1088).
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
A link of narrow gaps back to the hall does not explain it either. In fbB the Farm at
(-576,64) is 192 above the mine, as (768,64) is 192 below it here, and 1.29.2 took its diagonal (-832,320). The rule
for diagonal sites is still open (#1513).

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
site follows zero on both sides. Applying a lean to every ring when only y is off-grid breaks fbB,
placing (-320,512) before (-1024,-960). Keep the outer row order. Tests in `t_bot_site_ties.c`
check the 16 first orders, and `t_bot_build_site.c` checks the longer sequences.

1.29.2 also gave each order to the newest free Peasant (handles 1048701, 1048700, ... in creation order 1048697 up).
`G_BotBuildNearTown` gives it to the newest free worker that can reach the site, by `serial` (#1481; it took the
oldest before). Test: `t_bot_build_site.c` (`the_newest_free_peasant_builds`).

### Not measured

- the other races' structures and workers;
- a hall with its mine more than about 1600 away;
- the order around an occupied `ShiftTownSpot` centre;
- terrain that blocks part of a ring. The build order's own checks refuse such a site, and the search goes on.

# Where a computer builds

Where 1.29.2's AI puts a structure that a script asks for with `SetProduce`, measured on a flat map (#1414).
The code is `G_BotBuildSites` in `games/warcraft-3/game/g_bot_site.c`, called by `G_BotBuildNearTown` in `g_bot.c`.
The tests are in `games/warcraft-3/game/tests/t_bot_build_site.c`.

## The rule

1. **Centre.** The point halfway between the town's hall and its gold mine (`G_BotTownMine`). A town with no mine
   uses its own origin. A `ShiftTownSpot` spot replaces the centre ([town spot](ai-upgrade-costs-and-town-spot.md)).
2. **Sites.** Points of the 64-unit build grid, searched in square rings of growing Chebyshev distance from the centre.
3. **Order within a ring.** The left column, then the bottom row, then the top row, then the right column.
   - A row runs left to right and owns the corners at its left end.
   - The right column owns both of its corners.
   - A column runs outward from the middle. Of two sites the same distance away, the upper one comes first.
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
| fbFar | (1600,-1600) | Farm | (768,-768) (1024,-768) (512,-512) (768,-512) (1024,-512) (512,-1088) (768,-1088) (1024,-1088) (448,-832) (1280,-768) | 6/10 |

1.29.2 issues the build orders on whole seconds of the script's loop. The first order comes at 0 s, and the
construction starts 1.2 to 5 s later, when the Peasant arrives. The run on Plunder Isle's two Human starts
(`human.ai`) took the same sites as fbB and fbA.

### What the rule does not explain

- **fbA, picks 7 and 8.** 1.29.2 passed (-448,1024), which touches the Farm at (-192,768) diagonally. fbB took the
  same diagonal case at (-832,320).
- **fbFar.** 1.29.2 filled the top row of a ring before its bottom row. Its first Farm went to the ring's top-left
  corner. In this run the Peasants walked toward the far mine through the bottom row.

Units on a site do not explain them (#1480). Two runs of fbB parked a paused unit on the first site, (-576,64):

| Run | Unit at (-576,64) | 1.29.2's sites in order |
|---|---|---|
| fbBparkN | a neutral Sheep | (-128,-576) (-704,64) (128,-576) (-832,320) (-576,320) |
| fbBpark | a Footman of the computer's own | (-576,64), ordered again every second; the Footman never moved and no Farm started in 40 s |

A unit that is not the computer's own refuses a site. The next Farm then went to (-704,64), the next grid point
after (-576,64) once no Farm stood there. The computer's own units do not refuse a site: a builder shoves its own
mobile units off the footprint, as a player's build order does. fbA's and fbFar's sites had only the computer's own
Peasants near them.

Open Work Work gives the same answers without a rule of the search's own. `G_BotBuildSites` ignores units. The build
order's placement check, `G_EvaluateBuildPlacement` (`G_LiveUnitBlocksBuild` in `g_building.c`), refuses a footprint
with another player's unit on it and lets the builder displace its own mobile units. The search then goes on to the
next site. Tests: `t_bot_build_site.c` (`a_neutral_unit_on_a_site_keeps_the_farm_off_it`,
`its_own_unit_on_a_site_does_not`). Whether Open Work Work's displacement also shoves a paused own unit, where 1.29.2
waited on it, is not tested (#1512).

fbA's and fbFar's picks stay unexplained (#1513).

1.29.2 also gave each order to the newest free Peasant (handles 1048701, 1048700, ... in creation order 1048697 up).
`G_BotBuildNearTown` gives it to the newest free worker that can reach the site, by `serial` (#1481; it took the
oldest before). Test: `t_bot_build_site.c` (`the_newest_free_peasant_builds`).

### Not measured

- the other races' structures and workers;
- a hall with its mine more than about 1600 away;
- a `ShiftTownSpot` centre;
- terrain that blocks part of a ring. The build order's own checks refuse such a site, and the search goes on.

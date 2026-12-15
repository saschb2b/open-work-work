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
corner. The native and the search share `G_NearestCliffLevel`, which adds half a tile on each axis before
`CM_GetCliffLevelAtPoint` floors. The x midpoint takes the eastern corner. The same rule on y is inferred
(`wc3_jass_cliff_corner.*`, [#1076](https://github.com/saschb2b/open-work-work/issues/1076)).
Fog of war and high-ground misses keep the direct, floored query because their boundaries were not measured.

- **Pile A**, twelve Shades made on (5040,-592), 48 east of the level 2 corner, took the cells round it in ring
  order but skipped every cell at x=5072. Such a cell is 16 lower than the point. The cells at x=5008, also 16 off
  in height but on level 2, were taken.
- **Pile B**, on (5072,-592), level 1, skipped every cell at x=5040 and took the ring's east side and then ring 2.
- **Pile C**, on flat level 4 ground, took the rings in order.
- One Shade made on (5072,-592) or (5104,-592) with no other unit there stayed on its point.

The rule is `G_UnitFitsAt` (`games/warcraft-3/game/core/g_spawn.c`), and its test `t_free_spot_cliff_level.c` stacks piles
A and B on a test map with a cliff edge.

## In the engine

`G_CanRepositionUnitAt` (`games/warcraft-3/game/core/g_spawn.c`) asks `gi.BoxEdicts` for the units near a spot, three
cells wider than the mover's circle, since units link by their circles. For two units, `G_UnitSquaresOverlap`
compares `G_FootprintBox` squares built from `CM_FootprintCells` (`server/sv_routing.c`), the same classes static
pathing uses. Cells are counted from the map's minimum corner.

Not measured yet, so still circles: an item placed off a unit, and a unit off a structure's collision circle (a
structure also holds its pathing footprint in the static map). Flying units use the same squares among themselves;
1.29.2's air placement is not measured.

Tests in `games/warcraft-3/game/tests/` include `t_zero_collision_cells.c`, `t_zero_collision_walk.c` and
`t_no_movement_type.c`.
The latter applies the map edits to a Footman because the fixture has no Knight row.

## Walking

A walking unit of collision 0 and no Ghost meets other walkers as one of collision 13 would
(`MOVE_ZERO_COLLISION_WALK`, `move_walker_radius` in `games/warcraft-3/game/skills/s_move.c`). It is no obstacle while
it stands. When two walkers meet, the [stand-aside rule](move-yield.md#the-rule) decides which one stands. Static
pathing still takes collision 0, so such a unit fits any gap.

On long point orders these walkers keep their column while a cardinal step toward the goal
along the longer axis drops the field price by exactly its cost (10). Outside the local
accelerator's range, `CM_FlowStraightStep` checks that equality before steering blends the
neighbours. The diagonal can drop the price by 14 and still be no cheaper. Once the straight
step loses the tie the ordinary blend steers around the corner. Keep body routes on the blend.
Applying the preference to those too lengthened Lost Temple s1's fourth walk from 7020 to 7668.

`t_move_long_columns.c` puts an opening off the line between start and goal. After 65 ticks
the two rows still differ by 256, with separate destinations or a shared point. Blending from
the start moved each walker 384 to 524 sideways. The southbound case uses the start and goal
from [#1430](https://github.com/saschb2b/open-work-work/issues/1430) with a synthetic wall.
These tests isolate heading from the pace of a full Wintermaul wave.

December 2026, `tools/parity/probes/zero-collision-crowd.j`, on a flat map whose Shade has collision 0 and no
abilities, all at move speed 350, each ordered "move" on its own:

| Scene | 1.29.2 | Before | Now |
| --- | --- | --- | --- |
| A walker meets an idle one on its line | walks through, 14 from its centre | the same | the same |
| Two head-on, lines 0 to 24 apart | one stands 0.5 to 0.6 s | they walk through each other | one stands 0.5 s |
| Two head-on, lines 28 to 48 apart | neither stands | the same | the same |
| One slowed to 150, overtaken | it stands 0.5 s | walked through | it stands 0.5 s |
| A Footman meets one head-on | the Footman stands 0.3 s, the Shade steps 44 aside | the Shade waits 0.2 s and passes 13 from the Footman | the Footman stands 0.5 s, the Shade steps 18 aside |
| Two crossing at right angles | one waits 0.1 s | they cross 16 apart | one stands 0.5 s |
| A Footman meets an idle one | walks through | the same | the same |
| 35 made at 2 s, median x at 6 s | 1026 | 1223 | 884 |
| The same, median x at 10 s | 1985 | 2299 | 2064 |
| The same, distinct cells at 27 s | 35 | 4 | 35 |

The early count of 16 spots was taken while some units were still moving. Running scene D to 27 s
showed that 32 eventually stood on the exact same point. See [Stopping in a crowd](#stopping-in-a-crowd).

Wintermaul DV 4's left lane, median y of its Shades (`wm.w3m`, the dump described in [Running it](#running-it)):

| Game time | 1.29.2 | Before | Now |
| --- | --- | --- | --- |
| 63 s | 4720 | 4684 | 4690 |
| 65 s | 4688 | 4383 | 4523 |
| 69 s | 4254 | 3629 | 3927 |
| 75 s | 4092 | 2720 | 3072 |
| 90 s | 3525 | -2006 | -1213 |
| 105 s | 2979 | -1379 | -1533 |

The replay logs the first wave spawned at 62 s with the dialog hidden. Before and after the
column change, 490 Shades held distinct spots through 90 s and 489 at 105 s, against 490 in
1.29.2 throughout. The x window includes units from other lanes as they enter it. At 75 s it
contained 128 before, 110 after and 75 in 1.29.2, so the later medians compare different groups.
Tracking the original 70 by spawn index (0 through 69) gives median y at 105 s of -837 before,
212 after and 3319 in 1.29.2. The duplicate at 105 s in each native run was two handles returning
(0,0) with no order, so this sample cannot establish that two live units shared a spot.

### Overtaking before contact

`tools/parity/probes/move-yield-gap.j` measures the x separation at the last moving sample before the
slower Shade stands. At 150 and 200 speed, from 128, 136, 144, 152 and 160 apart on the same line,
1.29.2 gave 64, 61, 59, 64 and 63. Open Work Work gave 25, no pause, 26, 24 and 25 before the
change and 63, 61, 64, 62 and 60 after it. At 150 and 350 speed the gap closes by 20 per sample and the
faster Shade is already turning aside when the slower one stops. The five readings were 47, 41, 42,
50 and 36. Parallel lines 32 apart let both pass without a stand.

`move_yield_ahead` in `skills/s_move.c` checks walkers of the same owner going the same way within
the pair's 26-unit corridor. For a faster follower the 64-unit threshold now uses the gap halfway
through the tick. A full tick gains 20 at 350, so testing at its end could stop the leader a tick
early. Gaps at 350 went from 56, 64, 52, 60 and 48 to 36, 44, 52, 40 and 48. At 200 they are now
58, 61, 59, 57 and 60. The actual collision check still covers one step.

At equal speed 200 the nine followers starting 32 to 64 behind in steps of four all moved at
least half a cell sideways in the first 0.7 s in 1.29.2. The six-unit columns starting 32, 48, 64
and 80 apart all paused on the way and finished at 13.3, 12.4, 12.3 and 11.9 s. Open Work Work
now steers towards the next lane when a step there is clear, drifting 14 degrees off the line as
1.29.2's walkers drift 12 to 16, and asks the leader to stand for 600 ms when the lane the follower
moves into has another walker ahead of or beside it. All nine followers step aside. The four
columns finish at 13.5, 10.6, 10.7 and 10.7 s, and only the tightest one pauses (1.29.2 paused
49, 38, 25 and 26 times in the four). Making every pass stand gives 1.29.2's pauses, but then a
leader that stood 0.6 s comes out 56 behind its passer and passes it back, and the columns
leapfrog until the timer ends. Allowing passes only in the first 0.7 s of a leg stops that and
gives 28, 29 and 27 pauses, but the 35-Shade wave then walks in single file and settles 5 s early.
See [Path requests](#path-requests) for what drives 1.29.2's pauses.

### Stopping in a crowd

In `zero-collision-columns.j` an idle Shade stands at x 0, halfway up its cell. A second Shade walks
from x -1024 at speed 200. In 1.29.2 it stopped at x -28.1 for each target from 0 to 24 in steps of
8. For x 32, the first point in the next cell, it stopped at 34.4. With Ghost on both units it
reached -10.1 for x 0, and with Locust it reached -4.1 for x 8. The idle unit in scene A of
`zero-collision-crowd.j` still lets the other walk through it on the way to a farther point.

The distinction matters at the end of a point Move. `move_cell_arrival` checks the same cells as
`CreateUnit` without changing the order's destination. When a cell is taken the walker stops on
the approach within one step of the first free ring. If already sharing a cell it walks towards
a free spot. Through traffic still tests the walking circles. The 35 Shades in scene D occupy 35
different cells in 1.29.2 by 18 s, with the closest two only 13.8 units apart at 27 s. Here the
35 occupy separate cells by 16 s, the closest pair 15.6 apart. See `t_zero_collision_column.c`.

### Facing and settling at a shared point

Set `centered` in `zero-collision-crowd.j` to true for 35 separate orders from (−2560,0) to (0,0).
The camera is fixed at the destination. The clock starts two seconds before the units spawn.
Count a unit as moving when its position changed by more than one unit in the previous 0.5 s.
An order can end before the last turn. In 1.29.2 at 15 s there are 16 moving but 15 orders.

| Measurement | Before | After | 1.29.2 |
|---|---:|---:|---:|
| Moving at 15 s | 0 | 11 | 16 |
| Last walker stops | 14.5 s | 18.5 s | 20.0 s |
| Final x × y span at 27 s | 213 × 166 | 216 × 211 | 202 × 239 |
| Within 100 of the click | 30 | 26 | 25 |
| Facing within 45° of the click, excluding the exact centre | 11 | 35 | 35 |

From the south 1.29.2 has 14 moving at 15 s, the last stopping at 19.0 s, and 26 inside 100 in a
203 × 224 footprint. Here it was 0, 14.5 s, 29 and 140 × 207 before and is 15, 18.6 s, 26 and
193 × 250. A single cell is still held even when its occupant can be walked through. An arriving
walker inside the free ring of a deeper crowd walks out of it, respects a yield already in progress
and faces the original point at its turn rate. `t_zero_collision_gather.c` runs the same wave on
the test map and gives the same numbers as the live game.

On the way (x < −200, 2.2 to 11 s), walking ticks and stands of the 35 compare as follows:

| On the way | Before | After | 1.29.2 |
|---|---:|---:|---:|
| Short steps (closing up on the walker ahead) | 0% | 17% | 20% |
| Mean heading off the line to the click | 11.1° | 3.1° | 4.2° |
| Stands of 0.5 s or more | 96 | 106 | 56 |
| Stands of 0.1 to 0.4 s | 6 | 46 | 118 |
| Median walker's progress, 3 to 9 s | 264/s | 224/s | 291/s |

A walker blocked by a zero-collision ally walking the same way and no slower now walks up to it
along its line (`move_partial_step`) instead of swinging up to 120 degrees aside. 1.29.2's start
block of 35 still leaves faster: all are past x −2300 by 4.2 s there and by 6.2 s here. Around
8.6 to 15 s 1.29.2 also holds a heap of about 17 Shades standing 420 to 575 west of the click, still
under their Move orders and turning in place, while the front settles. Nothing here makes that heap.

For Wintermaul DV 4, keep the 70 spawn indices in the left lane at 63 s. A later x filter includes
walkers from other lanes. Their y at 105 s (90 s in brackets):

| Left lane | Before | After | 1.29.2 |
|---|---:|---:|---:|
| Front | −2747 (−794) | −2009 (−793) | 509 (1750) |
| Mean | −175 (1590) | 303 (2076) | 3007 (3616) |
| Median | 212 (2009) | −84 (2553) | 3319 (3852) |
| Rear | 1478 (2756) | 2304 (3587) | 4124 (4400) |
| Middle half's width in x | 55 (66) | 23 (13) | 639 (638) |

The median at 105 s is no measure of progress here: half the lane bunches near y −800, at the lane's
first turn, so it falls between two groups. Front, mean and rear are all nearer 1.29.2 than before.
The lane is narrower, though, nearly single file, where 1.29.2's heaps fill 640 of its width.

An earlier version of this change closed walkers up on any ally ahead. At that turn the leader was
pinned against the lane's edge, the followers packed round it filled its slide ring, and the whole
lane stood there from 78 s on. A walker now closes up only on an ally blocked for less than 2 s
(`MOVE_CLOSE_UP_PINNED`, `t_zero_collision_pinned.c`). The 2 s is a native anti-stall threshold, not a
measured 1.29.2 value.

### Leaving a pile

[#1608](https://github.com/saschb2b/open-work-work/issues/1608) records the 1.29.2 trails for a
variant of `path-cost.j`. Make all the units on one point facing north, speed 200, then issue
individual orders east starting 2560 away and spaced 128 apart. Collision 0 and 8 gave the
same trails, as did 16 and 24. A walker on the north edge with its east side occupied first
went north. One on the west edge went west. From a cell centre the first 30 ms update across
the edge is the third, 18 units at this speed.

The path service checks adjacent placement squares before the walkers take their steps.
For independent destinations it records a free side by request number for this tick. Turning
back after the step costs movement updates. Otherwise a walker on the rear edge can reoccupy
its cell before the centre gets a chance to move. A boxed walker keeps its request and retries
after four movement updates, the common 0.12 s stand for both footprint sizes. The measured
0.18 s stands give the same retry tick here. Ghost, Ghost (Visible) and Locust hold no side.

In `t_move_spawn_release.c` the centre first moves on tick three for ten units and tick four
for twenty, for both footprint sizes (0.22 and 0.34 s in 1.29.2). The boxed centre turns toward
its destination as it waits. On a flat map with twenty Footmen, sampled every 30 ms, it faced
2 degrees at 0.30 s and stepped east as the row ahead moved. A free rear square alone used to
send it west on tick three. Keep the request while the walker ahead is also queued. When the
lane opens, adjacent cells can already overlap at walking radius. Allow a separating slide
in that case, since closing the gap along the line cannot succeed. Shared
destinations still use the column and gather rules above. Applying the same side steps there
narrowed the centred gather to 162 across the walk, against 239 in 1.29.2.

`t_move_pile_trail.c` follows the edge through the turn. Walkers 1, 2 and 9 of the two-cell
pile face north and need another tick to turn south. Consuming the request while outside
`PropWindow` lost that hop. Keep the request so the path service checks the side again.
Only a translated hop sets the runtime navigation state `MOVE_NAV_SIDE_HOP`. Direct steering
alone is ambiguous because egress can also start before a route exists. After a hop,
check the next footprint along the goal axis against walkers heading the same
way before turning back onto the route. Walker 6 waits after going north in the one-cell
pile and walker 9 waits after going south in the two-cell pile. The check ends on leaving
the departure square for the route. It does not reproduce every subsequent stop in #1608,
including the one-cell walker 5's stand at x offset 54.

`path-cohorts.j` holds the ten starting positions fixed. In scenes 0 and 1, walker 5
went north by 13 at the first 0.1 s read and stood at (53,19) from 0.5 through 0.7 s
in 1.29.2, both for separate goals and for one point. Ordering walkers 5–9 two reads
later (scenes 2 and 3) changed its first step to (11,1). Walker 7 still went west.
All ten requests fit in one native service. Changing their priority cannot fix that
later stand. Giving shared goals the same opening hops alone narrowed the 35-unit
gather to 169 across the walk, against 239 in 1.29.2.

At the right-angle crossing in #1608, two walkers of collision zero approach (512,0) from
256 west and south at speed 350. One stood from 0.69 to 0.84 s in 1.29.2. The blocked walker
waits those five updates without closing the gap. A partial step would force the other walker
off its line. `t_move_cell_wait.c` measures two server ticks and no drift.

### Path requests

1.29.2 hands out paths from a shared budget. `tools/parity/probes/path-queue.j` makes n Shades 128 apart,
too far to meet, and orders each 1200 north in one loop. The first step comes in batches 0.06 s apart
(two movement updates), and the last unit ordered moves first:

| Ordered at once | Batches of first steps |
|---|---|
| 25 | all at 0.04 s |
| 100 | 29, 29, 29 and 13 at 0.04, 0.10, 0.16 and 0.22 s |
| 200 | six of 29, then 26, the last at 0.40 s |
| 400 | thirteen of 29, then 23, the last at 0.82 s |
| 200, each going 3400 | 37, 35, 39, 33, 41 and 15, the last at 0.34 s |

The batch is not a fixed count: the longer straight paths fit more of them. In the column scene of
`zero-collision-columns.j`, 300 more Shades far away walking north at the same moment delay the
columns' first step from 0.2 s to 0.7 or 0.8 s and raise their pauses from 49, 38, 25 and 26 to
97, 70, 69 and 54. The same 300 standing idle change nothing.

A walker that meets a blocker asks for a new path through the same budget, though not strictly newest
first. In `path-requeue.j` a Footman walking north meets a paused Neutral Passive Footman 100 ahead at
1.11 s. Alone it stands until its detour at 1.20 s, whatever the random state. While far-off Shades take
new orders every 0.03 s, it waits longer, but by an amount that does not grow with their number:

| Far-off orders every 0.03 s | Detour after the stop |
|---|---|
| none | 0.09 s |
| 10 | 0.30 s |
| 20 | 0.36 s |
| 40 | 0.24 s |
| 80 | 0.09 s |
| 20, going up to 2400 | 0.18 s |

Strictly newest first, every one of those floods would hold the detour until it ended at 4 s.

Here a walker with a body that a standing unit stops now stands and asks for a new path from the budget, as the next
paragraph describes for a leg's first path; once served, its detour round the standing bodies is searched at once
(`move_wait_at_blocker` in `s_move.c`, [crowd melee](crowd-melee.md#the-clash)). It asks once per 500 ms and slides
round in between (the U pocket below); an attack asks again each tick until that search has run,
and so stands while standing units shut its way. Two parts still differ: 1.29.2's
walker stands 68 short of the blocker where ours stands at contact, and the 1.29.2 delays above fall as the flood
grows from 20 to 80 orders every 0.03 s, which the order of service alone does not explain
([#1228](https://github.com/saschb2b/open-work-work/issues/1228)).

Move serves each leg's first path the same way (`move_path_granted` in `s_move.c`). A leg asks when it
starts (`move_reset_progress`), and the first walker to ask in a tick runs that tick's pass. The pass
hands out 29 paths for each 0.06 s service in the tick. A walker whose request is
unserved stands in its route wait. With 300 far-off walkers ordered with the columns, the columns'
first step moves from 0.2 s to 0.8 or 0.9 s (1.29.2: 0.7 or 0.8 s):

| Columns of `zero-collision-columns.j` | First step | Pauses |
|---|---|---|
| Before, with 300 walkers | 0.2 s | 97, 1, 1, 1 |
| After, with 300 walkers | 0.8 to 0.9 s | 138, 42, 37, 37 |
| 1.29.2, with 300 walkers | 0.7 to 0.8 s | 97, 70, 69, 54 |
| After, 300 idle | 0.2 to 0.3 s | 28, 1, 1, 1 |
| 1.29.2, 300 idle | 0.2 s | 49, 38, 25, 26 |

**Order across ticks.** `path-cohorts.j` scenes 4–7 put 100 Shades at x −1200,
64 apart on y, speed 200. Separate goals are 1200 east and 768 north of each start.
The shared goal is (0,0). With simultaneous orders the highest indices started first.
Order 0–79 together and 80–99 at 0.1 s and the earlier orders keep priority.
The first displacement over one unit in 1.29.2 fell in these 0.1 s reads.

| Goals | First 80 | Later 20 |
|---|---|---|
| Separate | 0.1–0.7 s | 0.8 s |
| Shared | 0.1–0.7 s | 0.7–0.9 s |

`move_request_path` stamps both new legs and retries with the tick they asked.
When demand exceeds capacity, older ticks go first and the newest request within
each tick goes first. A replacement order gets a fresh stamp. Loading clears requests.
`t_path_cohorts.c` checks grants directly after three native services. Of 87 grants,
80 now go to the earlier group and seven to the later one, previously 67 and 20.
This only models ordering. In the native separate-goal replay the last group still
starts at 0.2–0.3 s. A turn or an occupied square can delay movement after a grant.

Two parts are not modelled yet. A path's cost (the 3400 paths fit more to a batch) counts as one request
each. A zero-collision walker's re-path does not use the budget: it still slides round a blocker without asking
for a path ([#1228](https://github.com/saschb2b/open-work-work/issues/1228)). Wintermaul's left lane hardly
changes with the budget: at 105 s its front is at −2248 and its mean at 357 (1.29.2: 509 and 3007). The
490 Shades are ordered at once and all walk within about 1 s, so the budget cannot account for the slow lanes
([#969](https://github.com/saschb2b/open-work-work/issues/969)). Counting idle units in a leg's first route
([#1307](https://github.com/saschb2b/open-work-work/issues/1307), below) leaves it as well: the front at 105 s is at
−2249. With that change the columns' first step with 300 far-off walkers is still 0.8 to 0.9 s (1.29.2: 0.7 to
0.8 s), and 0.2 to 0.3 s with them idle (1.29.2: 0.2 s).

A re-path presupposes a route that counts idle units, and Open Work Work's did not.
`tools/parity/probes/move-u-pocket.j` puts a Footman inside a U of paused Neutral Passive Footmen that opens
away from its goal: a wall of 21, 32 apart and 100 ahead, with `side` units down each end. It is ordered
2000 ahead at 1 s ([#1307](https://github.com/saschb2b/open-work-work/issues/1307)):

| `side` | 1.29.2: past the wall | Open Work Work |
|---|---|---|
| 8 | 4.5 s, straight to the opening, round the east end | still inside at 20 s |
| 4 | 3.8 s, east | 5.7 s, west |
| 0 | 2.8 s, west | 3.3 s, east |

1.29.2's walker turns for the opening on its first step, so its search avoids the idle units. The flow field
here sees static pathing only, and steering slid along the wall: a walker that keeps sliding never stalls, and
only a stall started the bounded search round idle bodies (`move_idle_detour_steer()` in `s_move.c`, see
[local stationary-body detours](pathfinding.md#local-stationary-body-detours-patch-5)). Two changes fix it:

- A leg's first route runs that search at once when an idle body is on the straight line to the goal. Later
  searches on the leg still wait for a stall and the 500 ms retry window.
- The snapshot of idle bodies covers half the search reach (320) on each side of the line, not 64. The
  narrower box held only the five wall units ahead, so the search went round them into the rest of the wall.

The probe run natively (from `Maps/` of a private home, as in [Running it](#running-it)) now gives, ordered at 1 s:

| `side` | 1.29.2: past the wall | Open Work Work |
|---|---|---|
| 8 | 4.5 s, round the east end at x 432; (74, -74) at 1.5 s | 4.4 s, round the east end at x 465; (109, -76) at 1.5 s |
| 4 | 3.8 s, east | 3.7 s, east |
| 0 | 2.8 s, west | 3.1 s, east |

Those runs did not measure the probe's U. The step after the script settled every unit `SetUnitX/Y` had moved
(`G_SettleRepositionedUnit` in `g_events.c`) with `CreateUnit`'s free-spot search, which counts other units, so the
wall's Footmen, of collision 31 and 32 apart, were spread onto a 64-unit grid with some outside it. That settle now
moves only a unit left on statically blocked ground ([raw X/Y](pathfinding.md#jass-repositioning-setunitposition-vs-raw-xy)).

[#1773](crowd-melee.md#the-clash) then slowed the escape to 6.9, 6.2 and 3.1 s
([#1828](https://github.com/saschb2b/open-work-work/issues/1828)): a walker stopped by a standing unit stands and
asks for a path, and the window of `MOVE_DETOUR_RETRY_MS` between two requests started only with a detour search.
A walker following its detour route reaches the stop before it searches again, so it asked every tick and stood:
2.4 s at the U's end unit. A walker's request now starts the window, and between requests it slides round. An attack
still asks every tick until a search has run, which the clash's numbers depend on. With the U as placed:

| `side` | 1.29.2: past the wall | Open Work Work |
|---|---|---|
| 8 | 4.5 s | 4.2 s, round the east end |
| 4 | 3.8 s | 3.5 s, east |
| 0 | 2.8 s | 2.9 s, east |

`wc3_u_pocket` in `t_u_pocket.c` replays the probe through `G_RunFrame` for 8, 4 and 0 a side, with the Footman's
collision of 31: at 16 the wall's units stood apart and the test passed while the probe was slow.

## What still differs

- **Walking.** Wintermaul's left lane (x from -4300 to -3300) still walks faster than in 1.29.2, though it now
  crowds (see [Walking](#walking)), and the 35-Shade wave lacks 1.29.2's waiting heap and pauses less in columns
  ([#969](https://github.com/saschb2b/open-work-work/issues/969)). The shared path budget of
  [Path requests](#path-requests) is not the cause: modelled, it leaves the lane as it was.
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

`move-yield-gap.j` uses the generated script of the [flat map](move-unreachable-goal.md#running-it).
Apply `-obj 'ushd.ucol=0' -obj 'ushd.uabi='` to that map, splice the probe with `route_probe.splice`
without a map name and pack it with `maptool -script`. Use `python3 tools/oww.py retail MAP --result gap.txt`.
Each row gives the pair index, decisecond, two x coordinates and two y offsets.

`zero-collision-columns.j` uses that same map and splice with `--result columns.txt`. Read the unit
index, decisecond, x, y and current order after `COL`. The timer runs to 14 s so a pause and the
end of the order can be distinguished. Set `traffic = 300` for the distant walkers of
[Path requests](#path-requests), and `trafficWalks = false` for the idle control.

`path-queue.j` uses the same map and splice with `--result pathqueue.txt`; set `n` and `dist`. Each
`PQ <index> t=..` row is the first time that Shade left its spot, in hundredths of a second after the orders.

`path-cohorts.j` uses that map and splice with `--result matched.txt`. Read scene,
decisecond, index and integer offsets from spawn after `OBS`.

`path-requeue.j` also uses that map, with `--result requeue.txt`. Set `flood`, `per`, `reach`, and `burn`
for random draws before the scene. Each `RQ t=.. x=.. y=..` row is the walker's place every 0.03 s.

`zero-collision-crowd.j` runs on a flat map whose Shade has collision 0 and no abilities:
`-obj 'ushd.ucol=0' -obj 'ushd.uabi='` in place of the three edits above. Its rows read
`PW <scene> <who> t=.. x=.. y=.. a=.. o=..` with facing in degrees and the current order ID.

Our side runs the same map with `+map Maps/cells.w3x` and writes `cells.txt` to `CustomMapData`. Each row reads
`PC <batch> <n> x=.. y=..`.

Wintermaul was measured with its own script plus two additions. A "unit enters the playable map" trigger writes each
Shade's spot with `Preload`, and the difficulty dialog stays hidden (it pauses a single-player game). The map defeats
Player 0 at 111 s, so the dump ends before that. Retail waits at the loading screen's "press any key", so the run
needs a `--driver` that clicks (512,605) every few seconds (`oww_clicks.Clicker`).

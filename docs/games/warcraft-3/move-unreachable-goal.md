# Moving to an unreachable point

Where a unit ordered to a point it cannot reach stops, measured in 1.29.2 on a flat map (December 2026,
[#685](https://github.com/saschb2b/open-work-work/issues/685)), and [the rule](#the-rule) Open Work Work follows
from it: 43 of the probe's 51 scenes end within 16 units of 1.29.2, and the five bars of part 3 that 1.29.2 kept south
in sequence match its fresh-map runs ([the walk is not capped](#the-walk-is-not-capped)). Into the walled pit on (4)LostTemple the unit
walks round to the pit's far side as 1.29.2's does ([the walled pit](#the-walled-pit)). Squares whose faces tie
still differ ([open](#open)). The early pit and shore endpoints in the original [route traces](route-traces.md)
were deaths.

## Running it

`tools/parity/probes/unreachable.j` draws unwalkable shapes around the point (0, 0) with `SetTerrainPathable` and
orders one unit at a time to that point from outside. It is spliced as the route probe is
([route traces](route-traces.md#running-it)), into a flat map New Map makes:

```bash
maptool -newmap -data War3.mpq -data War3x.mpq -save flat.w3x
maptool -jassgen flat.w3x -data War3.mpq -data War3x.mpq -save gen.w3x   # then mpqtool -mpq gen.w3x cat war3map.j
python3 -c "import sys; sys.path.insert(0, 'tools/parity'); import route_probe as r; \
  open('x.j', 'w').write(r.splice(open('gen.j').read(), open('tools/parity/probes/unreachable.j').read(), 'flat'))"
maptool -script flat.w3x -data War3.mpq -data War3x.mpq -j x.j -save unreach.w3x
```

Retail plays it with `tools/oww.py retail unreach.w3x --result unreachable-flat.txt`; Open Work Work plays it hidden
from `Maps/` of a private home, as `route_probe.py oww` does. `route_probe.py compare` reads both traces. The map is
52 by 52 cells of 32: x runs -3328 to 3328, y -3584 to 3072, and the cell edges lie on multiples of 32.

## Measured

A Peasant (collision 16) unless noted, ordered to (0, 0); the end point after 13 s, and the order then (0 when it
had stopped). The Open Work Work columns of parts 1 to 3 are from before [the rule](#the-rule):

| Scene | Shape around the point | Start | 1.29.2 | Open Work Work |
| --- | --- | --- | --- | --- |
| c1 | solid square, 8x8 cells | (-800, 0) | (-158, 16), 0 | (-16, -144) |
| c2 | solid square, 24x24 | (-1200, 0) | (-411, 24), 0 | (-16, -400) |
| c3 | the same | (0, -1200) | (24, -412), 0 | (-16, -400) |
| c4 | the same | (-1000, -700) | (-407, 8), 0 | (-16, -400) |
| c5 | ring: the 24x24 square's outer two cells | (-1200, 0) | (-412, 24), 0 | (-400, -232) |
| c6 | bar, 48x8 (y -128 to 128) | (-1400, 0) | (2, 176), 0 | (-16, -144) |
| c7 | the same | (0, -900) | (16, -157), 0 | (-16, -144) |
| c8 | the same | (-1400, -900) | (5, -151), 0 | (-16, -144) |
| c9 | 24x24 | (-3000, 0) | (-415, 17), 0 (walking at 13 s) | (-16, -400) |
| c10 | solid square, 64x64 | (-2400, 0) | (-1043, 26), 0 | (-16, -1040) |
| c11 | the same | (-2400, -2400) | (-1039, 27), 0 (walking at 13 s) | (-16, -1040) |
| c12 | 24x24, a Knight | (-1200, 0) | (7, 432), 0, round to the north face | (432, -16) |

c9 and c11 are from the second run, which gave every scene 23 s; the first gave 13, and both were still walking then.
The Open Work Work column is from the same run, where no unit is still walking at the end.

- **1.29.2 stops against the face nearest the point**, 8 to 26 off the point's axis on the +x or +y side, never at a
  corner of the shape. A closed ring counts as a solid block (c5 ends where c2 does).
- **The Peasant takes the face toward its start** (c2, c3, c4, c7, c8, and the west face for c10 and c11), even from
  (-1000, -700), where the west and south faces are equally near the point.
- **Two scenes break a plain "the side facing the start" rule.** From the bar's own axis (c6) the Peasant walks round
  to the north face, 48 from the bar, although the south face is 30 nearer the point. The Knight (c12) walks round to
  the north face although the west face faces it and the Peasant from the same start stops there.
- **Faces on the + side sit one cell farther.** The Peasant stops 23 to 30 from a west or south face, 48 from the
  bar's north face.
- **Open Work Work snapped** the point to the nearest pathable cell, scanning from low y and low x, whatever the
  start: the south face for the Peasant, the east face for the Knight (`CM_ClosestPathablePointForRadiusFlags` in
  `server/sv_routing.c`). Inside the closed ring the point is pathable, so the unit took the router's partial route,
  whose ties went to the longer walk.

### Part 2: sizes, sides, the bar off its axis

The same probe's scenes c13 to c34, run in December 2026 (`unreachable-part.txt` per scene, `unreachable-flat.txt`
after the last). The faces of the 24x24 square are at x and y of -384 and 384; the bar's are at y -128 and 128.

| Scene | Shape | Unit | Start | 1.29.2 | Open Work Work |
| --- | --- | --- | --- | --- | --- |
| c13 | 24x24 | Peasant | (1200, 0) | (444, 16) | (-16, -400) |
| c14 | 24x24 | Peasant | (0, 1200) | (16, 445) | (-16, -400) |
| c15 | 24x24 | Footman (31) | (-1200, 0) | (-406, 26) | (-16, -400) |
| c16 | 24x24 | Footman | (0, -1200) | (23, -409) | (-16, -400) |
| c17 | 24x24 | Footman | (1200, 0) | (442, 16) | (-16, -400) |
| c18 | 24x24 | Footman | (0, 1200) | (16, 441) | (-16, -400) |
| c19 | 24x24 | Knight (32) | (0, -1200) | (432, 6), round to the east face | (432, -16) |
| c20 | 24x24 | Knight | (1200, 0) | (447, 16) | (432, -16) |
| c21 | 24x24 | Knight | (0, 1200) | (16, 446) | (432, -16) |
| c22 | 24x24 | Tauren (48) | (-1200, 0) | (-432, 7) | (-16, -432) |
| c23 | 24x24 | Tauren | (0, -1200) | (8, -432) | (-16, -432) |
| c24 | 24x24 | Tauren | (1200, 0) | (474, 16) | (-16, -432) |
| c25 | 24x24 | Tauren | (0, 1200) | (16, 472) | (-16, -432) |
| c26 | bar | Peasant | (-1400, 200) | (3, 177) | (-16, -144) |
| c27 | bar | Peasant | (-1400, -200) | (5, -145) | (-16, -144) |
| c28 | bar | Peasant | (1400, 0) | (28, 176) | (-16, -144) |
| c29 | bar | Peasant | (0, 900) | (16, 192) | (-16, -144) |
| c30 | bar | Knight | (0, -900) | (28, -181) | (-16, 176) |
| c31 | ring | Peasant | (1200, 0) | (445, 16) | (-39, -400) |
| c32 | ring | Peasant | (0, -1200) | (4, -404) | (-16, -400) |
| c33 | 24x24, to (16, 16) | Peasant | (-1200, 0) | (-406, 26) | (16, -400) |
| c34 | 24x24, to (16, 16) | Peasant | (1200, 0) | (445, 16) | (16, -400) |

Every unit had stopped (order 0). The probe's first lines read `IsTerrainPathable` across the square's faces in both
games: `SetTerrainPathable` closed exactly x and y -384 to 384 (open at -388, closed at -384 and 380, open at 384),
so the offsets below come from the movement, not from the shape.

What part 2 settles and what it suggests:

- **Every size keeps the face toward its start**, Footman and Tauren as the Peasant, from all four sides, and the
  ring counts as solid from every side (c31, c32). A goal on the cell centre (16, 16) ends where (0, 0) does (c33,
  c34).
- **The unit walks to a chosen point, not to the wall.** From the east and the north the end is on the line of the
  goal cell's centre, y or x 16.0 exactly, at 442 to 447 (Peasant, Footman, Knight) and 472 to 474 (Tauren): the
  unit replaced the goal with a point there and walked straight to it. On the west and south faces it ends 6 to 26
  off that line, pressed against the face.
- **That point is a cell farther out on the + side.** For a Peasant: 448 east of the square and 192 north of the bar,
  against -416 west and -160 south (c29 and c7 arrive straight, x 15.8 and 15.9). Both fit a footprint of three
  cells, `[p - 64, p + 32)`, with `p` on a cell corner: the nearest corner whose three cells are open. A Tauren's
  east point (480) fits four cells.
- **Measured from the goal cell's centre (16, 16) the two faces tie**: 432 for a Peasant's -416 and 448. That fits
  "the face toward the start wins a tie", and the bar from its own axis (c6, a tie by path as well) takes the north.
- **The Knight's walk round is bounded.** It walks round the square to the + side from the west (c12) and the south
  (c19), but stays south of the bar (c30, which would cost a 1600-unit walk round). Part 3 measures the bound.

### Part 3: bars and squares of growing length

Scenes c35 to c51 (December 2026). The bars are 8 cells tall (y -128 to 128); the Knight's goal is (0, 0), the
Peasant's (0, 96), a cell nearer the north face. The squares are solid, the Knight starts 816 west of their face.

| Scene | Shape | Unit, start | 1.29.2 | Open Work Work before | now |
| --- | --- | --- | --- | --- | --- |
| c35 | bar 8 | Knight, (0, -900) | (176, 0), the east end | (176, -16) | (176, 16) |
| c36 | bar 16 | Knight | (22, 176), round to the north | (-16, 176) | (16, 176) |
| c37 | bar 24 | Knight | (23, 176), north | (-16, 176) | (16, 176) |
| c38 | bar 32 | Knight | (16, -183), stays south; fresh map (22, 176), north | (-16, 176) | (16, 176) |
| c39, c40 | bars 40, 48 | Knight | (16, -183), south; bar 48 on a fresh map (28, 177), north | (-16, 176) | (16, 176) |
| c41 | bar 8 | Peasant, (0, -900) | (29, 175), north | (-16, 176) | (16, 176) |
| c42 to c44 | bars 16 to 32 | Peasant | (1, 176), north | (-16, 176) | (16, 176) |
| c45, c46 | bars 40, 48 | Peasant | (16, -157), south; fresh maps (29, 176), (31, 176), north | (-16, 176) | (16, 176) |
| c47 | square 32 | Knight, (-1328, 0) | (5, 560), north | (560, -16) | (16, 560) |
| c48 | square 40 | Knight, (-1456, 0) | (-688, 4), west | (688, -16) | (16, 688) |
| c49 | square 48 | Knight, (-1584, 0) | (1, 816), north | (816, -16) | (16, 816) |
| c50, c51 | squares 56, 64 | Knight | (-945, 3), (-1072, 3), west | east | north |

The Knight and the Peasant face the same bars and walk round the same distance, yet at bar 32 the Knight stays south
and the Peasant goes north: whatever bounds the walk counts the straight distance to the goal, which is 96 shorter
for the Peasant. Where 1.29.2 walks round, it ends at the face's middle, never at the bar's corner, which rules out a
bound on each cell's own walk (that picks the nearest corner cell the bound still lets in).

### Offsetting the square

`tools/parity/probes/move-square-offset.j` repeats c47 to c51, then shifts the whole scene 128 east
(including the start and goal), then moves just the start 128 west of the original. Each Knight is created
one second before the order. The table gives its position relative to the square centre when the order
first reads zero. All 15 stopped in both engines.

| Cells | 1.29.2 original | 1.29.2 shifted east | 1.29.2 start farther west | Open Work Work in all three |
| --- | --- | --- | --- | --- |
| 32 | (4, 560) | (4, 559) | (10, 560) | (16, 560) |
| 40 | (-688, 3) | (2, 687) | (5, 687) | (16, 688) |
| 48 | (0, 815) | (0, 816) | (6, 815) | (16, 816) |
| 56 | (-945, 2) | (-948, 2) | (7, 943) | (16, 944) |
| 64 | (-1072, 2) | (-1072, 3) | (6, 1071) | (16, 1072) |

The 40-cell case changes face even though the relative geometry stays the same. In all 15 scenes, the sign
of y just 1.6 seconds into the walk predicted the face in 1.29.2. Every Knight heading slightly south kept
the west face and every Knight heading north walked round. The difference thus shows up before contact.

**Order and layout controls, December 2026.** In the same probe set `scene = 14` and `stride = -1` to play
the layouts backwards. For a fresh map per order, set `remaining = 1` and start at each scene from 0 to 14.
Repack after each change. Each entry below lists the faces in order of increasing side length (32, 40,
48, 56, 64 cells), even for the reverse run. N means north and W west. Every order ended.

| Layout | Forward | Reverse | Fresh | Fresh facing 0.1 s after order (degrees) |
| --- | --- | --- | --- | --- |
| Original | N W N W W | N N W W W | N N W W W | 6.85, 6.85, 4.30, 3.38, 6.85 |
| 128 east | N N N W W | N W W W W | N N W W W | 3.38, 6.85, 6.85, 4.30, 3.38 |
| Start 128 farther west | N N N N N | N W W W W | N W W W W | 6.81, 4.30, 3.38, 2.75, 6.81 |

Reversing the sequence changes eight faces. Open Work Work still goes north in all 15 reverse scenes.
The first order at 40 cells ends at (2.7, 688.0) both at the origin and translated east, but at
(-694.0, 17.6) with the longer approach. At 48 cells the first order ends at (-827.0, 22.3) at the
origin, opposite the forward run's c49. Six identical orders at 40 cells without reopening the square
(`scene = 1`, `remaining = 6`, `fixedLayout = true`) all ended north, x 2.6 to 4.1.
Reopening and repainting it each time (`stride = 0`, four trials) gave the same first four endpoints.
Painting and clearing the 32-cell square without walking there first (`skipOrder = 0`, `remaining = 2`)
also sent the Knight north to (2.7, 688.0). Keeping that first Knight idle through tick 85 instead
(`idleTicks = 85`, matching the first walk) gave (2.6, 688.0). The preceding walk matters even
when the paint operations and their timing match.

What that walk leaves behind depends on its order (`remaining = 2`, `firstTicks = 85` holds the first
trial exactly 85 ticks, [#685](https://github.com/saschb2b/open-work-work/issues/685)):

| First Knight, held 85 ticks | Its end | Second Knight ends |
|---|---|---|
| One order to the blocked centre (`firstGoal = 0`) | (5.0, 560.0) | west, (-688.1, 3.6) at tick 54 |
| One order to a blocked point 256 north of it (`firstGoal = 2`) | (5.1, 560.0) | west, (-688.1, 3.6) at tick 57 |
| One order to open ground 600 north (`firstGoal = 1`) | (-1328.0, 587.9) | north, (2.6, 688.0) at tick 89 |
| 2 to 5 blocked orders 1 s apart (`firstOrders`) | (0.8 to 9.6, 560.0) | north, (2.6, 688.0) at tick 89 |
| No order (`skipOrder = 0`, `idleTicks = 85`) | its start | north, (2.6, 688.0) |

Holding the single-order Knight 60 ticks, still walking at (-191, 560) when removed, or 120 or 160 ticks
gave west as well, at tick 57, 54 and 54. So one search toward a blocked point inside the square sends
the next Knight west, whenever the searcher is removed. A reachable walk,
or a second blocked order, leaves it north. Every first Knight with a blocked order ends on the north
face, so its end point does not decide either. Open Work Work ends north, (16, 688), in all of these.

On unchanged 48- and 56-cell layouts, **all 14 orders ended west** as the gap grew from 816 to 1584
(`scene = 2` or `3`, `fixedLayout = true`, `gapStep = 128.`, `remaining = 7`). On the 56-cell layout
the six gaps from 816 down to 176 also gave west (`gapStep = -128.`). Turning the starting Knight around
(`facing = 180.`, `remaining = 5`, other defaults) preserved all five original forward faces.

The early turn cannot identify the face. Every fresh order started towards positive y. In reverse
scene 11 the Knight reached y 217.6 at 1.6 s and then returned to the west face at (-697, 24.9).
In reverse scene 5 it started towards negative y but ended north. Read the order and final position
together. Tick 10 samples immediately before the order, ticks 11 to 13 sample the turn, and the last
column is `GetUnitFacing`, which lags the change in travel direction.

### One fresh order per map

`tools/parity/probes/move-walk-cap.j` paints one square or bar and gives one order on a fresh map (globals
`shape`, `h`, `hh`, `utype`, `sx`, `sy`, `gx`, `gy`), so no earlier search can change the answer. Each run takes
about 17 s in `tools/oww.py retail MAP --result walkcap.txt`. December 2026, a Knight unless noted:

| Scene | Start | 1.29.2 | Distance to (0, 0) |
|---|---|---|---|
| 40-cell square | (-1456, 0), gap 816 | north, (6.2, 688.0) | 688.0 |
| 48-cell square | (-1072, 0), gap 304 | east, (816.0, 29.2), round the north face | 816.5 |
| 48-cell square | (-1328, 0), gap 560 | east, (816.0, 25.2) | 816.4 |
| 48-cell square | (-1456, 0), gap 688 | east, (816.0, 25.4) | 816.4 |
| 32-cell bar, Peasant to (0, 96) | (0, -1000) | north, (30.8, 176.0) | |
| 32-cell bar, Peasant to (0, 96) | (0, -1200) | north, (31.1, 176.0) | |

**Gaps and sizes, December 2026** (one fresh map each through `move-walk-cap.j`, Knight to (0, 0)). The 48-cell
square from gaps 752, 784, 816, 848, 880, 944 and 1072 went east every time, to (816.0, 22 to 29), after 10.3 to
11.7 s; Open Work Work goes north to (16, 816) in 5.5 to 5.7 s. From gap 816 the sizes give:

| Square (cells) | 32 | 40 | 44 | 48 | 52 | 56 | 64 |
|---|---|---|---|---|---|---|---|
| 1.29.2 | north | north | north, (10.2, 752.5) | east, (816.0, 25.1) | north, (8.8, 880.7) | north, (2.7, 944.0) | east, (1072.0, 29.0) |
| Open Work Work | north | north | north, (16, 752) | north, (16, 816) | north, (16, 880) | north, (16, 944) | north, (16, 1072) |

The north and east stand cells tie exactly from the goal cell's centre at every size, and neither the size's parity
nor an alignment of the faces to 128 or 256 units splits 48 and 64 from the others. The earlier first order that
stopped west at (-827, 22) came from `move-square-offset.j`'s fresh mode ([offsetting the
square](#offsetting-the-square)); this probe never stopped west.

The 40-cell scene and the 48-cell scene from gap 688 share the start and the goal, yet one ends north
and the other walks on round to the east. The east walk is about 2700 units, so no cap on the walk, on
the straight distance to the stand cell, or on an A* search's expanded cells fits both. The bars rule
out a cap of about 1860 units on the walk: they walk 1946 and 2138 and still go north.

Read with the earlier endpoints, **the faces 1.29.2 chooses between are near ties**. On the 40-cell square
the west end is 688.1 from the goal and the north end 688.0. On the 56- and 64-cell squares the west ends
are 945 and 1072 against 943 and 1071 north. On the 48-cell square the east end is 816.4 against
816 north. Which tied face wins depends on detail below a cell that the probe cannot see, and an earlier
search changes it ([offsetting the square](#offsetting-the-square)). Open Work Work goes north in all of these,
within 2 units of 1.29.2's distance.

### The walk is not capped

Part 3's Knight south of bars 32 to 48 and Peasant south of bars 40 and 48 came from scenes played one after another
on one map. Played as one fresh order per map (`move-walk-cap.j`, whose `hh` sets the bar's half-height, December
2026), 1.29.2 walks round every time:

| Bar (x half, y half) | Unit, start, goal | 1.29.2 | Walk over straight |
|---|---|---|---|
| 512, 128 | Knight, (0, -900), (0, 0) | (22, 176), north | about 2.0 |
| 768, 128 | Knight, the same | (28, 177), north | about 2.4 |
| 128, 128 | Knight, the same | (176, 6), the east end | |
| 640, 128 | Peasant, (0, -900), (0, 96) | (29, 176), north | about 2.0 |
| 768, 128 | Peasant, the same | (31, 176), north | about 2.3 |
| 640, 128 | Peasant, (0, -500) and (0, -176), (0, 96) | (28, 176), north | |
| 96, 192 | Peasant, (144, 0), (-88, 0) | (-111, 29), west | about 2.8 |
| 96, 192 | Peasant, (144, 0), (-72 to -24, 0) | (-111, 3 to 29), west | |
| 192, 384; 384, 768; 768, 1536 | Peasant, 48 east, 8 inside the west face | west, (-208, 28), (-400, 30), (-784, 30) | about 2.2 |
| 96, 768 | Peasant, (144, 0), (-88, 0) | (-112, 28), west | about 7 |
| 96, 1536 | the same | (-113, 31), west, after 19.5 s | about 13 |
| 96, 2816 | the same | still walking round at 30 s, past the far end | about 25 |

The cap of twice the straight distance had the Peasant 48 east of a bar stay where it stood, on the east face, in every
row from (144, 0); now it walks round. `wc3_move_unreachable_goal.a_fresh_order_walks_round_however_far` and
`a_walk_round_a_bar_is_taken` assert these. The uncapped search used to flood the whole region for each
order. It can now reuse [the region labels](#the-rule).

### The walled pit

`tools/parity/probes/move-into-pit.j` (December 2026) orders one Peasant at a time into the pit on (4)LostTemple: x
-2864 to -2192, y 784 to 1456, walkable but closed by cliffs. The ground outside nearest the point (-2384, 1232) is
(-2592, 1456), on the far side; from the east it is 3300 to 4100 units round the west, past the tree line at y 560.
Each scene is 24 s. The historical table below includes the map's original camps and records position
without life. "Before" is Open Work Work with the capped search, from a 13.5 s run.

| Scene | Start, point | 1.29.2 | Open Work Work before | after the region search |
| --- | --- | --- | --- | --- |
| q1 | (-1500, 1232), (-2384, 1232) | stops on the way at (-2952, 560) after 12 s and 2129 units | (-1760, 1224), at the tree column | (-2576, 1456), 4243 units |
| q2 | (-2000, 1900), the same | (-2592, 1456) after 23 s and 4063 units | (-2000, 1232), the near wall | (-2576, 1456), 4140 |
| q3 | (-1600, 700), the same | (-2592, 1456) at 18 s, then on to (-2200, 1840) | (-2000, 1232) | (-2576, 1456), 3017 |
| q4 | (-1500, 1232), (-2700, 900) | (-2712, 624) after 21 s and 3626 units | (-1480, 1080) | the same |

- **1.29.2 walks round to the far side**, the region's ground nearest the point, 5.4 times the straight distance
  from the north-east (q2). A 40 s run of q1 to q3 and of q1 with three other Peasants ordered in the same frame, as
  the route probe's s4 does: q2 and q3 stop at (-2592, 1456) after 22.5 s and 18 s, and so does the Peasant ordered
  with the others, after 3556 units. From the south (-2384, 200) and the west (-3300, 1400) it gets there too.
- **Check life before inferring a stop.** Three runs of q1 ended at (-2952, 560) with life unknown.
  In the route probe's s4, ordered a second after creation, the Peasant died at (-2261, 324).
- **q4's point is not walkable** (inside the pit's south cliff), so it takes the capped search. Open Work Work's
  reaches (-2704, 624), where 1.29.2 ends, within its cap of 2490, so its static map has a shorter way there than
  the walk round the tree line's west end that 1.29.2 takes (3626 units, 2.9 times the straight distance, beyond
  the flat map's cap of 2). The old trace stayed at (-1632, 1000) from 3 s on.

Recorded again with `tools/oww.py parity tools/parity/probes/move-into-pit.j --record` (December 2026, the parity
harness's midnight, camps asleep), q1 walked round with 220 life to (-2592, 1456) at 20 s in both 1.29.2 runs, where
Open Work Work stops at (-2576, 1456) at 19 s; q2 and q3 match as well. The three earlier q1 ends at (-2952, 560) are
not reproduced. q4 ends at (-2712, 624) at 23 s in 1.29.2 and at (-2704, 624) at 11 s here: the same stand point by a
shorter way.

With the camp removed and a one-second wait before each order, the Peasant from the east ended q1 at
(-2589, 1455) in 1.29.2 and (-2576, 1456) here. On q4 the endpoints were (-2714, 624) and (-2704, 624).
All four had order zero and 220 life at second 25.

**The Shade's detour (#2008).** In `unit-detection-reach.j` the detector requested at (2000, -1500)
actually stands at (2096, -1424), in a different walkable region from (500, -1500). In two 1.29.2 runs
a Peasant at speed 350, a Shade and a Shade without Agho all passed (800, -1494) after one second
and (1150, -1490) after two. All three went southwest in Open Work Work. Changing hover terrain
permissions would leave the Peasant's detour.

`route-sides.j` removes the camps and the detector. Both engines placed a Peasant at the click, at
(1712, -1424) west and at (2352, -1680) southeast. Four Peasants then approached the click together.
All ended with order zero by 15 s. Both retail runs agreed.

| Start | 1.29.2 | Open Work Work |
|---|---|---|
| (500, -1500) | (1696, -1487) | (2399, -1793) |
| (2704, -1808) | (1700, -1296) | (2352, -1680) |
| (1360, -1808) | (1707, -1428) | (2391, -1679) |
| (1808, -2608) | (1704, -1360) | (2367, -1709) |

The old search picked the southeast cell (8 cells on each axis, closer by straight distance than 12 west).
`stand-far.j` isolates that choice on Lost Temple. A Peasant starts 24 cells west of a closed pocket.
With the west edge 10 through 16 cells away, retail always ended west, whereas the engine went
southeast from 12 on. With the corner southwest instead, **both** went to the corner from 12 on.
The control used bounds of 21 cells north, south and east and continued to 18 west. These are
successive orders on one map. Neither a blanket preference for the starting side nor a change to
straight distance alone explains both the four approaches and the corner control.

`route-alone.j` sends the four Peasants separately, east first. Both 1.29.2 runs ended west at
(1703, -1415), (1701, -1425), (1707, -1429) and (1703, -1425), all with order zero. The eastern
Peasant walked northeast first, through (2907, -1528) after one second. Here all four stopped at
(2352, -1680). Neither a crowd nor the western Peasant searching first accounts for the west stop.

`stand-mirror.j` opens a margin around the pocket and rotates the corner through all four quadrants.
From 21 cells west, retail took either western corner (8 cells on each axis) but stayed on the west
face when either eastern corner was open. From 21 cells east it took either eastern corner and stayed
east for both western ones. Open Work Work originally chose the corner in all eight cases. The mirrored result rules
out a fixed compass preference. Applying it as a starting-side rule would break the eastern Peasant above.

`stand-click.j` keeps the start at (2704, -1808) and changes only the click. The Peasant reached
(2352, -1680) directly. Clicking along the diagonal back toward the island, through (2128, -1456),
also ended there within 6 units. One cell farther northwest, (2096, -1424), sent it around to
(1709, -1421). The southeast corner is reachable. Open Work Work stays southeast for that click.
Both go west for the detector's requested position (2000, -1500), which is why the detector's actual
position matters. These probes run through
`python3 tools/oww.py parity tools/parity/probes/stand-click.j --record --timeout 150` and likewise
for the other filenames.

**Isolating the edge click.** Run
`python3 tools/oww.py parity tools/parity/probes/stand-rim.j --record --timeout 150`.
Cases 0–3 start west and move the click east one cell at a time from (2096, -1424).
Cases 4–7 repeat from the east at the pit, starting with q1. Rows give case, half-second tick,
x and y after one second and at rest or timeout. Both retail runs agreed. Case 0 reached (895, -1494)
after one second and stopped at (1706, -1425). **One cell east**, still on the same island, the walker
went southwest first and stopped at (2351, -1694). Cases 2 and 3 also went southeast. At the pit,
q1 ended at (-2579, 1456). Choosing the facing wall for every corner beyond the click broke q1,
stopping at (-2000, 1232). The island click is on the edge facing the walker, q1 is inside walkable ground.

`M_MoveStandPoint` now checks that edge for a walkable click in a different region. If the nearest
cell lies diagonally beyond the click (negative dot product of the offsets to walker and cell), look
toward the walker along the dominant axis. The adjacent footprint must be blocked. Take the first
cell of the walker's region on that axis only if the entire segment to it clears the footprint.
This uses the existing labels and leaves the shared field alone. The tests in `t_stand_corner.c`
cover mirrored approaches, the next click, an intervening blocker, the pit and a completed order.

All eight mirrored endpoints now land within 16 units of retail, though the four walks to the
face finish sooner. In `unit-detection-reach.j`, the distance at 5.5 s fell from 1958 to 408
(retail 432). The second walker stays 429 away throughout. Retail's first walker moves away again
after arrival, reaching 807 at 7 s, while ours stays 384 away. The eastern approach in `stand-click.j`
still differs. In case 5 of `stand-rim.j`, one cell east of q1, retail stops at (-1993, 1232)
and the engine still walks round to (-2576, 1456). The edge check covers the initial detour.

### The shore

`tools/parity/probes/move-shore.j` isolates the water order from s4 on (4)LostTemple. The original loop
over players 0 to 15 left three trolls and a golem in slot 24. With that camp present, seven of the first
eight retail Peasants died, including scene 0 at (2118, -7217). Only scene 3 survived, with 31 life.
All eight lived here ([#1114](https://github.com/saschb2b/open-work-work/issues/1114)).

**Why scene 7 started in different places** ([#1098](https://github.com/saschb2b/open-work-work/issues/1098)).
After seven approaches, one troll stood at (1550, -7126) in 1.29.2. Here the three
trolls still stood at their starting points. Both games reported all 11 by 11 walk cells around
(1600, -7072) open and no trees within the surrounding 400 by 400 square. On a fresh map all six
placement requests agreed, both before and after removing the camp.

`shore-placement.j` removes the camp and puts back one paused unit at a time. Both games place the
Peasant requested at (1600, -7072) as follows, sampled immediately after `CreateUnit` without an order.

| Blocker | Position | Peasant in both games |
| --- | --- | --- |
| Golem at map start | (1538.6, -7131.2) | (1648, -7088) |
| Troll before retail scene 7 | (1550, -7126) | (1648, -7088) |
| Troll at map start | (1446, -7310) | (1600, -7072) |
| None | | (1600, -7072) |

With the camp removed, the one-second delay trial from (1600, -6400) to (3728, -7024) ended at
(2340, -7311) in 1.29.2 and (2352, -7312) here. Both Peasants had 220 life and order zero.

**The route round the tree** ([#1149](https://github.com/saschb2b/open-work-work/issues/1149)). The same order
with the camp in place and the clock at midnight (`shore-attack.j`) shows the two routes split from the first
step, though both end at the same stand point. An LTlt at (2112, -6976) (4 by 4 cells, x 2048 to 2176, y -7040 to
-6912) stands between the Peasant and (2352, -7312):

| | First leg | Then | Length |
| --- | --- | --- | --- |
| Open Work Work | straight to (2032, -6896), the tree's north-west corner | down its west face to (2032, -7056), then (2288, -7312) | about 1244 |
| 1.29.2 | straight to about (2030, -7176), 120 below the tree's south-west corner | east-south-east to the point | about 1226 |

Ours was a complete bounded route (`CM_FindBoundedPath`, status complete, four turns) that hugs the corners. 1.29.2's
first leg turns 120 below a corner that it could have cut. The two lengths are within 20, a near tie of the kind
[above](#one-fresh-order-per-map), so no rule follows from one scene. That route cost the Golem 0.56 s
in the original measurement (3.70 s to its first swing here and 3.14 s in 1.29.2).

On `a35b3c0fc`, `python3 tools/oww.py parity tools/parity/probes/shore-attack.j --record` gave a first
swing at 3.20 s from (1800, -6914), versus 3.14 s from (1740, -6925) in both retail runs. The first
hit landed for 48 at 3.50 versus 3.44 s. The second landed at 5.20 versus 5.30 s. The original missed
hit no longer reproduces, though the approach positions still differ.

`tools/parity/probes/lt-tree-route.j` (December 2026) repeats the route with the camp removed, from eight starts north-
west of the tree to (2340, -7312); eight more start and goal pairs round the tree were run from a copy of it. Retail's
walkable ground there (an item put on every 16th point) is the tree and the shore south-east of it, and every point of
our routes lies on it, so the two games differ in the route they choose, not in the map.

- **1.29.2 never goes by the tree's north-west corner.** Where its route hugs the tree, the first leg runs straight to
  the south-west corner and round it. Ours took its first turn at the north-west corner and walked down the west face,
  17 to 29 farther, in six of the sixteen scenes. `CM_FindBoundedPath` kept at most 16 cells of the A* path per turn,
  and from the north-west 16 cells end at that corner. It now keeps the whole clear run (`t_route_face_waypoint.c`):
  to (2280, -7250) the route runs straight to (2014, -7014), 1106 long, where 1.29.2's ran to (2010, -7021), 1103
  plus its 10-unit stop. On Lost Temple the Golem's first swing comes at 3.3 s instead of 4.0 s (1.29.2: 3.14 s).
- **1.29.2 does not cut straight to a goal south of the tree** when that line clears the corner by 72 to 100: it turns
  near (2030, -7180) first, 13 to 27 longer. No rule fits yet; ours still goes straight.

For the shore and square offset probes, use `route_probe.splice` without the third argument so it calls
`Probe_Start()`. For the shore, take `war3map.j` from `Maps/(4)LostTemple.w3m` and pack into a copy of that
map. For the squares, use the generated flat map [above](#running-it). Run each packed map through
`python3 tools/oww.py retail MAP --result NAME --timeout 310` with `water.txt`, `delay.txt` (repeat)
or `squares.txt`. Use `shore-placement.txt` for the blocker control and `move-into-pit.txt` for the pit.

## The rule

`M_MoveStandPoint` (`games/warcraft-3/game/skills/s_move_stand.c`) resolves a Move order's point, from JASS and from
a single unit's click, and `CM_ClosestReachablePointWithinForRadiusFlags` (`server/sv_routing.c`) does the search:

1. A point the unit can stand on and get to is kept as it is. A walker's point in another walkable region
   (`CM_StaticRegionForRadius`: a walled pit, the far side of a gap narrower than its footprint) is not one it can
   get to. The unit walks round to its own region's cell
   nearest the goal however long the walk ([the walled pit](#the-walled-pit)), subject to the facing-edge
   check above for diagonal openings beyond a disconnected click. Other movers keep the point, since
   the region labels know walking only. The labels of each footprint size are kept until the pathing changes, so orders that alternate between
   sizes do not flood the map each time.
2. Otherwise the target is the **stand cell nearest the goal's cell**, distance measured from the goal cell's centre
   with the unit's footprint (`1 + floor(collision / 16)` cells, `x - n/2 .. x + (n-1)/2`). From the goal cell's
   centre a square's faces then tie for an even footprint (Peasant, Footman, Tauren) and the + side is a cell nearer
   for the Knight's three, which is why the Knight alone walks round. A tie goes to the cell nearer the centre of the
   unit's own cell, then the higher y, then the higher x.
3. For an [uncapped walk](#the-walk-is-not-capped), the ring scan accepts only cells labelled with the
   mover's region. The labels use four neighbours. The price flood permits diagonals only with both
   side cells open, so the two searches reach exactly the same cells. Without current labels, with a
   different pathing mask or with a walk budget, the price flood still resolves reachability.

`t_stand_region_cost.c` checks an exact reachable click, a blocked wall and eight orders into an isolated
pocket from alternating sides. Reusing the region labels cut heatmap queue pops from 34,992 to zero on
the 64×64 fixture, with one region build either way. It also checks a limited walk and opening the pocket
before the labels are rebuilt.

Until #685's fresh-map runs the search was capped at twice the straight distance, fitted on scenes played one after
another on one map. A pathable goal inside a closed ring is in another region, so the
search takes the unit to the face toward it (c5, c31, c32): the faces tie and the tie goes to the start. Before step 1 knew regions the order kept that
goal, and the router's partial route (`path_search_bounded_filtered`) reached the same face only where the region's
nearest cell was on that side: in LostTemple's pit it was on the far side, a long walk round, and the Peasant went
back and forth at the near wall's corner for good. `games/warcraft-3/game/tests/t_move_unreachable_goal.c` asserts
parts 1 to 3 except the three squares below; `t_move_unreachable_region.c` a pocket of the pit's shape.

## Open

- **Squares of 40, 56 and 64 cells** (c48, c50, c51) differ in the original sequence. The
  [layout controls](#offsetting-the-square) also reverse c49. Those faces are near ties, within 2 units
  of the goal distance ([one fresh order per map](#one-fresh-order-per-map)), and earlier searches decide
  them. A cap or a tie rule of the current grid alone cannot reproduce them.
- **On a fresh map the 48- and 64-cell squares end east** in 1.29.2 and north here, an exact tie of the stand
  cells ([gaps and sizes](#one-fresh-order-per-map)); the other sizes from 32 to 56 end north in both.
- **q4 into the pit** ends where 1.29.2's does, 12 s sooner, by a shorter way than its walk round the tree line.

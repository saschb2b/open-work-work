# Moving to an unreachable point

Where a unit ordered to a point it cannot reach stops, measured in 1.29.2 on a flat map (December 2026,
[#685](https://github.com/saschb2b/open-work-work/issues/685)), and [the rule](#the-rule) Open Work Work follows
from it: 48 of the probe's 51 scenes end within 16 units of 1.29.2. Into the walled pit on (4)LostTemple the unit
walks round to the pit's far side as 1.29.2's does ([the walled pit](#the-walled-pit)). Three squares, two pit scenes
and the water scene of the [route traces](route-traces.md) still differ ([open](#open)).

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
| c38 | bar 32 | Knight | (16, -183), stays south | (-16, 176) | (16, -176) |
| c39, c40 | bars 40, 48 | Knight | (16, -183), south | (-16, 176) | (16, -176) |
| c41 | bar 8 | Peasant, (0, -900) | (29, 175), north | (-16, 176) | (16, 176) |
| c42 to c44 | bars 16 to 32 | Peasant | (1, 176), north | (-16, 176) | (16, 176) |
| c45, c46 | bars 40, 48 | Peasant | (16, -157), south | (-16, 176) | (16, -144) |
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
The offset and scene order both changed, so these rows alone cannot tell a map grid effect from the state
left by earlier searches.

### The walled pit

`tools/parity/probes/move-into-pit.j` (December 2026) orders one Peasant at a time into the pit on (4)LostTemple: x
-2864 to -2192, y 784 to 1456, walkable but closed by cliffs. The ground outside nearest the point (-2384, 1232) is
(-2592, 1456), on the far side; from the east it is 3300 to 4100 units round the west, past the tree line at y 560.
Each scene is 24 s; "before" is Open Work Work with the capped search, from a 13.5 s run.

| Scene | Start, point | 1.29.2 | Open Work Work before | now |
| --- | --- | --- | --- | --- |
| q1 | (-1500, 1232), (-2384, 1232) | stops on the way at (-2952, 560) after 12 s and 2129 units | (-1760, 1224), at the tree column | (-2576, 1456), 4243 units |
| q2 | (-2000, 1900), the same | (-2592, 1456) after 23 s and 4063 units | (-2000, 1232), the near wall | (-2576, 1456), 4140 |
| q3 | (-1600, 700), the same | (-2592, 1456) at 18 s, then on to (-2200, 1840) | (-2000, 1232) | (-2576, 1456), 3017 |
| q4 | (-1500, 1232), (-2700, 900) | (-2712, 624) after 21 s and 3626 units | (-1480, 1080) | the same |

- **1.29.2 walks round to the far side**, the region's ground nearest the point, 5.4 times the straight distance
  from the north-east (q2). A 40 s run of q1 to q3 and of q1 with three other Peasants ordered in the same frame, as
  the route probe's s4 does: q2 and q3 stop at (-2592, 1456) after 22.5 s and 18 s, and so does the Peasant ordered
  with the others, after 3556 units. From the south (-2384, 200) and the west (-3300, 1400) it gets there too.
- **A Peasant alone from the east stops on the way**, at (-2952, 560), in three runs (q1), and stays. In the route
  probe's s4, ordered a second after it was made, it stopped at (-2261, 324) after 7.6 s. What stops it is not known.
- **q4's point is not walkable** (inside the pit's south cliff), so it takes the capped search. Open Work Work's
  reaches (-2704, 624), where 1.29.2 ends, within its cap of 2490, so its static map has a shorter way there than
  the walk round the tree line's west end that 1.29.2 takes (3626 units, 2.9 times the straight distance, beyond
  the flat map's cap of 2). The Peasant does not find that way: it stands at (-1632, 1000) from 3 s on.

### The shore

`tools/parity/probes/move-shore.j` isolates the water order from s4 on (4)LostTemple. It removes the map's
non-structures as s4 does, then creates one Peasant at a time and orders it immediately. Each row below is the
first whole second at which the order reads zero. The goal's y is always -7024.

| Scene | Start | Goal x | 1.29.2 | Open Work Work |
| --- | --- | ---: | --- | --- |
| 0 | (1600, -6400) | 3728 | (2118, -7217) | (2352, -7312) |
| 1 | same | 3344 | (2098, -7206) | (2296, -7300) |
| 2 | same | 2960 | (2053, -7181) | (2314, -7306) |
| 3 | same | 2576 | (2278, -7182) | (2288, -7184) |
| 4 | same | 2192 | (1953, -6848) | (2192, -7056) |
| 5 | (1600, -6624) | 3728 | (1957, -6976) | (2333, -7308) |
| 6 | (1600, -6848) | 3728 | (2095, -7144) | (2345, -7329) |
| 7 | (1600, -7072) requested | 3728 | (2073, -7208) | (2278, -7304) |
| 8 | (1600, -7296) | 3728 | (2082, -7463) | (2333, -7316) |
| 9 | (1803, -6735) | 3728 | (2116, -7171) | (2333, -7313) |
| 10 | (2352, -7312) | 3728 | (2352, -7312) | (2226, -7310) |

Scene 0 has s4's coordinates, yet 1.29.2 walks past s4's stop. Starting at that stop (9) also lets it
walk on. Starting at Open Work Work's stop (10) leaves it there. A single fixed shore point for this goal
cannot explain these orders. In scene 7, CreateUnit itself moved the start to (1648, -7088) in 1.29.2
([#1098](https://github.com/saschb2b/open-work-work/issues/1098)).

`tools/parity/probes/move-shore-repeat.j` keeps scene 0's coordinates for five consecutive trials in 1.29.2.
Alone, the Peasant stops at (2118, -7217) when ordered immediately and (2098, -7206) after a one-second
delay. With the three other s4 orders, both timings give (2068, -7189). Repeating the first trial at the
end gives (2103, -7209). Neither delay nor simultaneous orders reproduce the full route trace's early stop.
The next comparison should keep s4's 160-second lead-in and vary which earlier scenes issue orders.

For the shore and square offset probes, use `route_probe.splice` without the third argument so it calls
`Probe_Start()`. For the shore, take `war3map.j` from `Maps/(4)LostTemple.w3m` and pack into a copy of that
map. For the squares, use the generated flat map [above](#running-it). Run each packed map through
`python3 tools/oww.py retail MAP --result NAME --timeout 310` with `water.txt`, `delay.txt` (repeat)
or `squares.txt`.

## The rule

`M_MoveStandPoint` (`games/warcraft-3/game/skills/s_move_stand.c`) resolves a Move order's point, from JASS and from
a single unit's click, and `CM_ClosestReachablePointWithinForRadiusFlags` (`server/sv_routing.c`) does the search:

1. A point the unit can stand on and get to is kept as it is. A walker's point in another walkable region
   (`CM_StaticRegionForRadius`: a walled pit, the far side of a gap narrower than its footprint) is not one it can
   get to, and goes through the steps below without step 3's cap: the unit walks round to its own region's cell
   nearest the goal however long the walk ([the walled pit](#the-walled-pit)). Other movers keep the point, since
   the region labels know walking only. The labels of each footprint size are kept until the pathing changes, so orders that alternate between
   sizes do not flood the map each time.
2. Otherwise the target is the **stand cell nearest the goal's cell**, distance measured from the goal cell's centre
   with the unit's footprint (`1 + floor(collision / 16)` cells, `x - n/2 .. x + (n-1)/2`). From the goal cell's
   centre a square's faces then tie for an even footprint (Peasant, Footman, Tauren) and the + side is a cell nearer
   for the Knight's three, which is why the Knight alone walks round. A tie goes to the cell nearer the centre of the
   unit's own cell, then the higher y, then the higher x.
3. An A* search from the unit heads there, capped at **twice the straight distance from the unit to the goal**: a
   cell is searched while its walk plus its straight distance to that stand cell stays within the cap. Reached, the
   stand cell is the point.
4. Not reached, the point is the searched cell nearest the goal's cell, with the same ties: the face toward the start.

The cap was fitted on a walk model of the probe (octile walk on 32-unit cells with the same footprint): every bar and
face scene fits 1.86 to 2.03 times the straight distance, so 2.0. A pathable goal inside a closed ring is in another region, so the
uncapped search takes the unit to the face toward it (c5, c31, c32): the faces tie and the tie goes to the start. Before step 1 knew regions the order kept that
goal, and the router's partial route (`path_search_bounded_filtered`) reached the same face only where the region's
nearest cell was on that side: in LostTemple's pit it was on the far side, a long walk round, and the Peasant went
back and forth at the near wall's corner for good. `games/warcraft-3/game/tests/t_move_unreachable_goal.c` asserts
parts 1 to 3 except the three squares below; `t_move_unreachable_region.c` a pocket of the pit's shape.

## Open

- **Squares of 40, 56 and 64 cells** (c48, c50, c51): 1.29.2 stays on the west face, but walks round the 32- and
  48-cell squares to the north. No bound on the walk, on the walk plus the distance left, or on each cell's walk fits
  that order; the rule takes the north face for all five.
- **The walled pit's q1 and q4** ([the walled pit](#the-walled-pit)): 1.29.2's Peasant alone from the east stops on
  the way round, Open Work Work's walks on to the far side; into the cliff by the pit (q4) Open Work Work's does not
  get round the tree line to the point it picked, which is 1.29.2's.
- **The water scene.** Into deep water 1.29.2 stops 1953 from the point after 401 units at
  (1803, -6735); Open Work Work walks 1240 units to (2352, -7312), as before ([route traces](route-traces.md)).

# Moving to an unreachable point

Where a unit ordered to a point it cannot reach stops, measured in 1.29.2 on a flat map (December 2026,
[#685](https://github.com/saschb2b/open-work-work/issues/685)). The rule is not settled yet, so Open Work Work keeps
its own: the open questions are at the end. On stock maps the pit and water scenes of the
[route traces](route-traces.md) differ too.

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
had stopped):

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
- **Open Work Work** snaps the point to the nearest pathable cell, scanning from low y and low x, whatever the start:
  the south face for the Peasant, the east face for the Knight (`CM_ClosestPathablePointForRadiusFlags` in
  `server/sv_routing.c`). Inside the closed ring the point is pathable, so the unit takes the reachable fallback
  (`CM_ClosestReachablePointForRadiusFlags`), which scans the same way.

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
- **The Knight does not fit yet.** It walks round the square to the + side from the west (c12) and the south (c19),
  but stays south of the bar (c30, which would cost a 1600-unit walk round). A search bounded by its cost, which
  would also explain the stock-map cases below, is the next thing to test.

## Open

- The rule, from part 2's leads: the three-cell footprint and the corner it stands on, the tie measured from the
  goal cell's centre, and why the Knight walks round the square and not round the bar. Bars and squares of growing
  length, with the Knight and the Peasant, would show whether the walk round is bounded by its cost.
- The stock-map scenes: into the enclosed pit on (4)LostTemple 1.29.2 stops 916 from the point after 7.6 s, farther
  than its start (884); the nearest point it can reach is about 272 from it. Into deep water it stops 1947 from the
  point after 401 units; the nearest point it can reach, with the trees, is about 1406 from it. Neither is the
  nearest reachable point ([route traces](route-traces.md)).
- Then `t_move_unreachable_goal.c` asserting the rule.

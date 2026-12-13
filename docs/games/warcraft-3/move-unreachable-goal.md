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
| c9 | 24x24 | (-3000, 0) | (-546, 24), walking west face on | (-623, -389), walking |
| c10 | solid square, 64x64 | (-2400, 0) | (-1043, 26), 0 | (-323, -1037), walking |
| c11 | the same | (-2400, -2400) | (-1040, -547), walking up the west face | (-255, -1176) |
| c12 | 24x24, a Knight | (-1200, 0) | (7, 432), 0, round to the north face | (432, -16) |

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

## Open

- The Knight and other sizes from each side, and the bar from starts off its axis.
- c9 and c11 to their end: the probe now gives a scene 23 s, the measured run gave 13.
- The stock-map scenes: into the enclosed pit on (4)LostTemple 1.29.2 stops 916 from the point after 7.6 s, into deep
  water 1953 from it after 2.3 s, both far from the nearest reachable point ([route traces](route-traces.md)).
- Then the rule, and `t_move_unreachable_goal.c` asserting it.

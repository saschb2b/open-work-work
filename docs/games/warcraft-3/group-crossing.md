# Groups crossing

How two walkers meeting head-on pass each other (issue [#686](https://github.com/saschb2b/open-work-work/issues/686)).
The code is `move_crossing_side` and `unit_desired_heading` in `games/warcraft-3/game/skills/s_move.c`; the test is
`games/warcraft-3/game/tests/t_group_crossing.c`.

## What 1.29.2 does

Route probe scene s5 ([routes traced against 1.29.2](route-traces.md)): two blocks of eight Footmen on
(4)LostTemple's open ground, 2 across and 4 along y, 2400 apart, each given one `GroupPointOrder` "move" to the
other's start. Up to 300 from their points the Footmen walk 2253 units on average and 2418 at most, against a straight
line of about 2100, and come within 300 after 8.3 to 11.4 s.

Retail has no fixed passing side. Of the 20 pairs from the two groups that came within 100 of each other, 12 passed
keeping right and 8 keeping left ([how to measure](#how-to-measure)).

## The rule

`unit_desired_heading()` tries the straight step, then the 15° fan of `CM_SlideRoute()`. A blocked walker searches
the side its facing is turned to first ([crowd contact](pathfinding.md#crowd-contact-and-no-marching)). When the unit
blocking the straight step (`trymove_blocker`) is a walker whose own goal lies the other way (the dot product of the
two goal directions is negative), the search takes the side away from that walker instead: right when the walker is
left of the goal line, left otherwise, starting from straight ahead. The two walkers use the same rule on each other,
so they part.

What it replaced: each walker kept its facing's side. Two Footmen meeting head-on, one turned left and the other
right, turn the same way across the map. They then walked side by side, each in the other's straight step, for up to
1400 units before one got ahead.

A walker bound the same way (a groupmate), a standing unit and a structure keep the facing rule, so a line of
standing allies is still passed on one side ([crowd contact](pathfinding.md#crowd-contact-and-no-marching)). The rule
uses only the blocker's position and goal, so the save layout does not change.

## Measured

| Run | Mean path to within 300 | Longest |
|---|---|---|
| 1.29.2, s5 | 2253 | 2418 |
| Open Work Work before, s5 | 2715 | 3726 |
| Open Work Work after, s5 | 2327 | 2646 |
| `wc3_group_crossing`, flat test map, before | 3208 | 4725 |
| `wc3_group_crossing`, after | 2282 | 2511 |

The issue's bound is 10% above 1.29.2's mean (2478); the test asserts it on the flat map, where every Footman must
also come within 300 of its point.

## How to measure

```sh
python3 tools/parity/route_probe.py build --out DIR
python3 tools/parity/route_probe.py oww --out DIR
python3 tools/parity/route_probe.py compare RETAIL/routes-lt.txt DIR/oww/routes-lt.txt
```

The retail trace comes from `tools/oww.py retail` on the same built map ([measuring retail](../../retail-measurement.md)).
The path to within 300 sums each unit's `P` lines from its `O` line until it first comes within 300 of the order
point. The passing side is read at each a/b pair's closest approach: group a walks east, so a pair where the b
Footman is north of the a Footman kept right.

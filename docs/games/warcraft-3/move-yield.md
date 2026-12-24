# Walkers standing aside

How a walker stands for a moment while a faster walker of its owner steps round it (issue
[#718](https://github.com/saschb2b/open-work-work/issues/718)). The code is `move_step_round`, `unit_desired_heading`
and `ai_move_walk` in `games/warcraft-3/game/skills/s_move.c`; the tests are
`games/warcraft-3/game/tests/t_move_overtake_yield.c` and `games/warcraft-3/game/tests/t_move_converging_column.c`.

## What 1.29.2 does

On (2)EchoIsles a block of 12 Footmen each ordered alone to one point (route probe scene s7,
[routes traced against 1.29.2](route-traces.md)) came within 300 of it 3.7 s later than Open Work Work's: while it
filed into a column out of its base, Footman after Footman stood 0.5 to 0.9 s, again and again, and Open Work Work's
never did. Two probes on a flat map ([running it](#running-it)) took that apart.

`tools/parity/probes/move-yield.j`: two walkers of Player 0, each ordered to a point 2000 east on its line.

| Scene | 1.29.2 | Open Work Work |
|---|---|---|
| w1 a Peasant 100 ahead of a Footman, same line | the Peasant stands 0.6 s, the Footman passes | the same |
| w2 the Footman's line 40 aside | the Peasant stands 0.7 s | the Peasant stands 0.6 s |
| w3 60 aside | the Peasant stands 0.6 s | no stand: the two never touch |
| w4 90 aside | no stand | no stand |
| w5 130 aside | no stand | no stand |
| w6 a Footman 100 ahead of a Knight | the Footman stands 0.6 s | the same |
| w7 w1 with the Footman created first | the Peasant stands 0.6 s | the Peasant stands 0.7 s |
| w8 two Footmen crossing at right angles | the north-bound one stands 0.5 s while the other goes round in front | the north-bound one stands 0.6 s |
| w9 a Footman walking through an idle Peasant | no stand, and the Peasant is not pushed | the same |
| w10 a Footman 100 behind a Footman | no stand | no stand |

The one standing is the slower one, or at the same speed the one whose way the other steps round; the order in which
they were created does not matter (w1, w7). In w8 the two reach the crossing together, so which of them stands is a
tie. A unit that is not walking is not made to stand aside (w9).

`tools/parity/probes/move-converge.j`, scene v1: 12 Footmen in a block of 4 x 3, 72 apart, each ordered alone to
(2000, 0) from round (-1500, 0). 10 of them stand on the way, 22 times in all, 0.4 to 0.7 s each; they come within
300 of the point after 11.6 to 14.6 s, 13.2 s on average. Through a lane 128 wide (v2) the stands number 37.

## The rule

- **Who stands.** When a walker's straight step is blocked by another walker of the same player that is no faster,
  and it takes a side step round that walker (the slide fan of `unit_desired_heading`), the blocker stands
  `MOVE_YIELD_TIME` (600 ms) and keeps its order (`movement_t.yield_until`).
- **Not again at once.** It walks at least `MOVE_YIELD_REST` (300 ms) before it can be made to stand again, so a
  walker boxed in behind it cannot hold it for good.
- **Passing it.** While it stands, the one stepping round passes it as a standing unit. The narrow speed-priority
  search, which keeps a faster walker behind a slower one, skips a walker that is standing aside.
- **At its goal.** A walker standing aside at the crowd on its goal counts the stand as a stalled step, so it settles
  there as a blocked one would ([arriving at a crowd](move-crowd-arrival.md)). Anywhere else the stand does not count:
  one that stood a step or two short of a free place had its order ended there
  ([#3397](https://github.com/saschb2b/open-work-work/issues/3397)).
- **What it replaced.** Both walkers steered round each other and neither ever stood, so a block sent to one point
  reached it early.

## Measured after the change

| Probe rows | 1.29.2 | Open Work Work before | Open Work Work now |
|---|---|---|---|
| v1, Footmen that stood on the way | 10 of 12, 22 stands | 0 | 10 of 12, 28 stands |
| v1, mean time to 300 from the point (of those that came that near) | 13.2 s (9) | 12.2 s (12) | 13.5 s (9) |
| v2 (the same through a lane 128 wide), Footmen that stood on the way | 11 of 12, 37 stands | 0 | 11 of 12, 36 stands |
| v2, mean time to 300 from the point | 13.2 s (7) | 12.6 s (12) | 13.1 s (7) |
| s7 (EchoIsles, ordered one by one), mean time to 300 | 21.9 s | 18.7 s | 22.3 s |
| s2 (the same block by `GroupPointOrder`), mean time to 300 | 20.7 s | 19.0 s | 19.6 s; 20.7 s with the group's wait for a straggler |

## Not matched yet

- **When the stand starts.** In 1.29.2 the faster walker is still 90 to 130 away when the slower one stops (w1, w6,
  w7), and a Footman whose line is 60 aside, which never touches the Peasant, still stops it (w3): the stand follows
  its path, not its contact. Open Work Work's starts when the side step is taken, at contact (50 to 70 apart),
  except for [overtakes between walkers of collision zero](unit-placement-cells.md#overtaking-before-contact).
- **Allies and enemies.** Only walkers of one player were measured; the rule leaves other players' walkers alone.
- **s2, the block by `GroupPointOrder`**, was still 1.1 s early (19.6 s against 20.7 s) with this rule alone: 9 of
  1.29.2's 12 Footmen stop together for about 2 s, 7.8 to 9.9 s after the order, while the west column catches up.
  That is the group's wait for a straggler ([formation movement](formation-movement.md#waiting-for-a-straggler)),
  which brought s2 to 20.7 s. 1.29.2's group also leaves the base about 500 farther west (x near -5000 against
  -4500); that path difference stays.

## Running it

Both probes are spliced into the flat map [moving to an unreachable point](move-unreachable-goal.md#running-it)
builds, as `unreachable.j` is:

```sh
python3 -c "import sys; sys.path.insert(0, 'tools/parity'); import route_probe as r; \
  open('x.j', 'w').write(r.splice(open('gen.j').read(), open('tools/parity/probes/move-yield.j').read(), 'flat'))"
maptool -script flat.w3x -data War3.mpq -data War3x.mpq -j x.j -save move-yield.w3x
python3 tools/oww.py retail move-yield.w3x --result move-yield-flat.txt
```

Open Work Work plays the same map hidden (`+map Maps/move-yield.w3x`, as `route_probe.py oww` does) and writes
`move-yield-flat.txt` to its `CustomMapData`. Every 0.1 s the probe writes a `P f<i> x y` line for each unit that moved
more than 1; a gap of more than 0.35 s between a unit's lines, more than 400 from its point, is a stand.

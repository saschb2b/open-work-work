# Crowd melee

How a blob of melee units fighting another blob packs behind its front line: the units at the back wait, go round
the line, or turn to an enemy they can reach. They no longer pace back and forth. The code is `move_chase_blocked`,
`move_chase_hold` and `M_ChaseCrowded` in `games/warcraft-3/game/skills/s_move.c`, `attack_retarget_in_crowd` in
`games/warcraft-3/game/skills/s_attack.c` and `G_FindOpenEnemy` in `games/warcraft-3/game/g_ai.c`. The tests are in
`games/warcraft-3/game/tests/t_crowd_melee.c`.

## What 1.29.2 does

`tools/parity/probes/crowd-melee.j` sets up two blocks of 24 Footmen on Lost Temple's open lane (y -2880), 6 deep, 4
wide and 72 apart, at x -3400 for Player 0 and x -1600 for Player 1. The players are enemies. Each block is
attack-moved by `GroupPointOrder` to the other's start. `GroupPointOrder` orders only 12 units of a group, in both
engines. The other 12 stand and acquire whatever comes within 500. Life is topped up every 0.1 s, so nobody dies, the
front holds and the rest pile up behind it. Damage rolls cannot make two runs differ: two retail runs gave the same
trace.

A reversal is a 0.1 s step more than 120 degrees off the unit's previous moving step, both at least 3 long.
`tools/parity/crowd_metrics.py` counts them.

| 25 s of the probe | 1.29.2 | Open Work Work before | Open Work Work now |
|---|---|---|---|
| Reversals, all 48 units | 17 | 365 | 54 |
| Units with 5 or more, the worst unit | 1, 8 | 11, 85 | 4, 8 |
| Mean path walked | 670 | 1566 | 876 |
| Units that swung by 5 / 10 / 15 s | 14 / 29 / 33 | 14 / 22 / 22 | 16 / 27 / 31 |

How each engine plays it:

- **1.29.2** spreads the fight into a front line about 1000 tall across the lane, pairs facing off along it.
  Retail's reversals come in the 2.5 s after contact; after that the crowd stands and steps on as gaps open.
- **Open Work Work before** kept a compact, interleaved clump about 500 tall. Its back units paced: a Footman
  whose target stood behind its own fighting line walked 110 north along the line, found that side blocked, took the
  free side, walked 110 south and did it again every 0.5 s for the whole fight. Each tick it moved, so nothing
  counted it stuck: the detour round standing bodies ([move-unreachable-goal.md](move-unreachable-goal.md)) only
  re-searches after a stall, and Attack never fed the stall counter that Move, Patrol and Repair feed.

## The rule

- **A chase counts its stall.** Within `MOVE_CROWD_REACH` (512) of its target, a chaser that does not beat its
  closest distance to the target counts as stalled, whether it walks or not (`move_chase_blocked`, the counter Move
  uses at the crowd on its point, [move-crowd-arrival.md](move-crowd-arrival.md)). A new target starts the count
  afresh.
- **Stalled, it looks for a way round.** After `MOVE_SETTLE_FRAMES` (0.8 s) the bounded detour round standing bodies
  (fighters, idle units, structures; walkers are not counted) is searched again, at most every
  `MOVE_DETOUR_RETRY_MS` (0.5 s). A route round the end of the line is taken: that is how the back ranks flow round
  the flank.
- **No way round: it stands.** A stalled chaser whose straight way is shut by standing bodies and that has no detour
  stands until the next retry (`move_chase_hold`), facing as it was and keeping its order. That is retail's
  stop-start, not a pace.
- **An automatic chase turns to an enemy it can reach.** Every 0.8 s of a stall, a chase that an attack-move, patrol
  or follow started and keeps as its parent order looks at its target. If standing bodies shut the straight way to
  it, the chase takes the nearest enemy within acquisition range whose straight way is open (`G_FindOpenEnemy`,
  `M_ChaseCrowded`). An `Attack` order on a unit never switches.
- **What stays.** The turning, the speed-priority slide, standing aside ([move-yield.md](move-yield.md)), a group's
  regroup and a Move's arrival at a crowd are as they were. Only an Attack walking to a unit takes these rules.

## Choices behind it

Techniques from RTS and crowd-simulation work, and why they were taken or left:

- **Retarget when blocked, with a "reachable" test.** Taken. Melee units that keep a target they cannot reach sit
  idle; switching to a reachable one is what fills the line. A path search per candidate is too dear, and "is it
  reachable" through allies gives false positives, so the test is a straight line clear of standing bodies, asked
  only after a stall.
- **Stall by lack of progress, not lack of motion.** Taken. Motion alone kept a pacing unit "unstuck" for good.
- **Stand when there is no way.** Taken. It is how Age of Empires' unit movement and 1.29.2 itself behave.
- **Committing to a side.** Already in `unit_desired_heading` (the held side, #686). It does not stop the pace,
  because each side really is blocked in turn; the stall rule does.
- **Pushing idle allies, RVO/ORCA or boids separation.** Left out. They are the furthest from 1.29.2: retail units do
  not shove each other. ORCA also freezes in dense symmetric crowds, and separation forces cancel the seek force of
  a surrounded unit.

Sources: Dave Pottinger, "Coordinated Unit Movement" (Game Developer, 1999); the 0 A.D. unit motion source
(`CCmpUnitMotion_System.cpp`); "Boids for RTS" (jdxdev, 2021); the Legion TD 2 pathing and targeting notes.

## Not matched yet

- **The march before contact.** Open Work Work's attack-moved groups reverse about 10 times in the first 2.5 s while
  the units sort into their formation slots; 1.29.2's once.
- **The width of the front.** 1.29.2's line reaches about 1000 across the lane, Open Work Work's about 700, and
  Open Work Work's two sides mix more.
- **A chase that is not automatic.** A unit that acquired its target while standing has no parent order, so it is
  told apart from an `Attack` order and keeps its target. It still stands instead of pacing.
- **An `Attack` order on a walled-off unit** circles the wall, gaining a few units now and then, as before.

## Running it

```sh
python3 tools/oww.py parity tools/parity/probes/crowd-melee.j --record   # retail twice, then Open Work Work
python3 tools/oww.py parity tools/parity/probes/crowd-melee.j            # Open Work Work again, retail from the fixture
python3 tools/parity/crowd_metrics.py build/parity/crowd-melee/comparison.json
```

The comparison never matches row for row (two engines' crowds differ in every position), so the tool's exit code is
1. Read the metrics. `t_crowd_melee.c` plays the same scene on a flat map. Before the change its worst Footman
reversed 40 times; now it reverses 6 times, against 1.29.2's worst of 8 on Lost Temple.

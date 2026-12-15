# Arriving at a crowd

How a point Move ends when other units already stand on its point (issue
[#681](https://github.com/saschb2b/open-work-work/issues/681)). The code is `move_at_goal_crowd` and
`move_count_blocked` in `games/warcraft-3/game/skills/s_move.c`; the test is
`games/warcraft-3/game/tests/t_move_crowd_settle.c`.

An unarmed Attack on a unit becomes Attack Move to its position (#1625). After each step
`S_MoveTouchesOccupant` checks for contact with a standing body covering the point, using the same collision
layer and slot margin as Move. Contact clears the waypoint immediately. Waiting for the crowd's eight stalled
ticks lets the walker circle the occupant. In `disarm-orders.j` both engines now show order 0 after 0.75 s,
though the approach angles differ. Armed units keep their normal acquisition and chase. See `t_attackmove_occupied.c` and
[approaching a stationary Hero](crowd-melee.md#approaching-a-stationary-hero).

## What 1.29.2 does

Measured with `tools/parity/route_probe.py` ([routes traced against 1.29.2](route-traces.md)): once within 300 of
an occupied point a Footman walks 220 to 430 units more and stops 1 to 4 s later, its order done. 12 Footmen ordered
one by one to one point end in a cluster of mean radius 86 round it.

## The rule

- **The crowd** is every standing body (alive, shown, not walking; units and structures sharing the mover's
  collision layer) that covers the point, where the mover cannot stand, plus every standing body touching one of
  those, out to `MOVE_LOCAL_IDLE_BLOCKERS` bodies. Touching means within both radii and `MOVE_SLOT_MARGIN`.
- **At the crowd** is a unit that touches it, or whose watermark (the closest it has come to the point) is within the
  crowd's outer edge plus its own diameter and the margin. The second case catches the units the crowd's own
  steering keeps circling a little off it.
- **Arrival.** A unit at the crowd that has not beaten its watermark for `MOVE_SETTLE_FRAMES` (8 ticks, 0.8 s) ends
  the move as a normal arrival (`S_UnitAbilityMoveArrive`, then `stand`, which also starts a queued Shift order).
- **Only point orders.** A Move to a unit or building, and a unit with pathing off, never end this way. A unit
  farther than `MOVE_CROWD_REACH` (512) from its point does not ask, so a far detour never ends at a crowd, and a
  unit that gained ground this tick does not ask either, which keeps the query to stuck units.
- **What it replaced.** Move used to settle only within its step, its radius and the margin of the point
  (`move_settle_distance`). The outer units of a crowd never got that close: with the final lane blocked by standing
  units they kept retrying and walked round the crowd for 12 to 40 s.

## Measured after the change

| Probe rows | Seconds from 300 to stopping | Path length | Cluster radius |
|---|---|---|---|
| s7 (EchoIsles, 12 ordered one by one), 1.29.2 | 0.9 to 3.8 | 5425 mean | 86 |
| s7, Open Work Work | 1.1 to 2.4 | 5356 mean | 109 |
| s2 (the same block by `GroupPointOrder`), 1.29.2 | 0.4 to 1.5 | 5214 mean | 224 |
| s2, Open Work Work | 1.0 to 2.3 | 5462 mean | 117 |

s2's cluster differs because `GroupPointOrder` gives every unit the same point
([#682](https://github.com/saschb2b/open-work-work/issues/682)). In s7, 1.29.2's Footmen also reached 300 from the point
3.7 s later on average (21.9 s against 18.2 s) over the same path length. That gap was in the walk there, not in the
arrival: retail's Footmen stand aside while another steps round them, which Open Work Work's now do too (22.3 s,
[walkers standing aside](move-yield.md)).

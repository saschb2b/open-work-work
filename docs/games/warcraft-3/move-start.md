# When a walk starts

1.29.2 moves every unit on one global movement update every 0.03 s (the turn-speed reading in
[group-attack-chase-gaps.md](group-attack-chase-gaps.md#turn-speed)). This page covers when, on that grid, a unit
standing still starts walking after a move order, and the rule Open Work Work follows (#1491).

## Measured in 1.29.2

`tools/parity/probes/move-start.j` orders 16 lone Peasants (speed 190, turnRate 0.6, propWin 60) one at a time. Each
starts facing east and is ordered 1000 away at 0, -61, -90 or 180 degrees. The order times step through the 0.03 s
grid in 0.005 s steps. Packed on a `maptool -newmap` map and run with `tools/oww.py retail`, the walk starts here, in
seconds after the order (the start is read back from the first position past 5 units, at 190 a second):

| Turn | 1.29.2, four order times | Mean | On the update grid |
|---|---|---|---|
| 0 | 0.020 0.030 0.010 0.020 | 0.020 | the first update after the order |
| 61 | 0.015 0.025 0.006 0.045 | 0.023 | the first or the second |
| 90 | 0.070 0.050 0.060 0.040 | 0.055 | the second |
| 180 | 0.125 0.135 0.145 0.125 | 0.133 | the fifth |

- **The walk starts on an update, then runs smoothly.** Positions read every 0.01 s grow by speed × time from that
  update on. The start, in game time, falls on a multiple of 0.03 s.
- **The unit turns from the first update after the order.** It turns at most turnRate on each update. A unit turned
  away starts on the first update that finds it already within its prop window, before that update turns it again:
  - at 90 degrees, the first update brings it 34 degrees round, to 56 off, and it starts on the second;
  - at 180 degrees, four updates bring it to 42 off, and it starts on the fifth.
- **61 degrees sits on the prop window.** It starts on the first update twice and on the second twice. The first path
  waypoint can be a degree off the point.
- **`GetUnitFacing` is not this facing.** It turns at about a third of the speed, so a Peasant walks off while
  `GetUnitFacing` is still 49 degrees round (#1493).

Ordered together, 13 units start up to 0.37 s after the order instead. That is the path-request queue
(`tools/parity/probes/path-queue.j`, #1228), which `move-start.j` avoids by ordering one unit at a time.

## The rule

`move_turn_walker` in `s_move.c` applies 1.29.2's start to a leg whose walker has not stepped since the leg began and
stood the tick before:

1. It turns on each update after the order, inside the 100 ms tick. An order a timer gives at a moment inside the
   tick counts from that moment (`level.timer_at`, set by `G_RunTimers`). An order from anywhere else counts from the
   tick's start.
2. The first update that finds it within its prop window, before turning it, is where the walk starts (`walk_from`).
3. The tick's step is speed × (tick end − that update). A walker still turning at the tick's end stands.

A walker that stepped the tick before walks the whole tick, as before. So does one a crowd stopped after its leg's
first step: when 1.29.2 lets that walker go on was not measured. The engine also left the stop on the turn alone for
a walker mid-leg (it steps a whole tick once the tick's turn brings it within its window).

The engine's start, read from the size of its first step on the same map:

| Turn | 1.29.2 mean | Engine before | Engine now |
|---|---|---|---|
| 0 | 0.020 | -0.050 | 0.025 |
| 61 | 0.023 | -0.035 | 0.045 |
| 90 | 0.055 | -0.035 | 0.060 |
| 180 | 0.133 | 0.055 | 0.132 |

Before, the order's tick stepped a whole 100 ms, part of it before the order. So the walk started up to 0.1 s early
and stayed about 9 units ahead.

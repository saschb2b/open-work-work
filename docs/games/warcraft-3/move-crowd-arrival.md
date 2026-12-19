# Arriving at a crowd

How a point Move ends when other units already stand on its point (issue
[#681](https://github.com/saschb2b/open-work-work/issues/681)) and how large armies (64–500+ units) settle cleanly
beyond the 1.29.2 crowd limits (issue [#2829](https://github.com/saschb2b/open-work-work/issues/2829)). The code is
`move_at_goal_crowd_ex`, `move_count_blocked`, and `S_MoveAttackMoveParkedHold` in
`games/warcraft-3/game/skills/s_move.c`, `games/warcraft-3/game/skills/s_move_crowd.c`, and
`games/warcraft-3/game/skills/s_attack.c`; the tests are `games/warcraft-3/game/tests/t_move_crowd_settle.c` and
`games/warcraft-3/game/tests/t_move_large_crowd.c`.

An unarmed Attack on a unit becomes Attack Move to its position (#1625). After each step
`S_MoveTouchedOccupant` checks for contact with a standing body covering the point, using the same collision
layer and slot margin as Move. Contact clears the waypoint immediately. Waiting for the crowd's eight stalled
ticks lets the walker circle the occupant. In `disarm-orders.j` both engines now show order 0 after 0.75 s,
though the approach angles differ. An armed unit at an invulnerable one stops the same way (`attack-once.j`, #3070).
Other armed units keep their normal acquisition and chase. See `t_attackmove_occupied.c` and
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

## Beyond-retail mass-crowd settling

For normal melee sizes (1–35 units), the inner-core `MOVE_LOCAL_IDLE_BLOCKERS` (64) BFS inside `MOVE_CROWD_REACH`
(512) remains untouched so all 1.29.2 arrival parity traces and non-stamped goal bystanders behave identically.
In mass-war custom maps (64–500+ units, such as Footman Frenzy), outer rings exceed both 64 bodies and 512 world units,
which previously kept outer units orbiting forever and firing `move_idle_detour_steer` A* searches every 500 ms.

Per the owner `beyond-retail` design decision on [#2829](https://github.com/saschb2b/open-work-work/issues/2829)
(grounded in StarCraft II's cascading arrival propagation and Supreme Commander 2's anti-repathing backoff):

- **O(1) settled-neighbor propagation (`s_move_crowd.c`).** A transient, self-validating per-entity table (never saved
  and zero wire-format impact) stamps each arrived point-order unit with its destination (`goal`), settled position, and
  mode (`MOVE_CROWD_SETTLED` for idle Move/Attack-Move lead arrivals, `MOVE_CROWD_PARKED` for alert Attack-Move outer
  rings). Incoming allies heading within `MOVE_CROWD_GOAL_TOLERANCE` (32u, one path cell) check only immediate local
  neighbors (`S_MoveCrowdTouchesSettled`) at or nearer the goal (`dist(neighbor, goal) <= watermark + 8u`), forming a
  goal-rooted DAG that scales cleanly past 64 bodies and 512u. Tight contact (`8u` margin) is required before stalling;
  once stalled, `MOVE_CROWD_ORBIT_SLACK` (24u) tolerates slide-chord lift-off so orbiting outer units still settle.
- **Arrival hysteresis (`MOVE_CROWD_HYSTERESIS`, 32u).** Minor neighbor nudges within one path cell do not invalidate a
  settled stamp or re-wake parked units; teleports, knockbacks, combat transitions, and new orders clear the stamp
  immediately.
- **Move vs. Attack-Move separation.**
  - Plain `Move`, `Smart` ground orders, and building rally points (`G_ApplyRallyOrder`) settle outer rings to idle
    (`unit_stand`), consuming zero pathing CPU once parked.
  - `Attack-Move` excludes actively fighting units and live enemies from crowd settling so back-line units keep pressing
    into combat and flanking naturally. Once combat ends (or when rallying peacefully), outer rings enter alert
    `MOVE_CROWD_PARKED` hold (`S_MoveAttackMoveParkedHold`): they keep `attackmove_waypoint`, run autocast and
    acquisition scans every tick, skip detour A* and steering, and probe for a clear full-body-width forward lane once
    every `MOVE_CROWD_RECHECK_MS` (500 ms, staggered by entity number). If a Shift-queued order follows an `Attack-Move`,
    settling at the crowded waypoint advances the queue cleanly. Later arrivals walk round a parked unit instead of
    queueing behind it ([reinforcement streams](crowd-stream.md)).
- **Detour A* suppression and backoff.** Point walkers contacting a settled ally for their own destination skip
  `move_wait_at_blocker` path requeues and `move_idle_detour_steer` A* entirely. Repeated stalled point-order detours
  near a settled crowd back off exponentially from `500 ms` to `MOVE_CROWD_DETOUR_MAX_MS` (`2000 ms`) with per-entity
  tick stagger; active combat chases keep the 500 ms retry window.

### Measured mass-crowd impact

Reproducer: `python3 tools/oww.py test wc3-engine 'wc3_move_large_crowd*'` (debug build `openwarcraft3-tests`, 3 trials):

| Scenario / Metric | Before | After | Delta |
| --- | ---: | ---: | ---: |
| 160 Footmen `Move` settled after 30 s | 108 / 160 | 160 / 160 | +52 (100% settled) |
| 160 Footmen `Move` post-settle drift / detour A* / pathability checks (50 ticks) | >0 (52 oscillating) | 0.0 / 0 / 0 | 100% quiet (1.25 ms/tick) |
| 100 Footmen `Attack-Move` oscillating after combat (30 ticks) | 78 / 100 | 0 / 100 | -100% |
| 100 Footmen `Attack-Move` post-combat pathability checks (30 ticks) | 918,485 | 3,414 | -99.6% (269x fewer) |
| 100 Footmen `Attack-Move` post-combat detour A* / tick time (30 ticks) | continuous storm | 0 / 1.02 ms/tick | 0 detours |

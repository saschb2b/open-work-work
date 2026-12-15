# Where a move ends

Where a unit stands when a point order in open ground ends. A Move and an Attack order to a point end on the same
spot, in 1.29.2 and in the engine.

## In the engine

`S_MovePointArrival` in `skills/s_move.c` handles an issued ground Move, Smart or Attack walk to its
actual click. It stops on the first 30 ms movement update within 16 units. Both the click and the stopping
point must be free, and the last segment must pass the footprint check. A waypoint alone does not identify
such a walk. Guard returns, ability approaches, formation slots away from the click, flying, collision-cell
walkers and pathing-disabled moves keep their existing arrival rules.

The final step uses the phase of `movement->leg_started` in the 30 ms cycle. An order given before the
same frame's think can already take a step there. That initial step takes only whole updates (90 ms)
so later ticks have the same phase as an order given between frames. This approximates the first step
and turns. The 100 ms server does not reproduce retail's individual samples or the delay before walking.

For other arrivals, `move_should_arrive` calls a unit near its goal in two cases:

- it is within one step (`unit_movedistance`);
- the goal lies ahead within one step plus `MOVE_ARRIVE_TOLERANCE`.

In both cases the last segment must be walkable for the unit's footprint (`CM_LineIsPathableForRadiusFlags`). Then the
unit snaps onto the goal if that spot is free (`M_MoveIsValid`), and the order ends:

- Move: `ai_move_walk`, through `unit_commit_step` and `move_finish_arrival`;
- Attack to a point: `ai_attackmove_walk` (`skills/s_attack.c`);
- Patrol switches legs at the same test.

Until #1600 the attack-move also waited for a flow field reaching the goal (`M_RefreshHeatmapForMover`), a check
added on 2026-10-10 against snapping across water, before `move_should_arrive` checked the line itself. A straight
walk never asks for a field, so the first request answered 0 and the unit stood where the test found it: 270 of a
300 attack-move, 378 of 400. The flee of a unit that cannot fight back is such an attack-move
([Fleeing a hit](flee-when-hit.md)).

## Measured

`tools/oww.py parity tools/parity/probes/attackmove-end.j`: armed Footmen in Lost Temple's centre, creeps removed,
ordered by script.

| Order | 1.29.2 end | Engine end |
| --- | --- | --- |
| Attack 300 north | 8 short | 8 short |
| Move 300 north | 8 short | 8 short |
| Attack 400 east | 11 short | 11 short |
| Move 400 east | 11 short | 11 short |
| Move 800 north | 14 short | 14 short |

The table uses the probe's integer distances. The attack-move 800 north acquired a target in both games
and is excluded. For finer samples run `python3 tools/oww.py parity tools/parity/probes/move-end.j --record`
(#1601). Compare the clear lanes. The Footman's shortfalls at 100, 200 and 300 north were 10.90, 13.71
and 8.41 in 1.29.2 and 10.90, 13.70 and 8.40 here. A Knight at 300 stopped 6.03 short versus 6.00 here.
At 270 speed each update covers 8.1 units, so 36 updates cover 291.6. Turning east for 300 leaves
9.00 in retail and 8.40 here. The f400, f600 and f800 lanes in this second probe encounter terrain.

## Tests

- `wc3_move_end_short.*` covers both first-frame schedules and a point already inside 16.

- `wc3_attackmove_arrival.an_attack_move_ends_where_a_move_ends` (`games/warcraft-3/game/tests/t_attackmove_arrival.c`)
- `wc3_movement.group_smart_attack_keeps_unreachable_member_on_its_side_of_water` (`t_movement.c`): the snap still
  never crosses water.

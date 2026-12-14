# Where a move ends

Where a unit stands when a point order in open ground ends. A Move and an Attack order to a point end on the same
spot, in 1.29.2 and in the engine.

## In the engine

`move_should_arrive` (`skills/s_move.c`) calls a unit near its goal in two cases:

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
| Attack 300 north | 291 on | 300 (270 before #1600) |
| Move 300 north | 291 on | 300 |
| Attack 400 east | 389 on | 400 (378 before #1600) |
| Move 400 east | 389 on | 400 |
| Move 800 north | 786 on | 800 |

1.29.2 ends 8, 11 and 14 short of the point, depending on the distance. A Knight ended 293 of 300
(`flee-distance.j`). Why is not known yet (#1601). The engine reaches the point. The attack-move 800 north acquired
something on the way in both games and is not compared.

## Tests

- `wc3_attackmove_arrival.an_attack_move_ends_where_a_move_ends` (`games/warcraft-3/game/tests/t_attackmove_arrival.c`)
- `wc3_movement.group_smart_attack_keeps_unreachable_member_on_its_side_of_water` (`t_movement.c`): the snap still
  never crosses water.

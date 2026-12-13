# How flying units push each other apart

What 1.29.2 does with idle flying units that stand close together, measured on a flat map (December 2026,
[#752](https://github.com/saschb2b/open-work-work/issues/752)), and how Open Work Work matches it (`S_MoveRepulse` in
`games/warcraft-3/game/skills/s_move_repulse.c`, run once a frame from `G_SolveCollisions`).

## The rule

- **Flyers arrive in the ground grid, then drift apart.** A group of flyers given one `GroupPointOrder` stands in the
  grid every group does ([how a group order spreads the group](group-order-spread.md)). Every flyer's collision is 8,
  so four Gryphon Riders arrive 96 apart; within a second of stopping they drift to 150 apart.
- **The distance is the unit's `repulseParam`** (`UnitBalance.slk`, The Frozen Throne's columns `repulse`,
  `repulseParam`, `repulseGroup`, `repulsePrio`): 150 for 0 (Gryphon Rider, Gargoyle, Hippogryph, Bat Rider, Wyvern,
  Dragonhawk Rider and 32 other flyers), 205 for 1 (Frost Wyrm, Chimaera, Phoenix and the dragons). Only units with
  `repulse` 1 push or are pushed.
- **One player's flyers push each other.** A Gryphon of Neutral Passive 40 from one of Player 1 stays, and so do a
  Gryphon and a Footman under it.
- **Only idle units push and are pushed**, standing or holding position (two Gryphons on Hold Position part to 158 as
  any two do). A Gryphon flying past an idle one 40 to its side keeps its line, and the idle one does not move.
- **Each unit pushes to its own distance**: a Gryphon and a Frost Wyrm made 40 apart end 201 apart, the Wyrm having
  moved 103 and the Gryphon 59.
- **The drift is fast**: two Gryphons made 40 apart reach 140 in 0.5 s and 158 in a second, each moving at up to 130 a
  second. Three made in a column 40 apart end 144 either side of the middle one, which stays.

| Units made 40 apart, no orders (`repulse.j`) | 1.29.2 |
|---|---|
| 2 Gryphon Riders; a Gryphon and a Wyvern; 2 Gryphons on Hold Position | 158 apart |
| 2 Frost Wyrms | 205 |
| a Gryphon and a Frost Wyrm | 201 |
| 3 Gryphons in a column | 144 and 144, the middle one still |
| a Gryphon of Player 1 and one of Neutral Passive; a Gryphon over a Footman | 40, nobody moves |
| a Gryphon flying past an idle one, 40 to its side | the idle one does not move |
| 2 Gryphons 300 apart ordered to the point between them | 170 |

Nearest neighbour and mean distance from the point once the group stopped (`group-air.j`), in 1.29.2, in Open Work
Work before (which read the four columns and used none of them) and now:

| Group (one `GroupPointOrder`) | 1.29.2 | Before | Now |
|---|---|---|---|
| 4 Gryphon Riders, 2 x 2 | 149, 106 | 96, 68 | 150, 108 |
| 4 Gargoyles, 4 Hippogryphs, 4 Bat Riders | 148 to 149, 106 | 96, 68 | 150, 108 |
| 4 Frost Wyrms, 4 Chimaeras | 205, 147 and 148 | 96, 68 | 205, 153 |
| 2 Gryphon Riders | 148, 75 | 96, 48 | 150, 75 |
| 3 Gryphon Riders in a row | 145, 104 | 96, 64 | 150, 101 |
| 9 Gryphon Riders, 3 x 3 | 145 (143 to 147), 157 | 96, 103 | 150, 168 |
| 12 Gryphon Riders, 4 x 3 | 140 (131 to 147), 188 | 96, 125 | 150, 199 |
| 2 Footmen and 2 Gryphon Riders | 178, 137 | 142, 118 | 142, 118 |
| 6 Footmen and 6 Gryphon Riders | 144, 217 | 142, 225 | 142, 225 |

## How it is matched

`S_MoveRepulse` keeps no state. Each frame it lists the idle flyers with `repulse` 1 and a measured `repulseParam`;
each sums a push away from each of its owner's listed flyers nearer than its own distance, half the shortfall from
each (so a pair meets the distance from both sides), all from where the units stood when the pass began, so the
edicts' order changes nothing. Then each steps at most 125 a second along its push, onto a point it may stand on
(`M_MoveIsValid`). Two units on one point part along a line set by the lower edict number, so every client and replay
agrees. `games/warcraft-3/game/tests/t_group_order_air.c` checks the 2 x 2 groups of both distances, the pairs and
the column made close together, and that another player's flyer, a flying one and Footmen move nobody.

## Not matched yet

- **Close starts overshoot in 1.29.2**: a pair made 40 apart ends 158 apart and one that met at a point 170, where
  both end 150 here; larger groups settle a little closer (145 for 3 x 3, 140 for 4 x 3).
- **`repulseParam` 2 and `repulseGroup`**, the boats' and the Juggernaut's, are not measured; those units do not push.
- **Mixed air and ground groups** stand in one block per kind in 1.29.2: 6 Footmen in 3 x 2 in front, 6 Gryphons in
  3 x 2 behind them, where Open Work Work stands all 12 in one 4 x 3 grid; two Gryphons behind two Footmen end 233
  apart. Sorting a group by kind is [#793](https://github.com/saschb2b/open-work-work/issues/793).

## Running it

`tools/parity/probes/group-air.j` (the groups, result `group-air-flat.txt`) and `tools/parity/probes/repulse.j` (two
or three units made close together, result `repulse-flat.txt`) are spliced into the flat map as the
[unreachable-point probe](move-unreachable-goal.md#running-it) is, then run in 1.29.2 with
`python3 tools/oww.py retail MAP --result group-air-flat.txt` ([measuring retail](../../retail-measurement.md)).

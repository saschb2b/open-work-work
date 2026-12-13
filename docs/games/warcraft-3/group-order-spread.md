# How a group order spreads the group

What 1.29.2 does with a group given one `GroupPointOrder` "move", measured on a flat map (December 2026,
[#682](https://github.com/saschb2b/open-work-work/issues/682)), and how Open Work Work matches it
(`S_MoveScriptGroupOrder` in `games/warcraft-3/game/skills/s_move.c`, called by `group_point_order` in
`games/warcraft-3/game/api/api_group.h`).

## The rule

- **A grid round the point, whatever shape the group was in.** A 4 x 3 block 48, 72 or 144 apart, a row and a column
  of 12 Footmen all end in the same grid. Rows run across the travel and the columns along it; the travel is from the
  group's centre to the point.
- **Columns:** one row of two or three units, then `ceil(sqrt(n))` columns. 4 units stand 2 x 2, 6 in 3 x 2, 8 in
  three rows (two in the back row, on the row's outer places), 9 in 3 x 3, 12 in 4 columns of 3.
- **Spacing**, for the group's largest collision `c` (`UnitBalance.slk`): `4c + 64` across the travel, `2c + 80`
  along it. Peasant (16): 128 and 112; Footman (31): 188 and 142; Knight (32): 193 and 145; Tauren and Abomination
  (48): 257 and 176. A Footman and Knight group is spaced as the Knights.
- **Speed:** the group walks at its slowest member's speed; Knights with Footmen keep to 269. A player's own group
  moves do so only while their [formation movement](formation-movement.md) is on.
- **The issued point** a trigger reads (`GetOrderPointX`, `GetOrderPointY`) is the group's point for every unit, not
  its slot.
- Each unit stops 10 to 15 short of its slot along the travel, so the grid's centre lies about 12 behind the point;
  a lone Footman stops 15 short. Open Work Work stops on the slot.

## Measured

Mean distance of the units from the point once they stopped, the units ordered from 2500 west of it:

| Group | 1.29.2 | Open Work Work before | after |
| --- | ---: | ---: | ---: |
| 12 Footmen, 4 x 3, 72 apart | 225 | 137 | 225 |
| the same 48 or 144 apart, in a row, in a column, or 600 from the point | 223 to 225 | 114 to 125 | 225 |
| 12 Footmen ordered one by one (not a group order) | 98 | 137 | 137 |
| 2, 3, 4, 6, 8, 9 Footmen | 95, 128, 119, 158, 184, 180 | | 94, 125, 118, 158, 183, 178 |
| 4 Peasants, Knights, Tauren, Abominations | 86, 121, 157, 157 | | 85, 120, 155, 155 |
| 4 Gryphon Riders (flying, collision 8) | 106 | | 68 |
| 24 Footmen | only 12 move | | 310; 225, only 12 move ([#751](https://github.com/saschb2b/open-work-work/issues/751)) |

On the stock maps of the [route traces](route-traces.md) the group rows now read 224 and 225 on (2)EchoIsles (s2),
223 and 225 on (4)LostTemple, and 194 and 206 against 184 and 183 for the crossing groups of eight (s5).

## At most 12 units

A point or target group order reaches the group's first 12 units in its own order, the order `ForGroup` walks, and no
other ([#751](https://github.com/saschb2b/open-work-work/issues/751), measured with
`tools/parity/probes/group-cap.j`, result `group-cap-flat.txt`):

- Of 24 Footmen, 12 take `GroupPointOrder` "move" or "attack" and `GroupTargetOrder` "move"; the same order again
  reaches the same 12, and a group of 13 leaves its last. `GroupImmediateOrder` "holdposition" reaches all 24.
- The group's own order is the order units were added while their handles are fresh (the first scene). After other
  units were removed it is neither the add order nor the handle ids' order, a hash of the unit objects as it looks,
  so which 12 cannot be told from the script; #682's 24 took units 1, 3, 4, 6 and so on for that reason.
- Open Work Work's group keeps the add order and takes its first 12 (`GROUP_ORDER_MAX` in
  `games/warcraft-3/game/api/api_group.h`); `t_group_order_cap.c` checks each order kind.

## Not matched yet

- **Flying units:** four Gryphon Riders stand 150 apart both ways, which the formula does not give
  ([#752](https://github.com/saschb2b/open-work-work/issues/752)).
- **A player's selection move** keeps its own compact slots (`move_selectlocation`); whether 1.29.2 spreads it the same
  is not measured ([#753](https://github.com/saschb2b/open-work-work/issues/753)).

## Running it

`tools/parity/probes/group-order.j` holds the scenes, spliced into the flat map as the
[unreachable-point probe](move-unreachable-goal.md#running-it) is (`group-order.j` for `unreachable.j`, result
`group-flat.txt`). It logs each unit's path, its end point and every issued point order (`I` lines with
`GetOrderPointX/Y`).

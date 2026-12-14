# How a group order spreads the group

What 1.29.2 does with a group given one `GroupPointOrder` "move" and with a player's selection right-clicked on the
ground, measured on a flat map (December 2026, [#682](https://github.com/saschb2b/open-work-work/issues/682) and
[#753](https://github.com/saschb2b/open-work-work/issues/753)), and how Open Work Work matches it: both build their
slots in `move_setup_formation` in `games/warcraft-3/game/skills/s_move.c`, through `S_MoveScriptGroupOrder` (called
by `group_point_order` in `games/warcraft-3/game/api/api_group.h`) and `move_selectlocation`, the right-click.

## The rule

`GroupPointOrder` "attack" spreads the same grid as "move": 12 Footmen attack-moved 1800 stood 224 from the point and
571 across in 1.29.2, as moved ones did (`tools/parity/probes/group-attack-spread.j`,
[crowd melee](crowd-melee.md#the-front)). Every other order goes to the point unit by unit.

- **A grid round the point, whatever shape the group was in.** A 4 x 3 block 48, 72 or 144 apart, a row and a column
  of 12 Footmen all end in the same grid. Rows run across the travel and the columns along it; the travel is from the
  group's centre to the point.
- **Columns:** one row of two or three units, then `ceil(sqrt(n))` columns. 4 units stand 2 x 2, 6 in 3 x 2, 8 in
  three rows (two in the back row, on the row's outer places), 9 in 3 x 3, 12 in 4 columns of 3. A row never reaches
  farther than 320 from the middle, so units of collision 33 to 51, Tauren among them, stand at most three to a row
  ([formation ranks](formation-ranks.md)).
- **Spacing**, for the group's largest collision `c` (`UnitBalance.slk`): `4c + 64` across the travel, `2c + 80`
  along it. Peasant (16): 128 and 112; Footman (31): 188 and 142; Knight (32): 193 and 145; Tauren and Abomination
  (48): 257 and 176. A Footman and Knight group is spaced as the Knights. Flyers (collision 8) arrive 96 apart and
  then [push each other apart](flyer-repulse.md) to 150 or 205.
- **Speed:** the group walks at its slowest member's speed; Knights with Footmen keep to 269. A player's own group
  moves do so only while their [formation movement](formation-movement.md) is on.
- **The issued point** a trigger reads (`GetOrderPointX`, `GetOrderPointY`) is the group's point for every unit, not
  its slot.
- **The slots' mean is the point**, not the middle of the rows: 7 Footmen's rows of 3, 3 and 1 stand 101, -41 and
  -183 along ([formation ranks](formation-ranks.md)). Each unit stops 10 to 15 short of its slot along the travel,
  so the units average about 12 behind the point; a lone Footman stops 15 short. Open Work Work stops on the slot.
- **Several kinds** stand in ranks, melee in front: each `UnitData` `formation` rank in rows of its own and its own
  spacing, the group as wide as its widest rank's rows ([formation ranks](formation-ranks.md)).

## Measured

Mean distance of the units from the point once they stopped, the units ordered from 2500 west of it:

| Group | 1.29.2 | Open Work Work before | after |
| --- | ---: | ---: | ---: |
| 12 Footmen, 4 x 3, 72 apart | 225 | 137 | 225 |
| the same 48 or 144 apart, in a row, in a column, or 600 from the point | 223 to 225 | 114 to 125 | 225 |
| 12 Footmen ordered one by one (not a group order) | 98 | 137 | 137 |
| 2, 3, 4, 6, 8, 9 Footmen | 95, 128, 119, 158, 184, 180 | | 94, 125, 118, 158, 183, 178 |
| 4 Peasants, Knights, Tauren, Abominations | 86, 121, 157, 157 | | 85, 120, 155, 155 |
| 4 Gryphon Riders (flying, collision 8) | 106 | 68 | 108, once they [push each other apart](flyer-repulse.md) |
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

## A player's move

A selection right-clicked on the ground (the `smart` order, 851971) stands in the same grid as `GroupPointOrder`'s,
and every unit's issued point is the click. Mean distance from the click once the units stopped, ordered from 2500
west of it; Open Work Work's columns are its slots' mean, which its units stop on (12 Footmen's walk ends within 10 %
of it in the test):

| Selection | Player's right-click | `GroupPointOrder` | Open Work Work's slots before | after |
| --- | ---: | ---: | ---: | ---: |
| 4 Footmen, 2 x 2: 188 across, 144 along | 119 | 119 | 49 | 118 |
| 8 Footmen: rows of 3, 3 and 2 | 183 | 184 | 71 | 183 |
| 12 Footmen, 4 x 3, or in one column across | 225, 224 | 225 | 91 | 225 |
| 2 Footmen and 2 Knights, spaced as Knights | 121 | 121 | 51 | 120 |
| 4 Gryphon Riders | 106 | 106 | 17 | 68, then [pushed apart](flyer-repulse.md) |
| 1 Footman | 8 | 15 | 0 | 0 |

Open Work Work gave a player's move compact slots `2c + 8` apart (70 for Footmen) before #753; it now builds the same
grid for both. `t_group_move_player_spread.c` checks the slots through `move_selectlocation` and the walk of 12.

## Running it

`tools/parity/probes/group-order.j` holds the script scenes, spliced into the flat map as the
[unreachable-point probe](move-unreachable-goal.md#running-it) is (`group-order.j` for `unreachable.j`, result
`group-flat.txt`). It logs each unit's path, its end point and every issued point order (`I` lines with
`GetOrderPointX/Y`).

`tools/parity/probes/player-move.j` holds the player's scenes: it selects each block, puts the camera on the click's
point and asks the run for a right-click with a `CLICK` line, which `--clicks` does
([measuring retail](../../retail-measurement.md)):

```bash
python3 tools/oww.py retail player.w3x --fullscreen --size 800x600 --clicks player-click.txt --result player-flat.txt
```

The screen point (400, 250) lands on (1000, -13.6) with that camera; the `I` lines give the point each time.

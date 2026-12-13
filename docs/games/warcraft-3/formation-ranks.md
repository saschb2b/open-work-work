# Melee in front, ranged behind: a group's formation ranks

Where 1.29.2 stands each kind of unit of a mixed group on a group move, measured on a flat map with a player's
selection right-clicked 2500 east, formation on (December 2026,
[#793](https://github.com/saschb2b/open-work-work/issues/793)), and how Open Work Work matches it. It refines the
grid of [how a group order spreads the group](group-order-spread.md); the code is `move_setup_formation`,
`move_ranks_cols`, `move_rank_width`, `move_formation_row`, `move_sort_formation` and `move_formation_slot` in
`games/warcraft-3/game/skills/s_move.c`, behind both the right-click and `GroupPointOrder`.

## The rule

- **Ranks.** `UnitData.slk`'s `formation` column sorts the group front to back, the lowest first: Footman, Knight,
  Tauren, Grunt, Abomination, Ghoul and Huntress 0; Rifleman, Mortar Team, Headhunter, Shaman, Witch Doctor, Archer,
  Dryad, Sorceress, Necromancer, Crypt Fiend and Gyrocopter, among others, 2; Catapult and Meat Wagon 3; Peasant 4.
  The game reads it as `UnitData->formationRank`.
- **Each rank starts rows of its own.** 9 Footmen and 3 Riflemen stand rows of 4, 4 and 1 Footmen, the ninth alone in
  the middle, and the Riflemen behind it; a Rifleman never shares the ninth Footman's row.
- **Columns.** A group of one rank takes `ceil(sqrt(n))`, one row for two or three units. In a group of several, each
  rank wants one row for up to four units and otherwise the fewest columns that hold it in two rows, at most four:
  three for 5 or 6, four for 7 and more (`move_rank_cols`, [#855](https://github.com/saschb2b/open-work-work/issues/855)).
  The group takes its widest rank's columns (`move_ranks_cols`) and each rank stands rows of its own width. 5 Footmen
  and 5 Riflemen stand three columns, rows of 3, 2, 3 and 2; 5 Footmen and 4 Riflemen four, the Footmen in rows of 3
  and 2 across the Riflemen's 4; 3 Footmen and 4 Riflemen four, a row each; 4 and 4 two rows of four.
- **Across:** each rank's units stand `4c + 64` apart for its own largest collision `c`, and no row reaches farther
  than 320 from the centre line, the units' radius included (`MOVE_GROUP_REACH`,
  [#856](https://github.com/saschb2b/open-work-work/issues/856)): Tauren (48, 256 apart) stand at most three to a row,
  even ten alone (3, 3, 3, 1), where Headhunters and Riflemen (32, 192 apart) stand four. The group is as wide as its
  widest rank's rows, to their outer units' edge, and every row, a short one too, spreads its outer units to their own
  collision inside that edge: Headhunters behind three Tauren stand 272 out, Peasants 288, Tauren behind four
  Headhunters 272, the ninth Footman's three Riflemen 281.
- **Along:** the rows of one rank stand `2c + 80` apart for that rank's own largest collision (Headhunters 141 apart
  behind Tauren, Sorceresses 113); the next rank stands 176 behind the last row of the one before, whatever the
  collisions (171 to 179 measured with collisions 16, 32 and 48).
- **Centre:** the slots' mean is the click. Each unit then stops 10 to 13 short of its slot, so every scene's units
  averaged 10 to 13 behind it. 7 Footmen in rows of 3, 3 and 1 stood 89, -53 and -198 along: slots 101, -41 and
  -183, where rows centred on the click would be 142, 0 and -142. One kind keeps this rule too.

## Measured

Each row's mean distance along the travel from the click once the units stopped (1.29.2), and Open Work Work's slots;
1.29.2's units stop about 12 short of theirs.

| Group | 1.29.2 rows | Open Work Work slots |
| --- | --- | --- |
| 6 Footmen, 2 Riflemen | 124, -22 / -195 | 133, -9 / -185 |
| 2 Footmen, 6 Riflemen | 172 / -1, -145 | 186 / 10, -134 |
| 8 Footmen, 4 Riflemen | 142, 0 / -176 | 153, 11 / -165 |
| 9 Footmen, 3 Riflemen | 175, 35, -110 / -288 | 186, 44, -98 / -274 |
| 4 Footmen, 4 Riflemen, 2 Peasants | 127 / -48 / -223 | 141 / -35 / -211 |
| 1 Footman, 7 Riflemen | 194 / 22, -122 | 208 / 32, -112 |
| 2 Footmen, 2 Riflemen | 73 / -101 | 88 / -88 |
| 4 Footmen, 4 Riflemen in any start order | 78 / -99 | 88 / -88 |
| 4 Sorceresses, 4 Peasants | 78 / -100 | 88 / -88 |
| 5 Sorceresses, 2 Peasants | 104, -10 / -186 | 114, 2 / -174 |
| 2 Tauren, 5 Headhunters | 156 / -23, -164 | 167 / -9, -153 |
| 5 Footmen; 7 Footmen | 43, -95; 89, -53, -198 | 57, -85; 101, -41, -183 |
| 5 Footmen, 5 Riflemen | 205, 64 / -113, -259 (three columns) | 216, 74 / -102, -246 |
| 5 Footmen, 6 Riflemen | 226, 85 / -91, -234 (three columns) | 239, 97 / -79, -223 |
| 5 Footmen, 4 Riflemen | 162, 20 / -157 (four columns) | 173, 31 / -145 |
| 3 Footmen, 4 Riflemen | 87 / -88 (four columns) | 101 / -75 |
| 4 Tauren, 4 Headhunters | 184, 12 / -165 (Tauren in rows of 3 and 1) | 198, 22 / -154 |
| 10 Tauren | 198, 24, -151, -328 (rows of 3, 3, 3, 1) | 211, 35, -141, -317 |

A slash parts the ranks. `t_formation_ranks.c` checks the slots of eight of these through both entry points,
`t_formation_columns.c` four of the column counts, `t_formation_widths.c` five of the widths below, and
`t_group_move_player_spread.c` the grid of one kind.

How far each rank's outer units stood from the row's middle (1.29.2, `tools/parity/probes/formation-widths.j`), and
Open Work Work's slots:

| Group | 1.29.2 | Open Work Work |
| --- | --- | --- |
| 4 Tauren, 4 Peasants | 256 (3 + 1) / 288 | 256 / 288 |
| 3 Tauren, 3 Peasants | 255 / 287 | 256 / 288 |
| 2 Tauren, 2 Peasants | 129 / 160 | 128 / 160 |
| 1 Tauren, 4 Headhunters | 0 / 286 | 0 / 288 |
| 3 Tauren, 4 Headhunters | 271 / 286 | 272 / 288 |
| 4 Tauren, 3 Headhunters | 256 (3 + 1) / 272 | 256 / 272 |
| 4 Tauren, 4 Headhunters, either made first | 269 (3 + 1) / 284 | 272 / 288 |
| 4 Grunts, 4 Peasants | 285 / 301 | 288 / 304 |
| 8 Footmen, 4 Riflemen | 289 / 287 | 289 / 288 |
| 9 Footmen, 3 Riflemen | 281 / 280 | 282 / 281 |
| 2 Footmen, 2 Riflemen | 97 / 95 | 97 / 96 |

Columns 1.29.2 stood Footmen and Riflemen in (`tools/parity/probes/formation-columns.j`, scenes c1 to c14): three
for 3+3, 5+5, 6+6, 5+3, 3+5, 5+6 and 6+5; four for 7+7, 5+4, 4+5, 6+4, 4+6, 3+4 and 10 Footmen alone.

## Not matched yet

- **The reach is known only between 320 and 431.** Every measured scene fits any reach in that range; within it only
  creeps of collision 47 (three per row at 320, four at 431) and 64 (two or three) would stand otherwise, and none
  was measured.
- **The back ranks wait** about a second before they walk ([formation movement](formation-movement.md#not-matched-yet));
  Open Work Work starts every rank at once.

## Running it

`tools/parity/probes/formation-rank.j` (the q scenes: Footmen, Riflemen and Peasants),
`tools/parity/probes/formation-rank-sizes.j` (the r scenes: other collisions, and one kind's centre),
`tools/parity/probes/formation-columns.j` (the c scenes: columns; the d scenes: widths) and
`tools/parity/probes/formation-widths.j` (the e scenes: widths of Tauren, Headhunters and Peasants) are spliced into
the flat map as the [unreachable-point probe](move-unreachable-goal.md#running-it) is, and run with a right-click
each scene asks for ([measuring retail](../../retail-measurement.md)):

```bash
python3 tools/oww.py retail rank.w3x --fullscreen --size 800x600 --clicks fm-ask.txt --result fm-flat.txt
```

The trace's `E` lines give each unit's end point; turn them into the travel's frame (the issued point is in the `I`
lines) and group them into rows by their distance along it.

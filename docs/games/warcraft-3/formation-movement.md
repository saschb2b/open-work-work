# Formation movement

A group a player orders to move keeps formation in 1.29.2: every unit walks at the slowest member's speed, so the group
arrives together. The player can turn this off with the minimap's Formation button or Alt-F, and can flip it for one
order by holding Alt, when the Options' Formation toggle row is on. Issue
[#563](https://github.com/saschb2b/open-work-work/issues/563).

## Measured in 1.29.2

A probe map with three Footmen, three Riflemen and a Knight, all selected and given one right-click, logged each
unit's distance from its start 1 to 5 seconds after the order (December 2026):

| Case | Knight | Footman | Rifleman |
|---|---:|---:|---:|
| Formation on (the default), plain order | 1303 at 5 s | 1271 | 1310 |
| Alt held on the order | about 350/s (1715 at 5 s) | about 270/s | about 270/s |
| Minimap button turned off, plain order | 1602 at 5 s | about 1130 | about 1243 |
| Button off, Alt held | about 1310 at 5 s: formation again | | |
| Options' Formation toggle off (registry `formationtoggle` 0), Alt held | 1394 at 5 s: Alt does nothing | | |

- **On** holds everyone at the group's speed, about 270 a second. The button shows its On art (dots in rows).
- **Off** lets each unit walk at its own speed: the Knight runs ahead.
- **Alt** on the order flips the preference for that order only: off when it is on, on when it is off. The Options row
  decides whether Alt does this at all (`FORMATION_TOGGLE_INFO`: Alt toggles the preference for a move or attack
  order); it is on by default.
- `FORMATION_TOOLTIP` reads "Toggle Formation Movement (Alt-F)".

### Attack-move

The same group, given one attack-move to empty ground (the A key, then a left click) instead of a right-click, with
`tools/parity/probes/formation-attack.j` (December 2026, [#792](https://github.com/saschb2b/open-work-work/issues/792)).
Distance from the start 5 s after the order:

| Case | Knight | Footman | Rifleman |
|---|---:|---:|---:|
| m1: formation on, right-click | 1258 | 1349 | 990 |
| m2: formation on, attack-move | 1244 | 1335 | 977 |
| m3: Alt-F (off), right-click | 1404 | 1344 | 1264 |
| m4: formation off, attack-move | 1395 | 1338 | 1257 |
| m5: Alt-F (on again), attack-move | 1246 | 1336 | 976 |

- **An attack-move keeps formation** exactly as a move does: on, the Knight walks the group's 270 a second; off, it
  runs its own 350.
- **It uses the move's slots.** Ten seconds after the order the three Footmen of m1 and m2 stood at the same three
  points across the travel (to 0.1 unit), with formation on and off.
- **Triggers read the click.** Every unit's issued attack order, as `GetOrderPointX` and `GetOrderPointY` read it,
  is the clicked point, not the unit's slot.
- **The back row waits.** With formation on the Riflemen behind the Footmen stood still for the first second after
  either order, then walked at 270; with it off they started at once.

### Waiting for a straggler

Four Footmen side by side 72 apart at x -1500 and a fifth on the line behind them, given one `GroupPointOrder` to
(3000, 0), with `tools/parity/probes/group-regroup.j` (scenes q1 to q9) and the r scenes of the same layout 2000 west
(December 2026, [#718](https://github.com/saschb2b/open-work-work/issues/718)). The gap is the front's centre ahead of
the fifth once the front walked on again; the fifth's slot is a rank (about 105) behind theirs, so its lag behind its
own slot is the gap less 105.

| Scene | Fifth behind | Front stood | Gap after (1.29.2) | Gap after (Open Work Work) |
|---|---:|---|---:|---:|
| r1, r2 | 300, 600 | no (r2: one Footman 0.1 s) | | |
| q1 | 700 | 0.6 to 0.8 s, from 3.6 s | 530 | 572 |
| q2 | 800 | 0.7 to 1.3 s, from 3.5 s | 591 | 578 |
| q3 | 900 | 1.0 to 1.6 s, from 3.5 s | 587 | 577 |
| q4 | 1000 | 0.7 to 1.9 s, from 3.6 s | 592 | 589 |
| q9 (ordered to (500, 0)) | 1200 | 1.4 to 2.6 s, from 3.6 s | 599 | 573 |
| q5, q6 | 1500, 1800 | no | | no wait (q5) |
| q7 (one Footman in front) | 1200 | 2.6 s, from 3.9 s | 487 (same rank) | 471 |
| q8 (eight in front, two rows) | 1200 | 1.6 to 2.2 s, from 3.8 s | 646 (slot 155 behind) | 631 |

- **The front walks 3.5 s first**, whatever the gap and wherever the point: the wait never starts at the order.
- **It waits while a groupmate lags about 490 behind its slot**, and walks on once it has closed to that: 482 to 494
  in every scene that waited, with one, four or eight in front.
- **Not for one far off.** 1201 apart when the wait would start, the front waited (q7); 1431 apart, it never did (q5).
- **The speed holds.** The whole group walks the slowest member's speed throughout; `SetUnitMoveSpeed(f0, 100)` gave
  150 (the floor) and the group walked 150.

### Through a gap

Footmen six abreast and 80 apart, 500 before a wall 384 thick with a gap in it, every twelve of them on one
`GroupPointOrderById` to a point 2200 behind it (`tools/parity/probes/group-gap.j`, December 2026,
[#3397](https://github.com/saschb2b/open-work-work/issues/3397)). Seconds after the order until the first, the middle
and the last one were through:

| Footmen, gap, order | 1.29.2 | Open Work Work before | now |
|---|---|---|---|
| 12, 96, move | 5.9, 11.1, 14.7 | 4.1, 28.1, 35.0 | 3.8, 7.3, 8.8 |
| 12, 128, move | 4.6, 8.1, 10.5 | 3.9, 7.8, 9.3 | 3.8, 5.1, 6.1 |
| 24, 128, move | 4.4, 10.5, 15.4 | 5.2, 33.5, 38.3 | 3.7, 6.8, 12.2 |
| 24, 128, AImove (a computer's captain gives it) | 5.2, 11.9, 16.0 | 4.9, 37.9, 46.2 | 3.9, 8.7, 12.7 |
| 24, 192, move | 4.0, 9.1, 13.9 | 3.7, 6.0, 13.1 | 3.7, 5.8, 9.1 |
| 12, 128, attack | 3.6, 6.1, 9.4 | 3.6, 8.1, 11.9 | 3.6, 5.0, 6.4 |

- **1.29.2's file through without a break**, one every half second, though the first are more than 490 ahead of the
  last by then.
- **Ours stood still in the gap** for up to 17 s: whoever was in it waited for those behind, and they could not get past.
  In a test with the walls elsewhere 5 of 24 came through and no more after that. A computer's army of 21 took 140 s for
  the first 1000 out of its base, between two of its own buildings.

### Setting out

Footmen four abreast and 80 apart at a start location of (4)LostTemple, every twelve of them on one order to the next
start location, far beyond sight (`tools/parity/probes/group-route.j`, December 2026,
[#3397](https://github.com/saschb2b/open-work-work/issues/3397)). Seconds after the order until the first and the last
one had walked 30, and how far the last one had come after 20 s:

| Footmen, order | 1.29.2 | Open Work Work before | now |
|---|---|---|---|
| 12, AImove (a computer's captain gives it) | 0.7 to 1.3, 3198 | 8.2 to 10.6, 2059 | 1.0, 4216 |
| 12, move | 0.5 to 1.2, 3351 | 0.7 to 10.2, 883 | 0.6 to 0.7, 4087 |
| 12, attack | 0.5 to 1.7, 3921 | 3.3 to 5.5, 1369 | 0.8, 3959 |
| 24, AImove | 0.2 to 1.4, 2937 | 0.2 to 6.5, 1754 | 0.2 to 0.9, 2737 |

- **1.29.2's set out together.**
- **Ours waited for route fields.** Only a player's Move and right click shared one. Everybody else in a group had a field
  to their own place built, one after the other, and with more places than the router keeps fields (16) an army of two
  dozen never had them all: computers' armies crawled, and so did a player's group on an attack-move.
- **Those who shared one stopped at the point.** With a right click just before a wall, 9 of 12 Footmen got to their
  places and the 3 behind the wall did not.

## How Open Work Work does it

- **The preference** is per player and on at each map's start (`g_formation.c`, `G_FormationOn`, `G_SetFormationOn`,
  reset in `G_LoadMap`). It is input state, as the creep camp switch is, and is not saved. The `formation`
  command flips it: the minimap button's click and `bind ALT+F "cmd formation"` in `share/config.cfg`.
- **The button** shows `MiniMapFormationOnButton` or `MiniMapFormationOffButton` from the recipient's `war3skins.txt`
  ([minimap buttons](minimap-buttons.md)). A change drops the console cache (`resourcebar.gold = -1`), so the button
  is sent again with its new art.
- **Alt.** The client ends a world order in the word `formation` while Alt is held and the player's `cl_formation_toggle`
  is on (`CL_OrderModifierWords`, after Shift's `queue`, before Ctrl's `subgroup`). `G_ClientCommand` strips it and
  marks that one dispatch, so `G_OrderKeepsFormation` returns the preference flipped. Alt and a left click is still
  `+pan` (`bind ALT+MOUSE1`); Alt and a right click reaches `+smart` as Shift does.
- **The move and the attack-move.** `S_MovePlayerGroupOrder` (`skills/s_move.c`), behind both `move_selectlocation`
  and the Attack button's ground click (`attackmove_selectlocation`, `skills/s_attack.c`), gives a group of two or more
  a group speed and group id only when `G_OrderKeepsFormation` says so. Off, each unit walks at its own speed with no
  group, but still to its own slot round the point. Every unit's issued point is the clicked one. The cap holds while a
  unit walks the leg (`move_on_group_leg`: a move's walk or `S_AttackMoveWalking`). A queued leg keeps what its order
  decided.
- **One route for the group.** Every order for a group, a player's as well as a script's or a captain's
  (`S_MoveScriptGroupOrder`), leads its members by one route field to the point (`S_GroupRoute`,
  `skills/s_move_route.c`), and so does a leg behind Shift when it begins. A member goes by it until it is as near to the
  point as its own slot is, by the field's own measure, and the rest by a way of its own, in most cases straight. One
  whose slot is more than 1024 on foot from the point (`MOVE_SHARE_WALK`), behind a wall or below a cliff, has a way of
  its own from the start.
- **Waiting for a straggler.** `move_regroup` (`skills/s_move.c`), run by the 100 ms group refresh, makes a member
  whose leg began (`movement_t.leg_started`) at least `MOVE_REGROUP_AFTER` (3.5 s) ago stand while a groupmate within
  `MOVE_REGROUP_REACH` (1300) of it is more than `MOVE_REGROUP_GAP` (490) farther from its own slot. The stand is the
  walker's yield stand (`movement_t.yield_until`, [walkers standing aside](move-yield.md)), held one refresh at a
  time, so it ends on the first refresh that finds no laggard. A laggard blocked for a second (`blocked_frames`) is
  not waited for: not measured, a guard so a member that cannot get on does not hold the group for good. **Nobody waits
  with a walker close behind** (`move_followed`, within `MOVE_REGROUP_ROOM`, 64 between their edges, of the same player
  but of any group). The last members are looked at first, so a whole column moves on when its end does, and the front
  of an open field still stands. One caught by the wait a step or two short of its place takes the place afterwards.
- **The Options row.** Enable Formation Movement toggle is live on both Options pages (`OPTC_FORMATION_TOGGLE`,
  [Gameplay and Sound options](../../gameplay-and-sound-options.md)).

## Not matched yet

- Script group orders (`GroupPointOrder`, [group spread](group-order-spread.md)) always keep formation; the player's
  preference applies to the orders a player gives.
- An attack-moving unit that stops to fight leaves the group's pace, and attack-moves on at its own speed after the
  fight (`order_attackmove` starts a fresh leg). What 1.29.2 does after a fight is not measured.
- The back row's one-second wait with formation on is not modelled as a wait of its own: everyone starts at once. A
  member whose way is blocked by a groupmate walking its way queues behind it instead of stepping round it
  ([crowd melee](crowd-melee.md#the-march)), so a block files out row by row as 1.29.2's does.
- Only a move's walk waits for a straggler; an attack-moving group does not, and 1.29.2's attack-move is not measured.
  Whether the 3.5 s is time or the distance walked (about 950 at 270) is not settled: every scene walked 270.
- [Through a gap](#through-a-gap) ours are faster than 1.29.2's by 3 to 6 s for the last one: they follow each other
  every 0.2 to 0.4 s, not every half second. Whether 1.29.2's front waits behind the wall is not measured, only when each
  of them is through.
- Whether 1.29.2 keeps the preference between games (an unwritten registry value `formations` exists in the
  executable) is not measured.

## Tests

- `games/warcraft-3/game/tests/t_formation.c`: a mixed group walks at the slowest speed by default, at its own after
  the `formation` command, the word flips one order both ways and combines with `queue` and `subgroup`, and the button
  shows On or Off art.
- `games/warcraft-3/game/tests/t_formation_attack_move.c`: an attack-move keeps formation by default, walks at each
  unit's own speed with it off, the word flips it for one order, the group stands in the move's slots, and a queued
  attack-move leg keeps its group.
- `games/warcraft-3/game/tests/t_group_regroup.c`: four Footmen wait 3.5 s into the walk for a fifth 1000 behind and
  walk on 589 ahead of it (1.29.2: 592), never for one 1500 behind, and a save keeps the leg's start.
- `games/warcraft-3/game/tests/t_group_gap.c`: five of the probe's scenes, each through its gap within 6 s of 1.29.2's.
- `games/warcraft-3/game/tests/t_group_route.c`: twelve Footmen set out within half a second of 1.29.2's last on each of
  the script's and the player's orders, queued ones too; each gets to a place out of sight of the point; the ring of
  waypoints may wrap on the way, and a save keeps the route.
- `tests/test_net_formation_word.c`: the client's words for each mix of Shift, Alt and Ctrl and the two options.
- `t_minimap_buttons.c` (the button's click), `t_options_gameplay.c` and `test_menu_fdf.c` (the Options rows).

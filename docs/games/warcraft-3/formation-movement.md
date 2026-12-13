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
- **The move.** `move_selectlocation` (`skills/s_move.c`) gives a group of two or more a group speed and group id only
  when `G_OrderKeepsFormation` says so. Off, each unit walks at its own speed with no group, but still to its own slot
  round the point. A queued leg keeps what its order decided.
- **The Options row.** Enable Formation Movement toggle is live on both Options pages (`OPTC_FORMATION_TOGGLE`,
  [Gameplay and Sound options](../../gameplay-and-sound-options.md)).

## Not matched yet

- Script group orders (`GroupPointOrder`, [group spread](group-order-spread.md)) always keep formation; the player's
  preference applies to the orders a player gives.
- Formation applies to move orders here, not to attack-move, whose units walk at their own speed
  ([#792](https://github.com/saschb2b/open-work-work/issues/792)).
- `FORMATION_TOOLTIP_UBER` says melee units go in front and ranged ones behind. The slots here do not sort by range
  ([#793](https://github.com/saschb2b/open-work-work/issues/793)).
- Whether 1.29.2 keeps the preference between games (an unwritten registry value `formations` exists in the
  executable) is not measured.

## Tests

- `games/warcraft-3/game/tests/t_formation.c`: a mixed group walks at the slowest speed by default, at its own after
  the `formation` command, the word flips one order both ways and combines with `queue` and `subgroup`, and the button
  shows On or Off art.
- `tests/test_net_formation_word.c`: the client's words for each mix of Shift, Alt and Ctrl and the two options.
- `t_minimap_buttons.c` (the button's click), `t_options_gameplay.c` and `test_menu_fdf.c` (the Options rows).

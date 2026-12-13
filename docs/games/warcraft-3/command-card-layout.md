# Command card layout: buttons that share a cell

The command card is 4 x 3 cells. Each button names its cell with `Buttonpos=x,y` (unit, ability, upgrade and
command text; a map's `ubpx`/`ubpy`, `abpx`/`abpy`, `gbpx`/`gbpy`; the player's
[CustomKeys.txt](custom-keys.md)). Stock data and maps often put two buttons on one cell: a producer's Trains list,
a builder's towers on their base tower's cell, Legion TD's ten races at 0,0, the Storm and Earth elementals'
abilities, or a CustomKeys.txt edit.

## The rule, measured in 1.29.2

In card order, the first button keeps its cell. Each later button on a taken cell takes:

1. the first free cell after its own, reading row by row (left to right, then the next row down) to the card's end;
2. if there is none, the nearest free cell before its own, going back toward 0,0;
3. if there is none, nothing: the button is not shown.

A button whose data names no cell (no `Buttonpos` at all; the test fixtures' commands have none) is placed after
all the others, in the first free cell from 0,0, so it never takes an authored cell. `G_AddCommandButton` leaves
such a button at 255,255 for this; it used to give it the cell of its index on the card, which could land on an
authored one.

`CommandCard_Place` (`games/warcraft-3/common/command_card.h`) is the rule, shared with the Options' Hotkeys page
([hotkey editor](hotkey-editor.md)); `G_ResolveCommandButtonCollisions` (`games/warcraft-3/game/hud/hud_unit.c`)
applies it to every card: the unit
card at each return of `G_GetCommandButtons`, and the build menu (`G_BuildMenuButtons`, `skills/s_build.c`), where
Cancel's cell counts as taken first. It returns the count of buttons left, packed at the front in card order.

## Measurements

Measured 2026-12-13 with `tools/oww.py retail` on an Altar of Kings whose `Trains` list names Paladin copies, each
with its own icon (`maptool -objects ... -new Hpal -obj H000.uico=... -obj H000.ubpx=1 -obj H000.ubpy=1 -obj
halt.utra=H000,...`). Set Rally Point holds 3,1 and is placed before the Trains list.

| Copies and their cell | 1.29.2 card |
|---|---|
| 5 at 2,2 (Hpal's own) | H000 2,2; H001 3,2; H002 1,2; H003 0,2; H004 2,1 |
| the same 5, list reversed | the first in the list at 2,2, then 3,2, 1,2, 0,2, 2,1 |
| 9 at 1,1 | H000 1,1; H001 2,1; H002-H005 0,2 to 3,2; H006 0,1; H007 3,0; H008 2,0; 0,0 and 1,0 empty |
| 12 at 1,1 | as above, then H009 1,0 and H00A 0,0; H00B is not shown |

The earlier CustomKeys.txt measurement on a Peasant agrees: `[Ahar] Buttonpos=0,2` (Build's cell) put Gather at
1,2 and pushed Call to Arms (1,2 in the data) to 2,2 ([custom keys](custom-keys.md#measured-in-1292)).

Before this, only producers (a `Trains` or `Upgrade` list) and the build menu spread their buttons, each to the
card's first free cell from 0,0, and a full card left the rest overlapping. Ordinary units, such as the Storm
elemental, the Peasant under CustomKeys.txt or a map that moves one ability onto another's cell, kept the buttons
on top of each other; the elementals had a special case of their own, which this rule replaces.

## Not covered

- A shop's card: its item or unit buttons fill the cells in list order, and the shop unit's own buttons are spread
  among themselves before they are added after them (`Get_Commands_f`, `hud_infopanel.c`), so a shop button and a
  unit button can still share a cell.
- The order in which 1.29.2 places the kinds of button (commands, abilities, Trains, research) is measured only as
  far as the cases above go; the card adds them in `G_GetCommandButtons` order.

## Tests

`games/warcraft-3/game/tests/t_button_collisions.c` (`wc3_button_collisions.*`): the three Altar layouts above and
a Peasant whose map moves Repair onto Gather's cell. `wc3_custom_maps.build_menu_moves_towers_that_share_a_button_place`
and `wc3_upgrade_button_collisions.*` cover the build menu and an Upgrade list. The fixture's Call to Arms
(`games/warcraft-3/tests/resources-src/Units/HumanAbilityFunc.txt`) sat on Repair's 1,1; it now has 1.29.2's `Buttonpos=1,2` and
`Unbuttonpos=2,2`.

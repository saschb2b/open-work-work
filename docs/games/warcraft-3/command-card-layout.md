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
card at each return of `G_GetCommandButtons`, the build menu (`G_BuildMenuButtons`, `skills/s_build.c`), and the
Hero Skills learn submenu (`SelectSkillButtons`, `skills/s_selectskill.c`, [hero abilities](hero-abilities.md#skill-menu)),
where Cancel's cell counts as taken first. It returns the count of buttons left, packed at the front in card order.

## Undead town halls

Halls of the Dead (`unp1`) and Black Citadel (`unp2`) keep their automatic weapons. Their cards leave manual
Stop and Attack off. With the upper-right cell free, Research Backpack (`Rupm`) keeps its authored position
at 3,0 and its Tomb of Relics requirement. Necropolis already follows that card layout. Armed towers retain
their manual weapon commands.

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

## Research indicators

TFT units can own passive abilities before the owner's research enables them. Storm Hammers (`Asth`), Flying
Machine Bombs (`Agyb`), Flak Cannons (`Aflk`), Fragmentation Shards (`Afsh`) and Magic Sentry (`Adts`) occupy
their authored cells in both states. The HUD uses the ability's research requirement for the disabled art and
tooltip. Completed research lights the same passive icon. The separately authored Flare, Reveal, Cloud and
Control Magic commands stay in their own cells and become usable when their own research completes.

## A shop's card

A shop's `Sellitems`/`Makeitems` and `Sellunits` buttons take their own `Buttonpos` too, but each kind in its own
order (`G_GetShopButtons`, `units/g_stock.c`):

- **Items**, in list order. An item whose data names no `Buttonpos` (ItemFunc.txt's `pinv`, `spro`, `bspd`) is at
  0,0, not placed after the others.
- **Units**, in two passes: first every unit whose cell no earlier unit in the list names, then the others in list
  order. So a unit on a free cell keeps it even when a clashing unit comes before it.
- A Tavern's dead Heroes (Awaken) come last, from the first free cell.

The card rule above then moves each clashing button. The stock slots (`SetAllItemTypeSlots`,
`SetAllUnitTypeSlots`, 11 after `InitBlizzard`) do not shorten the authored lists: they bound only the stock added
at run time ([neutral shops](neutral-shops.md#jass-stock-overrides)).

Measured 2026-12-14 with `tools/parity/probes/shop-button-positions.j` on Lost Temple. The probe makes three
custom Taverns and a custom Goblin Merchant with `maptool -objects ... -new ntav -new ntav -new ngme -new ntav
-obj n000.useu=... -obj n003.useu=Hpal,Otch,Nalc` and selects each one. Cells count row by row from 0,0 (0 to 11):

| Shop and list (`Buttonpos` cell) | 1.29.2 card |
|---|---|
| Tavern, its 8 Heroes in reverse order (no clashes) | each at its cell |
| Hpal 10, Hamg 8, Hmkg 9, Hblm 4, Obla 8, Ofar 9, Otch 10, Oshd 4, Udea 8, Ulic 10, Udre 9, Ucrl 4 | 10, 8, 9, 4, then 11, 7, 6, 5, 3, 2, 1, 0 |
| Hpal 10, Otch 10, Nalc 11 | Hpal 10, Otch 9, Nalc 11 |
| pinv -, spro -, shea 9, pnvl 10, stel 7, cnob 0, prvt 1, tret 8, dust 3, bspd -, stwp 6, phea 4 | 0, 1, 9, 10, 7, 2, 3, 8, 4, 5, 6, 11 |
| the 12 Heroes and the 12 items again after `SetAllUnitTypeSlots(4)` and `SetAllItemTypeSlots(4)` | unchanged |

In one pass, Otch would have taken 3,2 and pushed Nalc to 1,2. Placing the units in two passes like the items
would have put pinv at 2,0 and cnob at 0,0. Before this, both kinds filled the cells in list order and stopped
at the slots, so Poke War's Tavern showed 11 of its 12 Pokemon, out of place.

## Naval transports

An empty Orc Transport Ship (`obot`) shows Load (`Slo3`) at 0,2. Its naval Unload command (`Sdro`) appears at
1,2 as soon as the first passenger boards and disappears when the last one leaves. At ten passengers
Load disappears until a seat opens. Boarding and unloading invalidate the card without a new selection.

On Lost Temple, keep the ship selected and issue `load` on a new friendly Grunt 90 units away every
two seconds. Check `IsUnitLoaded` before issuing the next order. Of eleven attempts, TFT 1.29.2 took ten.
`tools/oww.py data slk AbilityData Sch5 DataA1` gives ten with and without `--roc`. The old eight-pointer
hold stopped boarding early. `MAX_CARGO` now holds ten references and `S_CargoCapacity` still limits each
holder to its own ability data. The HUD uses that playable capacity.

For the overhead bar, clear the map's units, use start location 0 and place an enemy ship 400 units west
and an empty friendly one 400 east. Load one enemy Grunt and confirm `IsUnitLoaded`. In TFT 1.29.2 the
loaded owner's bar spans 141×9 pixels at 1024×768 and stays visible when the enemy is selected. The empty
ship has no persistent bar. Hovering the enemy shows life but no occupancy, and its panel omits passengers.
`G_CustomizeEntity` withholds the ship's packed `ENT_CARGO` from other players. The client draws occupied
segments for owned entities between hovers using the same layout as the hover and held health bars.
Run `tools/oww.py test core 'client_layout.occupied*'` and `tools/oww.py test wc3-engine 'wc3_ship*'`.

At 1024×768 the retail sockets start near (397,649) and repeat every 49×58 pixels in five columns.
The old single row put passengers seven and eight behind the inventory. The owner's panel tracks health
bytes per view because hidden passengers have no world snapshots. The empty ship uses `MechanicalClass`
from `Units/UnitGlobalStrings.txt`. Run `tools/oww.py test wc3-engine 'wc3_ship_panel.*'`.

## Not covered

- The shop unit's own buttons are spread among themselves before they are added after the merchandise
  (`Get_Commands_f`, `hud_infopanel.c`), so a shop button and a unit button can still share a cell.
- Whether a producer's `Trains` list goes in two passes like a shop's `Sellunits` (the Altar cases above put every
  copy on one cell, which cannot tell them apart).
- The order in which 1.29.2 places the kinds of button (commands, abilities, Trains, research) is measured only as
  far as the cases above go; the card adds them in `G_GetCommandButtons` order.

## Tests

`games/warcraft-3/game/tests/t_button_collisions.c` (`wc3_button_collisions.*`): the three Altar layouts above and
a Peasant whose map moves Repair onto Gather's cell. `games/warcraft-3/game/tests/t_shop_button_positions.c`
(`wc3_shop_button_positions.*`): the shop cards above. `wc3_custom_maps.build_menu_moves_towers_that_share_a_button_place`
and `wc3_upgrade_button_collisions.*` cover the build menu and an Upgrade list. The fixture's Call to Arms
(`games/warcraft-3/tests/resources-src/Units/HumanAbilityFunc.txt`) sat on Repair's 1,1; it now has 1.29.2's `Buttonpos=1,2` and
`Unbuttonpos=2,2`.

## Archer abilities

The Archer has three different icons in the retail survey (`input-cards.j`, stage 96). Hide (`Ashm`) is at
2,1 and dims by day. Mount Hippogryph (`Aco2`) is at 0,2 and dims until Hippogryph Taming. The moon at 1,2
is the always-lit passive Elune's Grace (`Aegr`). A held selection showed the Hide icon turn on at night and
dim again by day. The server refreshes the card on those phase changes, using the existing per-view cache
that already follows mana affordability. Hide order validation and the passive Shadow Meld fade use their
existing behavior.

## Militia

TFT Militia (`hmil`) and Peasants share the authored Harvest, Call to Arms and Repair ability list. The
Militia card suppresses Harvest, Repair and the Build submenu. Back to Work uses `Amil`'s alternate art
and position at 2,2. Returning to an eligible Keep restores the same unit's Peasant card with all three
worker actions. This presentation uses the unit's current type, including Militia created directly by a script.

## Hotkey resolution and dispatch

Measured in Warcraft III 1.29.2 (`#2761`) using `maptool -objects` probe maps (`war3map.w3u`, `w3t`, `w3a`,
`w3q`, and `war3map.wts`) driven by `ForceUIKey` and `ForceUICancel`:

- **Map `TRIGSTR_` hotkeys:** World Editor exports `stringExt=1` hotkey fields (`uhot`, `ahky`, `auhk`, `arhk`,
  `ghk1`) into `war3map.wts` as `TRIGSTR_NNN`. Retail resolves them for building upgrades (`uupt`), shop units
  (`useu`), shop items (`usei`), research (`ures`), and hero learn/cast/toggle abilities (`arhk`/`ahky`/`auhk`),
  and never matches `'T'`. `G_ResolveCommandHotkey` (`games/warcraft-3/game/hud/hud_hotkey.c`) splits per-level
  lists (`text_level`), resolves `G_LevelString`, trims quotes/whitespace/`//` comments, and maps Escape codes
  (`27` from `CommandStrings.txt` and `512` from `CustomKeys.txt`) to ASCII ESC (`27`, `K_ESCAPE`).
- **Explicit empty `uhot=""`:** Setting `uhot=""` on either a custom unit (`h001` from `hfoo`) or a stock unit
  (`hpea`) removes its hotkey in 1.29.2 instead of inheriting or falling back to stock profile text.
- **Altar Revive and Tavern Awaken:** Both buttons inherit the dead Hero's `uhot` / `CustomKeys.txt` hotkey
  (`G_BuildHeroReturnButton`, verified with custom Hero `uhot=TRIGSTR -> V`).
- **Cancel buttons and `Q`:** Cancel buttons (`CmdCancel`, `CmdCancelBuild`, `CmdCancelTrain`, `CmdCancelRevive`)
  emit `frame.hotkey = K_ESCAPE` (`27`) instead of `'2'`, so `SCR_LayoutKeyEvent` dispatches Escape unwrapped
  without hardcoding `CmdCancelBuild`. `games/warcraft-3/share/config.cfg` no longer binds plain `q` to Quests
  (retail binds `F9` only), unblocking `Q` command-card hotkeys; digit keys `0`–`9` remain bound to control
  groups as in 1.29.2 (`ForceUIKey("1")` did not activate `uhot="1"` or stock `rde0` `Hotkey=1`).
- **Unmapped SDL keys:** `CL_SDLKeyToKeyCode` returns `0` for unmapped `SDLK_SCANCODE_MASK` and non-ASCII keys
  (CapsLock, NumLock, Numpad, Shift, German umlauts) instead of truncating into ASCII/control-group/`K_AUX` codes.

Tests: `games/warcraft-3/game/tests/t_command_card_hotkeys.c` (`wc3_command_card_hotkeys.*`),
`games/warcraft-3/tests/test_hotkeys_dispatch.c` (`client_screen.command_card_*`,
`client_screen.wc3_default_config_*`), and `client_input.unmapped_sdl_keys_*`.

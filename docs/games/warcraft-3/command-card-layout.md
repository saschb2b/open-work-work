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
applies it to every card: the unit card (`G_BuildCard`, `hud/card_order.c`), the build menu (`G_BuildMenuButtons`,
`skills/s_build.c`), and the Hero Skills learn submenu (`SelectSkillButtons`, `skills/s_selectskill.c`,
[hero abilities](hero-abilities.md#skill-menu)), where Cancel's cell counts as taken first. It returns the count of
buttons left, packed at the front in card order.

## Size and place of the buttons

Measured in 1.29.2 at 1600x1200, where a pixel is 0.0005 of the canvas, by fitting each icon's texture to the picture;
the error is under a tenth of a pixel ([#2948](https://github.com/saschb2b/open-work-work/issues/2948),
[#3353](https://github.com/saschb2b/open-work-work/issues/3353)). At 1024x768 a unit of the canvas is 1280 pixels.

| | Size | First one, top left | To the next |
|---|---|---|---|
| Command button | 0.038 | 0.618125, 0.469 | 0.043625 across, 0.043 down |
| Item, and the filler of a slot the unit does not have | 0.03125 | 0.51625, 0.488125 | 0.04 across, 0.038125 down |
| Hero button | 0.038 | 0.00375, 0.02625 | |
| Idle worker button | 0.038 | 0.00375, 0.392 | |

- The picture fills its button. Under the held mouse button it shrinks to 0.96, round the same middle, on the card and in
  the slots alike.
- The number box is 0.016 on all four, with digits of size 9.

Ours drew a picture of 0.0361 in a button of 0.039, 2 to 3 pixels too high at 1024x768, and shrank it to 0.875.
`games/warcraft-3/common/ui_command_grid.h` has the card's numbers, `hud/hud_inventory_grid.c` the slots' and
`hud/hud_shortcuts.c` the two at the left edge. The scene:

```bash
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-card-grid.j \
  tools/parity/probes/input-card-grid-1600.txt --size 1600x1200 --timeout 240
```

## Card order

Which button goes first decides what a full card drops (#3239). In 1.29.2 one order holds for every card of a game:

1. The plain commands come first: Move, Stop, Attack, Build, Hero Abilities, Cancel. Cancel keeps 3,2 on a full card.
2. The first unit made of a type, whoever owns it and whether or not anyone selects it, adds what its card can show
   and the order does not hold yet, at the end: its `Researches`, its `Trains`, the revival of Heroes (`urev`), its
   `Upgrade` list, then its `abilList`. Set Rally Point is the list's `ARal` at its place there. A producer that does
   not list `ARal` has it after the abilities.
3. Nothing leaves the order. A type made later follows it for every entry the two share, though its own lists are in
   another order, and though the first type's units are gone. A trained unit or a finished research does not add its
   own button. A unit that carries an ability does add that ability.

So a button's place on one building depends on what was made before. `G_RegisterCardCommands` (called by
`G_SpawnUnitForm`, for new units and new forms) keeps the order, `G_SortCardButtons` applies it, and `G_BuildCard`
collects every button the unit offers before the first one takes a cell. Cards used to place Set Rally Point and the
abilities first and the dead Heroes last, and to stop collecting at twelve buttons: a full producer lost its revive
buttons and Cancel. A button no type lists, such as a learned Hero skill, stays behind the one collected before it.

The order is no part of a save. After a load it is made again from the living units in entity order, which can differ
from the first game's if the first unit of a type is gone.

### A dead Hero's cell

Each dead Hero holds a slot, and slot *n* names the card's *n*th cell, row by row (`units/revive_slots.c`). The
button then moves from there as any other.

- A Hero takes its player's lowest free slot as it becomes revivable, at the end of its death time and not at the
  kill. Six killed in one frame stood in the order their death times ended.
- It keeps the slot until it lives again or is removed. The cells after it do not close up, also while it is being
  revived, and the next Hero to become revivable takes the gap.
- The slots are the same on an Altar, on any other `urev` building and for a Tavern's Awaken buttons.
- A revive button shows the Hero's level in its number box. So does an Awaken button while a customer stands by the
  Tavern. Without one it is dark and shows no number.

Like the order, the slots are no part of a save: after a load the dead Heroes take them in entity order.

### Measured cards

Measured 2026-12-20 with `tools/parity/probes/input-revive-card.j`, whose header gives the map's `maptool` command.
Play it with `nice python3 tools/parity/probes/input-probe.py tools/parity/probes/input-revive-card.j
tools/parity/probes/input-revive-card.txt --stock "$PWD/build/parity/revive-card.w3x" --size 1024x768`. `h000` has the
lists of a custom map's barracks: `ures=Rhan,Rhme,Rhar`, `uupt=htow,hbla,hkee,hcas`, `uabi=Adts,ACnr,ACav,ARal` and
`urev=1`. MK, BM, Pal and Arch are the Mountain King, Blademaster, Paladin and Archmage, dead in this order.

| `h000`, the first type of its game | Row 0 | Row 1 | Row 2 | Not shown |
|---|---|---|---|---|
| No Hero dead | Rhme, htow, -, hbla | Rhar, -, Adts, Rally | hkee, hcas, Rhan, ACav | |
| One | Rhme, MK, htow, hbla | Rhar, -, Adts, Rally | hkee, hcas, Rhan, ACav | |
| Three | Rhme, MK, BM, Pal | Rhar, htow, hbla, Adts | hkee, hcas, Rhan, ACav | Rally |
| Four | Rhme, MK, BM, Pal | Rhar, Arch, htow, hbla | hkee, hcas, Rhan, Adts | ACav, Rally |
| Four, Rhme under research | MK, BM, Pal, Arch | Rhar, htow, hbla, Adts | hkee, hcas, Rhan, Cancel | ACav, Rally |
| Four, MK being revived | Rhme, BM, Pal, Arch | Rhar, htow, hbla, Adts | hkee, hcas, Rhan, Cancel | ACav, Rally |

`ACnr` has no icon. During a research that upgrade's button is gone and the other upgrades are dark. The revive
buttons stay bright. The same lists without `urev` offer no revival, and neither does the stock Barracks.

Other cards of the scene and its variants:

- A building whose two researches, trains, upgrades and abilities all name 0,0 (`h006`, first of its game, three
  dead) shows them in the order above: both researches, both trains, the three Heroes, both upgrades, both abilities.
  Set Rally Point goes to the last cell, and during a training to none.
- The same lists reversed (`h007`) look exactly like `h006` when `h006` stood first. `h006` takes the reversed order
  when an `h007` was made before it, also one that nobody selected.
- An Altar with dead Heroes moves its own train buttons out of their cells, the Blood Mage's from 0,1 to 2,1.
- A Tavern with six dead Heroes shows slots 0 to 3 on its top row. The eight Heroes it sells hold the other rows, and
  slots 4 and 5 are not shown.
- Two custom Footman types with the same two abilities in opposite order show them in the first type's order.
- With `ARal` listed before the abilities (`h008`) Set Rally Point keeps 3,1. Not listed (`h009`) it comes after them
  at 0,2. Each type was the first of its own game.
- A building shows the icon of every passive it lists: the auras `ACav`, `ACba`, `ACah`, `ACat`, `ACua`, `ACvp`, `ACac`,
  `Aakb` (`h00A`) and `AOae`, and `ACbh`, `ACce`, `ACes`, `ACpv`, `ACct` (`h00B`). Ours left off the auras and the first
  three (`G_IsPassiveEffectAbility`, `hud_unit.c`).

## Undead town halls

Halls of the Dead (`unp1`) and Black Citadel (`unp2`) keep their automatic weapons. Their cards leave manual
Stop and Attack off. With the upper-right cell free, Research Backpack (`Rupm`) keeps its authored position
at 3,0 and its Tomb of Relics requirement. Necropolis already follows that card layout. Armed towers retain
their manual weapon commands.

## Measurements

Measured 2026-12-13 with `tools/oww.py retail` on an Altar of Kings whose `Trains` list names Paladin copies, each
with its own icon (`maptool -objects ... -new Hpal -obj H000.uico=... -obj H000.ubpx=1 -obj H000.ubpy=1 -obj
halt.utra=H000,...`). Set Rally Point holds 3,1 and is placed before the Trains list. That fits the
[card order](#card-order) of a match, where a Town Hall was made before the Altar.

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

A shop's `Sellitems`/`Makeitems` and `Sellunits` buttons take their own `Buttonpos` in **one pass in list order**
(`G_GetShopButtons`, `units/g_stock.c`), with omitted `Buttonpos` treated as `0,0`:

- **Items** (`Sellitems` and `Makeitems`), in list order. An item whose data names no `Buttonpos` (`ItemFunc.txt`'s
  `pinv`, `spro`, `bspd`) sits at `0,0`. Map `war3map.w3t` `ubpx`/`ubpy` edits (including single-axis and explicit `0`
  overrides) compose over the base item's `Buttonpos` (`G_MapItemText`, `units/g_item_map.c`).
- **Units** (`Sellunits`), in list order on both Mercenary Camps and Taverns, for Heroes and non-Heroes alike. A unit
  whose data names no `Buttonpos` (`nrat`, `nmrl`, `nrog`, `nass`) sits at `0,0`. Map `war3map.w3u` `ubpx`/`ubpy`
  edits apply per axis (`AddMapUnitProfileOverride`, `core/g_metadata.c`).
- **Select Hero / Select Unit** (`Anei`) and a Tavern's dead Heroes (**Awaken**, `s_awaken.c`, each at the cell of
  [its slot](#a-dead-heros-cell)) resolve through `G_ResolveCommandButtonCollisions` alongside merchandise, so
  `Anei` shifts (for example `3,2` to `2,2`) instead of disappearing when merchandise occupies `3,2`.

The card rule above (`CommandCard_Place`) then moves each clashing button in list order. The stock slots
(`SetAllItemTypeSlots`, `SetAllUnitTypeSlots`, 11 after `InitBlizzard`) do not shorten the authored lists: they bound
only the stock added at run time ([neutral shops](neutral-shops.md#jass-stock-overrides)).

Measured 2026-12-14 (`tools/parity/probes/shop-button-positions.j` on Lost Temple) and 2026-12-18 (`#2815`, custom
Mercenary Camps, Taverns, Goblin Merchants, Arcane Vaults, Barracks, Town Halls, Footmen, and Peasants via
`maptool -objects` and `oww retail`). Cells count row by row from `0,0` (0 to 11):

| Shop / producer and list (`Buttonpos` cell) | 1.29.2 card |
|---|---|
| Tavern, its 8 Heroes in reverse order (no clashes) | each at its cell |
| Tavern, 12 Heroes: Hpal 10, Hamg 8, Hmkg 9, Hblm 4, Obla 8, Ofar 9, Otch 10, Oshd 4, Udea 8, Ulic 10, Udre 9, Ucrl 4 | 10, 8, 9, 4, then 11, 7, 6, 5, 3, 2, 1, 0 |
| Independent shop: Hpal 10, Otch 10, Nalc 11 (and reversed Otch 10, Hpal 10, Nalc 11) | 10, 11, 9 (one-pass: second takes 3,2, Nalc backs to 1,2) |
| Mercenary Camp or Tavern: `nrat` -, `nmrl` -, `nrog` -, `nass` -, `nhar` 1, `nkog` 2 | 0, 1, 2, 3, 4, 5 (omitted creeps hold row 0; `nhar` stays at `0,1`) |
| Mercenary Camp: `nhar` 1, `nrat` -, `nmrl` - | 1, 0, 2 (`nhar` keeps `1,0`, `nrat` takes `0,0`, `nmrl` takes `2,0`) |
| Goblin Merchant: `pinv` -, `spro` -, `shea` 9, `pnvl` 10, `stel` 7, `cnob` 0, `prvt` 1, `tret` 8, `dust` 3, `bspd` -, `stwp` 6, `phea` 4 | 0, 1, 9, 10, 7, 2, 3, 8, 4, 5, 6, 11 |
| Goblin Merchant `w3t` single-axis/zero: `shea`+`ubpx=3`, `pnvl`+`ubpy=0`, `pinv`+`1,1`, `spro`+`ubpy=2`, `stel`+`0,0`, `shea` | 11, 2, 5, 8, 0, 9; `Anei` shifts from 11 (`3,2`) to 10 (`2,2`) |
| Arcane Vault `Makeitems`: `cnob` 0, `stel`+`0,0`, `prvt` 1 | 0, 1, 2 (one-pass) |
| Mercenary Camp `w3u` single-axis/zero: `Ntin`+`ubpx=0`, `Nalc`+`ubpy=0`, `nhar`+`ubpx=0`, `Nbst`+`0,0`, `nrat`+`ubpx=2`, `nmrl`+`ubpy=1` | 8 (`0,2`), 3 (`3,0`), 0 (`0,0`), 1 (`1,0`), 2 (`2,0`), 4 (`0,1`) |
| Barracks `Trains`: `nrat` -, `nmrl` -, `nhar` 1, `Hpal` 10, `Otch` 10, `Nalc` 11 (and `ngno` 0, `nfrl` 0, `nhar` 1, `nkog` 2) | 0, 1, 2, 10, 11, 9 (and 0, 1, 2, 3) — one-pass |
| Town Hall `Upgrade`/`Researches` (`w3q`), Peasant `Builds`, Footman `uabi` (`w3a` single-axis `abpx`/`abpy`) | all one-pass; single-axis `gbpx`/`gbpy` and `abpx`/`abpy` keep the unedited stock coordinate |
| The 12 Heroes and 12 items again after `SetAllUnitTypeSlots(4)` and `SetAllItemTypeSlots(4)` | unchanged |

Note on the earlier 2026-12-14 `shop-button-positions.j` run: on a map with multiple neutral shops selling overlapping
unit types, retail 1.29.2 iterates previously registered unit types in first-registered order across shops (so
`shop[0]` registering `Nalc` before `shop[1]` registered `Hpal` and `Otch` caused `shop[3]` to place `Nalc` before
`Hpal`/`Otch`, giving `10, 9, 11`). On an independent shop, `Sellunits` is strictly one-pass in list order, which also
eliminates the Tower Wars Summoning Shrine bug (`#2815`) where `nhar` (`1,0`) jumped ahead of earlier creeps that omit
`Buttonpos`.

## The lit button

In 1.29.2 the green frame lies round the button of what the unit does now, and round no other. Measured 5 s after each
order with `tools/parity/probes/input-lit-buttons.j`:

| The unit | Framed |
|---|---|
| Stands and can move | Stop |
| Walks by `move` or `smart`, patrols, attack-moves | Move, Patrol, Attack |
| Fights a creep without an order (current order 0) | Attack |
| Holds its position (current order 0) | Hold Position |
| Hides (current order 0) | Hide |
| Archmage on the way to a Blizzard, or channelling it | Blizzard |
| Peasant that builds a Farm (current order `repair`) | Repair |
| Peasant on the way to a Gold Mine and inside it (current order `harvest`, `input-mine-select.j`) | Gather |
| Faerie Dragon with Mana Flare, its order still `manaflareon` | Mana Flare, while Stop is dark and plain |
| The same after a `stop`, the flare still on | Stop, dark as it is |
| Meat Wagon on the way to a corpse and in the cast (`loadcorpseinstant`, `input-corpse-buttons.j`, #3277) | Get Corpse |
| Blademaster in Bladestorm without another order (`input-own-buff.j`, #3343) | Stop; Bladestorm's button is [gone](#a-spell-that-is-still-on) |

What is only switched on has no frame. It shows its `Un` art, plain:

- a form's way back: Unburrow, Night Elf Form from Storm Crow, the Tinker's Robo-Goblin button, a rooted Ancient's
  Uproot, the Militia's Back to Work
- a switch: Defend, Mana Shield, Immolation
- an autocast: Heal, Repair and Phase Shift have the moving yellow border alone

A unit without Move on its card has Stop plain, though it cancels an attack there: the Guard, Cannon and Arcane Tower, the
Watch Tower, Spirit and Nerubian Tower, a rooted Ancient Protector and an Orc Burrow (`tools/parity/probes/input-cards.j`,
types `hgtw`, `hctw`, `hatw`, `owtw`, `uzg1`, `uzg2`, `etrp`, and `input-hold-panel.j`,
[#3307](https://github.com/saschb2b/open-work-work/issues/3307)).

While Mana Flare is on, the rest of the card is dark, a passive's picture (Spell Immunity) included.

Ours framed whatever was switched on, and Move or Stop for the Archmage
([#3310](https://github.com/saschb2b/open-work-work/issues/3310)). `G_LightCommandButton`
(`games/warcraft-3/game/hud/card_lit.c`) now sets `engaged` by the unit's current order, and `toggled` keeps the `Un` art
apart from it. Move, Attack, Patrol and Repair run by moves of their own, which name their ability in
`entityState_t.ability`. The client frames those itself ([how](building-construction/command-button-highlight.md)). A gold
trip runs by moves of the mine's ability, so Gather gets its frame from the order `harvest`. Get Corpse has two orders,
and only `loadcorpse` is its own by id, so `S_UnitOrderedSpell` asks by the order's name too; Move was framed before. A new
order and an order's end redraw the card. The tests are `wc3_lit_action.*`,
`wc3_shadowmeld.hide_takes_the_green_frame_from_stop` and `client_layout.command_glow_requires_the_current_action`.

Not measured: two abilities of one unit that share an order, and an item that is walked to its target. Ours frames the
ability asked first, and Move.

### Several units

With several units selected the card belongs to
[the active one](selection-and-control.md#which-unit-is-active-as-the-selection-changes) and frames what any unit of its
type does. Two Footmen of which one holds have Stop and Hold Position framed (`tools/parity/probes/input-ally-panel.j`,
stage 25). Two Peasants of which one is inside a mine have Gather and Stop (`input-mine-select.j`, stage 2).

Ours asked the active unit alone ([#3330](https://github.com/saschb2b/open-work-work/issues/3330)), and the client framed
Move or Attack by the first selected unit it knows, whatever its type. `G_LightGroupButtons` now says it all for more than
one selected unit, and a unit's change from one ability's move to another's redraws the card (`unit_setmove`). Tests:
`wc3_active_group.*`.

### The look of the frame

The frame is the skin's `CommandButtonActiveHighlight` (`war3skins.txt`, in ROC and TFT the same
`UI\Widgets\Console\Human\CommandButton\human-activebutton.blp` for every race): 64×64, a green rim that is black in the
middle and opaque throughout. 1.29.2 adds it, once and without a pulse, over the whole icon. Taking the Stop and the Move
button lit and plain from two captures at 1024×768, plain plus texture gives the lit button to 1.7 and 1.4 of 255 levels
on average ([#3316](https://github.com/saschb2b/open-work-work/issues/3316)). So the icon's own white border shines
through. On a darkened button the frame keeps its full light. A cooldown's sweep darkens both to 0.4 (Mana Flare, stage 14
of the probe).

`UI_WriteCommandButtonFrame` names the picture in the button's second image (`uiFrame_t.tex.index2`), and the client adds
it while the button is lit (`SCR_DrawCommandButtonArt`), on the card and in the gamepad's radial menu. A map's
`war3mapSkin.txt` can replace it, and a skin without the key has no frame. Before, an effect of the button's shader drew a
flat, pale green that covered the border. Tests: `wc3_lit_button_frame.*` and
`client_layout.command_glow_requires_the_current_action`.

## A spell that is still on

1.29.2 refuses some spells while the caster's last cast of them is still on, whatever their cooldown says, and darkens
the button for as long. A cooldown that runs meanwhile sweeps over the dark button. Measured 5 s after each cast, with the
cooldown reset at 2 s and the same order given again at 7 s (`tools/parity/probes/input-own-buff.j`):

| Spell | Button while it is on | The order again |
|---|---|---|
| Wind Walk (`AOwk`, `ANwk`) | dark | refused |
| Divine Shield (`AHds`, `ACds`) | dark | refused |
| Avatar (`AHav`, Garithos's `ANav`) | dark | refused |
| Chemical Rage (`ANcr`) | dark | refused |
| Berserk, Roar, Mirror Image, Metamorphosis, Locust Swarm | bright | taken |
| Bladestorm (`AOww`) | none | not measured |

Bladestorm's button leaves the card for as long as the Blademaster whirls (`G_HideRunningSpells`, #3343); ours kept it,
bright. Not measured: whether it goes at the first moment, and the sweep on it when it is back.

What holds the spell is the ability that cast it, and it holds until the effect is gone
(`tools/parity/probes/own-buff-recast.j`):

| Case | 1.29.2 |
|---|---|
| The buff ends by a script, an attack out of Wind Walk, or death | free at once |
| `BHds` is taken away by a script | the Paladin can be hurt at once |
| Chemical Rage runs out | refused 0.3 s after `BNcr` ended, taken at 0.7 s, once the Alchemist has turned back |
| A Potion of Divinity's shield is on | the Paladin's own Divine Shield is bright and taken |
| His own shield is on, then the potion renews `BHds` | his own stays refused past its 15 s, until `BHds` is gone |
| The potion has charges left and its shield is on | the potion is refused |
| `AHds` and `ACds` on one unit, both cast | both refused |
| `AOwk`'s Wind Walk is on, then `ANwk` is cast | `ANwk` takes its place and `AOwk` is free |

Ours kept the buttons bright and refused only Wind Walk, Avatar and Chemical Rage
([#3315](https://github.com/saschb2b/open-work-work/issues/3315)). A second Divine Shield in the first one left the unit
invulnerable for good. The ability now answers `A_SPELL_RUNNING`, which its `A_VALIDATE` asks too, and
`G_DarkenRunningSpells` (`games/warcraft-3/game/hud/card_lit.c`) disables the button of whatever answers yes. Its start and
its end redraw the card. A Divine Shield's thinker holds the ability in `class_id` and the buff in `damage`, and ends with
that buff. Garithos's Avatar did nothing in ours; it is `CAbilityAvatar` like the Mountain King's, with its 500 life. The
tests are `wc3_spell_running.*`.

Not measured: the inventory icon of an item that is held this way (ours stays bright), and a script that takes `BNcr`
away. 1.29.2 has the Alchemist back in his own form 0.7 s later, ours leaves him in the rage's.

A net and Entangling Roots darken a worker's buttons, every form and, the roots, Attack:
[units held where they are](bound-units.md#the-command-card).

## The button of a form

A unit in its other form keeps the ability's button in 1.29.2. Measured with
`tools/parity/probes/input-form-buttons.j`, both for a unit that was ordered into the form and for one made in it:

| The form | Its button | A click orders |
|---|---|---|
| Bear | Night Elf Form (`Unart`, `Untip`) | `unbearform` |
| Stone Form Gargoyle | Gargoyle Form | `unstoneform` |
| Storm Crow, Medivh's too | Night Elf Form, Human Form | `unravenform` |
| Spirit Walker in the flesh | Ethereal Form | `uncorporealform`, as both forms hold `Acpf` |
| Ethereal Spirit Walker | Corporeal Form | `corporealform` |
| Demon Hunter's demon form | the same button, cooling down | nothing: "Spell is not ready yet." |
| Alchemist in Chemical Rage | the same button, cooling down | nothing |
| Destroyer | none, though its row names `Aave` | |

The click orders every selected unit of the lead's type, each with its own event and its own mana. When none can, the
player reads why: "Not enough mana." for a bear and a crow, "Spell is not ready yet." for a Gargoyle that has just left
its stone form. The way back costs its mana (25 and 50) and its icon turns blue without it, while a switch that is on
(Immolation) goes off for nothing. The Tinker's Robo-Goblin is not measured.

Ours hid the button of every form of Metamorphosis' procedure, so a player's bear could not turn back
([#3313](https://github.com/saschb2b/open-work-work/issues/3313)). `G_OneWayFormTaken`
(`games/warcraft-3/game/hud/hud_unit.c`) now hides Destroyer Form alone. `S_FormCommand`
(`games/warcraft-3/game/skills/s_order_spells.c`) is the click of all these forms but Metamorphosis and Chemical Rage,
and of a statue's Destroyer Form, which turns every selected statue
([#3323](https://github.com/saschb2b/open-work-work/issues/3323)). The
tests are `wc3_form_buttons.*` and `wc3_spell_end_moments.a_forms_button_gives_its_order`. A demon form shows the skills
the Demon Hunter learned and no other ([its skills](unit-stat-modifiers.md#a-hero-keeps-its-skills-in-its-form)).

## Naval transports

An empty Orc Transport Ship (`obot`) shows Load (`Slo3`) at 0,2. Its naval Unload command (`Sdro`) appears at
1,2 as soon as the first passenger boards and disappears when the last one leaves. At ten passengers
Load disappears until a seat opens, [as on every holder](hold-panel.md#buttons-on-the-card). Boarding and unloading
invalidate the card without a new selection.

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

The panel of a loaded ship is that of [every hold](hold-panel.md). The empty ship uses `MechanicalClass` from
`Units/UnitGlobalStrings.txt`.

## Not covered

- The shop unit's own buttons are spread among themselves before they are added after the merchandise
  (`Get_Commands_f`, `hud_infopanel.c`), so a shop button and a unit button can still share a cell.
- Cross-shop shared unit-type registration order (where retail 1.29.2 iterates unit types previously sold by an
  earlier neutral shop before newly seen types) and duplicate `Buttonpos` lines inside one INI section (`[nogm]` in
  `Units/NeutralUnitFunc.txt` lists `Buttonpos=3,0` before `Buttonpos=0,0`; retail places `nogm` at `3,0` on `nmer`).
  The first is the [card order](#card-order) applied to shops, which `G_GetShopButtons` does not use yet.
- 1.29.2 finds no customer in a Tavern's first moments and keeps Awaken dark that long. Ours lights it at once.
- 1.29.2 darkens a Bash icon (`ACbh`) while its building works. Ours stays bright.
- Where a learned Hero skill or an ability added by a script joins the card order is not measured.
- Heroes that die together take their slots a server tick (0.1 s) apart at best. Those whose death times end in the
  same tick stand in entity order: the Far Seer before the Tauren Chieftain, the other way round in 1.29.2.

## Tests

`games/warcraft-3/game/tests/t_card_order.c` (`wc3_card_order.*`): the card order and the revive slots, with the cards
of the table above. `games/warcraft-3/game/tests/t_button_collisions.c` (`wc3_button_collisions.*`): the three Altar
layouts above and a Peasant whose map moves Repair onto Gather's cell. `games/warcraft-3/game/tests/t_shop_button_positions.c`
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

# Units and items

Part of the [map editor](../editor.md), milestone [M3: placement (begun)](placement.md).

The Layer menu's Units (`WESTRING_MENU_UNITS`, U) shows World Editor's Unit palette (`WESTRING_PALETTE_UNITS`) in the
palette window's place. It carries the units, buildings, heroes, items and the start location of the edition's tables,
and a click on the map places the chosen one for the chosen player with World Editor 1.29.2's defaults.

![The Unit palette over Twisted Meadows in a German install: Player 1 (Red), Human and Melee, the human units and buildings under their headings as icons; ten units, buildings and a hero just placed show as orange markers in the middle](../images/editor-m3-units.jpg)

The picture is a hidden-window run on `(4)TwistedMeadows.w3x` with a local patch (not committed) that opens the Unit
palette and places a Barracks, two Farms, a Paladin, three Footmen, a Knight and two Peasants for Player 1 through
`Ed_UnitPlaceAt`, and Player 1's start location, which moves the map's own (10 units more in the status bar).

- **The palette** is laid out from `UI\WorldEditLayout.txt`'s `[UnitItemPalette]`: the player menu over the whole
  width, the race menu (`RaceMenu`'s size) and beside it Melee or Campaign (`CampaignMenu`, `WESTRING_MELEE`,
  `WESTRING_CAMPAIGN`), and for the items the level and class menus (`LevelMenu`, `ClassMenu`) under them,
  `MenuRowH` apart with `MenuDivW` between; then the list, the chosen race's objects as `ButtonSize_Medium` icons under
  the headings `WESTRING_UNITS`, `WESTRING_UTYPE_BUILDINGS`, `WESTRING_UTYPE_HEROES` and `WESTRING_UTYPE_SPECIAL`,
  `ED_UNIT_ROWS` (9) lines high, each icon's tooltip its name. **TODO:** the palette is a dialog resource of World
  Editor's own: the player menu's width, the list's height, the empty row the item menus take for the units, the
  races' and headings' order are not in its data and not compared; `LocaleMenu` (the neutrals by tileset) is not
  built, so every neutral is listed. 1.29.2 gives `CampaignMenu` 75 by 20 pixels (both editions), and in Nuklear's
  font the German "Nahkampf" is cut to "Nahkamp".
- **The players** are the open map's `war3map.w3i` players in the file's order, named `WESTRING_PLAYER_00` on by player
  number (a key the strings lack shows the key, logged), then Neutral Hostile (`WESTRING_PLAYER_NA`) and Neutral Passive
  (`WESTRING_PLAYER_NP`), whose numbers `W3_NeutralSlot` gives: 24 and 27 when `war3map.w3i` is format 28 or later,
  was saved by World Editor 1.29 (editor version 6060 on) or numbers a player 12 or higher, else 12 and 15, as the
  1.29.2 maps hold them.
- **The races** (`WESTRING_RACE_HUMAN`, `_ORC`, `_UNDEAD`, `_NIGHTELF`, `WESTRING_NEUTRAL_HOSTILE`, `_PASSIVE`,
  `WESTRING_RACE_NEUTRAL_NAGA`, `WESTRING_ITEMS`): a unit is listed under its `UnitData.slk` `race`; any other race
  under Neutral Hostile when `UnitUI.slk`'s `hostilePal` is 1, else Neutral Passive. **TODO:** creeps, critters,
  commoners, demons and other are not told apart further; World Editor's rule is not compared.
- **The objects.** Every row of `Units\UnitData.slk`, with `UnitUI.slk`'s and `UnitBalance.slk`'s columns joined by
  id: listed when `inEditor` is 1 and `hiddenInEditor` 0; under Campaign when `campaign` is 1, else Melee; a building
  (`isbldg`), a hero (an id beginning with a capital) or `special` go under their heading. Every row of
  `ItemData.slk`, filtered by `Level` (`WESTRING_ANYLEVEL`, then `WESTRING_LEVEL` 0 to the highest) and `class`
  (`WESTRING_ITEMCLASS_ANY`, `_PERMANENT`, `_CHARGED`, `_POWERUP`, `_ARTIFACT`, `_PURCHASABLE`, `_CAMPAIGN`,
  `_MISCELLANEOUS`; a class none names is logged and found only under any class). Names, suffixes and icons are the
  profile files' `Name`, `EditorSuffix` and `Art` (its first image), read as one text: `Units\*UnitFunc.txt`,
  `*UnitStrings.txt`, `ItemFunc.txt`, `ItemStrings.txt`; a `WESTRING_` value is resolved, quotes are taken off, a
  missing `Name` shows the id and both gaps are logged, on one line for each table and kind with the ids
  (`Ed_ProfileGaps`: "the profile files give 100 abilities no Art: Aalr Aatk ..."; a line for each of 1.29.2's
  100 abilities without `Art` buried the start-up log's other gaps). `version` 1 rows (The Frozen Throne's) are listed only where
  `war3mapUnits.doo` is subversion 11. The list is sorted by name ignoring ASCII case. **TODO:** World Editor's
  order is its list control's, and the player and race it opens on are not compared. The start location
  (`sloc`, `WESTRING_STARTLOCATION`, `[WorldEditArt] StartLocationIcon`) is under Special for every player race while
  a player of the map is chosen.
- **Placing.** A click on an icon chooses it (again, or Escape, puts it down); while one is chosen a left press on the
  map places it and an outline shows where. The chosen object stays chosen across the menus while their new choice
  still lists it: another player keeps the unit, so the next click places it for that player; another race, an item
  filter that hides it, or a neutral for the start location puts it down (`Ed_UnitPalette`;
  `editor.the_unit_palettes_owner_menu_keeps_the_chosen_object`, `test_editor_owner.c`). Until 2026-12-06 the owner
  menu put it down, and the next clicks on the map placed nothing and said nothing. **TODO:** from memory of World
  Editor, not measured in 1.29.2. A placement is one edit (`WESTRING_UNDO_ADD_UNIT`) at the end of
  `war3mapUnits.doo`, with the creation number after the highest the file holds; a placed object shows as its
  model ([models in the viewport](models.md)) and selects, drags and deletes as M1's. An item always belongs to Neutral Passive. A start location belongs to a player
  only: with a neutral chosen the palette hides it and a click places nothing; for a player who already has one, the
  click moves it there (one move edit). Placing or moving a start location takes the player's `war3map.w3i` start
  along, and undo puts it back: 1,059 of the 1,065 start locations of the 1.29.2 maps stand at their player's start.
  **TODO:** whether World Editor moves the first start location or refuses a second is not compared; deleting a start
  location leaves the player's start where it was.
- **The defaults** (`W3_NewUnit`):
  - variation 0, scale 1 on every axis, skin the id;
  - facing: buildings, items and start locations `Units\MiscData.txt`'s `BuildingAngle` (270 degrees in 1.29.2),
    units and heroes a random angle from 0 to 2 pi;
  - position: a building puts its `UnitData.slk` `pathTex`'s lower-left corner on the 64-unit grid, as a doodad does; a
    start location the same with `UI\WorldEditData.txt`'s `StartLocPathingTexture`; units, heroes and items stay
    where they are clicked. `StartLocPathingTexture` names `PathTextures\16x16Simple.blp`, which no 1.29.2 archive
    holds; its `.tga` is read, as retail reads every `.blp` pathing texture (`W3_PathTextureTga` in
    `games/warcraft-3/common/asset_names.h`); it puts 1,030 of the 1,031 start locations on the grid;
  - z: the ground between the cell's four vertices;
  - flags 2; life and mana -1 (the unit's own); gold 12,500; acquire range -1 (Normal), -2 (Camp) for a Neutral
    Hostile unit; level 1 with no hero attributes; no item table (-1 in subversion 11) or item sets; nothing carried
    and no abilities changed; random 0 with level word 1; custom colour and waygate -1;
  - an item and a start location: gold, acquire range and level 0; an item also life and mana 0.
  **TODO**, not settled by the maps: of the 21,485 Neutral Hostile units 12,764 are Camp and 8,721 Normal, camp by
  camp, so which a new one takes is open (Camp, the more); maps saved by World Editor 1.29 (version 6060) give a start
  location life and mana -1 (86 in 16 maps), older ones 0 (869 in 154 maps, and -1 in 76 of 14); the creation number
  counts on from the highest, as for doodads.
- **Pathing.** A unit or building placed stamps nothing into `war3map.wpm`, and the editor rebuilds no cell for it:
  World Editor 1.29.2 does not either. The 81 maps whose pathing [rebuilds](pathing.md) identical from the terrain and
  doodads alone hold 1,351 neutral buildings (gold mines, shops, taverns) and every player's start location; their
  footprints block in the game, which places them. So "footprints block pathing as in the game" holds without
  stamping them.
- **How close.** `maptool -units` over the 187 maps below the install's `Maps` folder (`.w3m` with `War3.mpq`'s
  tables, `.w3x` with `War3x.mpq`'s over them): 30,516 placements, 1,562 of ids no table lists, 6 owned by no player of the map and 6 start locations away from their player's
  start. Of the 28,954 the tables list, 9,004 (31.10%) keep every rule:

  | Kind | Kept | Placed |
  |---|---|---|
  | unit | 7,781 (32.91%) | 23,644 |
  | building | 1,137 (27.20%) | 4,180 |
  | start location | 55 (5.16%) | 1,065 |
  | hero | 8 (19.05%) | 42 |
  | item | 23 (100%) | 23 |

  What breaks a rule is what a maker set afterwards in the properties dialog, or the older editors' start locations:

  | Rule | Placements | Maps |
  |---|---|---|
  | acquire range | 9,001 | 177 |
  | item drops | 7,408 | 173 |
  | life and mana | 4,414 | 169 |
  | random | 3,232 | 50 |
  | gold | 3,028 | 141 |
  | z | 2,162 | 176 |
  | inventory | 386 | 40 |
  | facing | 249 | 43 |
  | variation | 243 | 54 |
  | level | 90 | 16 |
  | colour, waygate | 84 | 15 |
  | grid | 17 | 9 |
  | flags | 4 | 1 |
  | scale | 0 | 0 |

```bash
build/bin/maptool -units "Maps/(4)LostTemple.w3m" -data War3.mpq -v                 # counts per kind and rule
build/bin/maptool -units "Maps/FrozenThrone/(4)TwistedMeadows.w3x" -data War3.mpq -data War3x.mpq
```

- **Checks.** `editor.unit_palette_follows_the_edition_and_map`, `editor.a_unit_placement_takes_world_editors_defaults`,
  `editor.new_unit_placements_keep_every_rule` and `editor.places_units_by_mouse_from_the_palette` in
  `make test-commands` (`test_editor_units.c`), on `Pathing.w3m` and `Pathing.w3x`. Each edition's fixture tables
  (`resources-src/EditorData/War3/Units`, `War3x/Units`, their strings in `War3Local` and `War3xLocal`) hold only rows
  no retail table has: `hXft` (a unit), `hXbl` (a building with `XOdd.tga` and an `EditorSuffix`), `HXhe` (a hero with
  a quoted name), `hXsp` (special), `hXca` (campaign), `oXgr` (orc), `nXcr` (a creep, `hostilePal` 1), `nXcp` (a
  critter without `Art`, logged), `nXhd` (hidden) and `nXne` (not in the editor); the items `iXpm` (Permanent, level
  2), `iXch` (Charged, level 0) and `iXod` (class Oddity, logged); The Frozen Throne's `nXng` (naga), `hXtf` and
  `iXtf` (PowerUp, level 3). `BuildingAngle` is 270 in Reign of Chaos's `MiscData.txt` and 180 in The Frozen
  Throne's, the start location's texture `XLoc.tga`, and the two editions' `[UnitItemPalette]` sizes differ. Covered:
  the lists by race, melee, level and class in each edition (TFT rows only in a subversion 11 map), the owners (the
  map's players, a name the strings lack, the neutrals at 12 and 15 or 24 and 27); each kind placed with its defaults
  on the grid and the ground, the neutral's Camp range, the item's owner, the creation numbers, undo and redo, the
  saved `war3mapUnits.doo` and the map unchanged after undoing all; a start location moving the player's own and its
  `war3map.w3i` start, and refused for a neutral; every listed object placed 64 times keeping every rule, and each
  rule broken by the change the maps' makers made; by mouse in both editions the Layer menu, the palette's texts and
  icons, a building chosen by its icon, its outline on the grid, a click placing it, the Edit menu's undo, Escape,
  the redone building selected, dragged and deleted; Neutral Hostile without the start location, its creep placed
  Camp; the item menus filtering by class; player 2's start location placed by mouse with its `war3map.w3i` start.

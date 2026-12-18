# Abilities and Buffs/Effects

Part of the [map editor](../editor.md): two tabs of the [Object Editor](object-editor.md), milestone
[M4: map properties and object data (begun)](map-properties.md).

The Abilities tab (`WESTRING_OE_TYPECAT_ABIL`, roots `WESTRING_AE_STANDARDABILS` and `WESTRING_AE_CUSTOMABILS`, the
dialogs' and menu's `WESTRING_AE_*` and `WESTRING_MENU_OE_ABIL_*`) edits `war3map.w3a`; the Buffs/Effects tab
(`WESTRING_OE_TYPECAT_BUFF`, `WESTRING_FE_*`, `WESTRING_MENU_OE_BUFF_*`) edits `war3map.w3h`. Their kind rows in
`w3_obj_kinds` (`games/warcraft-3/common/w3_objects.c`) name what differs from the other tabs; the tree, list,
dialogs, edits and undo are the Object Editor's own code, and the per-level rows are the
[Upgrades tab's](upgrades.md).

| What | Where it comes from |
|---|---|
| Standard abilities | the rows of `Units\AbilityData.slk` (`alias`) with `useInEditor` 1 (21 of 1.29.2's rows have 0 and are not listed); a row with `version` 1 is The Frozen Throne's. Standard buffs and effects: `Units\AbilityBuffData.slk`, the same columns |
| The tree | each object under its `race`, named by that field's type (`unitRace` in `UI\UnitEditorData.txt`), and below it under the table's `sort` column: `unit` (`WESTRING_UNITS`), `hero` (`WESTRING_UTYPE_HEROES`) or `item` (`WESTRING_AE_ITEMS`, a buff's `WESTRING_FE_ITEMS`). **TODO:** World Editor's tree is its code's; these nodes, their order and their strings are not compared with it running, and an ability whose race the map changes stays under the table's |
| A name | an ability's `Name` and `EditorSuffix`; a buff's `EditorName` (`fnam`), or without one its `Bufftip` (`ftip`). 20 of 1.29.2's abilities have no name and show their id (logged) |
| Fields | `Units\AbilityMetaData.slk` (750 rows in 1.29.2) and `Units\AbilityBuffMetaData.slk` (27), with `Profile` the races' `*AbilityFunc.txt` and `*AbilityStrings.txt` (`Human`, `Orc`, `Undead`, `NightElf`, `Neutral`, `Campaign`, `Common`, `Item`) |
| Whose field | 68 rows are every ability's, picked by `useUnit`, `useHero` and `useItem` (the ability's `hero` and `item` columns; a custom one's are its base's), one of them not for the abilities `notSpecific` lists (`acas`). The other 682 name in `useSpecific` the abilities they belong to: a field shows when the list has the ability's base, or the base's `code` (an alias row has the fields of the ability it is an alias of). In the 43 retail `w3a` files 35,632 modifications of such fields match by alias and 2,452 by code |
| Data A to Data I | a row with `data` 1 to 9 reads the columns `DataA1` ... `DataI4`: `field` (`Data`), the letter, the level. What Data A means is the ability's own row (`Hhb1`, "Amount Healed/Damaged"). The modification's data pointer is that `data` number, 0 for every other field |
| A value per level | `repeat` above 0: a table field (`Cast1` ... `Cast4`, `repeat` 4) or a `Profile` list (`Tip`, `Ubertip`, `repeat` 3). The list shows it once for each level, 1 to the ability's own `alev` (1 to 100), named `WESTRING_AEVAL_LVL` ("Level %d") before its label. A level past the table's four columns shows the fourth, a level past a `Profile` list's end its last element. **TODO:** World Editor fills a new level with a value it derives; the tab shows the last column's until the level is edited |
| No number | a cell `-` (or empty) of a number field shows as 0 |
| A buff | no levels and no data pointers: `war3map.w3h` is the plain layout, as `w3u` |

- **The window** opens as wide as its seven tabs need: `[ObjectEditor]`'s `Dlg` is narrower than they are in a row.
- **`war3map.w3a`** as the 43 maps of a 1.29.2 install that have one hold it (216,228 modifications; 4,213 changed
  standard and 5,052 custom abilities, 4,925 of them with World Editor's ids, `A` and three characters): always the
  extended layout; a leveled field's modification has its level, 1 on, any other level 0; the data pointer is the
  field's `data`; a flags type (`channelFlags`, `interactionFlags` ...) is an integer. `maptool -objects` finds 9
  modifications of no field (`Cah1`, `Cah2`, `Icb2`, `Isb2`, ids 1.29.2's metadata lacks), none stored as another
  type and 6 at a level their field does not have (a leveled field at level 0); 41 custom abilities are of a base
  no table lists. **`war3map.w3h`** in 30 maps: 3,721 modifications of 252 changed standard and 667 custom buffs
  (637 with World Editor's ids, `B` and three characters), all on a field, in its type.
- **The game** plays what the tab writes (`G_SetMapAbilityOverrides`, `games/warcraft-3/game/core/g_metadata.c`): a
  custom ability has its base's mechanics, `alev` levels, and at each level the map's Data fields (by data pointer),
  mana cost, cooldown, buffs (`abuf`), effects (`aeff`), dependency flag (`achd`), race (`arac`), and the like; a level
  or field the map leaves alone starts from its stock base (matching retail 1.29.2, `#2825`). A map's buffs and effects
  (`war3map.w3h`, both `B...` and `X...`) are read by `units/g_buff_map.c`. The ability's profile fields (name, tips,
  icons, hotkeys, button positions, art, orders) are `G_MapAbilityText`'s (`games/warcraft-3/game/units/g_ability_map.c`), which `FindConfigValue` asks before the
  profile files: a field the map sets is the map's (a `TRIGSTR_` through `war3map.wts`), a tip for each level makes
  the key's comma list with the base's element at a level the map leaves alone, `abpx`/`abpy` make `Buttonpos`
  "x,y", and any key of a custom ability the map leaves alone is its base's. Without it a custom ability had no icon
  and its command button was left out (`wc3_ability_map.custom_ability_shows_the_maps_icon_and_texts_over_its_bases`).

```bash
# A custom Holy Light of five levels on a copy of a map (never a map inside the install):
build/bin/maptool -objects copy.w3x -data War3.mpq -data War3x.mpq -data War3xLocal.mpq -new AHhb \
    -obj A000.alev=5 -obj A000.Hhb1:5=777 -obj A000.amcs:5=20 -obj "A000.anam=Wave Heal" -save out.w3x
```

- **Checks.** `editor.abilities_tab_shows_each_abilitys_own_fields_a_leveled_one_per_level`,
  `editor.abilities_tab_makes_a_leveled_custom_ability_and_saves_it_as_world_editor_does` and
  `editor.buffs_tab_lists_buffs_and_effects_and_saves_a_custom_one` (`test_editor_abilities.c`;
  `tools/oww.py test commands 'editor.abilities*'`, `'editor.buffs*'`), in both editions. The fixture data has a
  unit ability of three levels with Data A and Data B fields of its own, a `Tip` one value short and a quoted
  `Ubertip`; a hero ability with a `UnitID` field; an alias of the first by `code`; an item ability that shares a
  Data B field; one `notSpecific` shuts out of `Cast`, with `-` cells; one hidden by `useInEditor`; one marked
  version 1; buffs with an `EditorName`, with only a `Bufftip`, an effect, a hidden one. The pathing maps'
  `war3map.w3a` changes a standard ability at two levels and has a custom one of five levels; The Frozen Throne's
  has a `war3map.w3h`. The first test walks the tree by mouse and compares labels, values, which fields each ability
  has and the nodes above it. The second makes a custom ability from the window's Edit menu, walks the list with
  Down to Levels and sets 6 (the list grows from 34 rows to 58), walks to the fifth level's Data A and sets it,
  with Undo and Redo after each, sets the second level's Data B; every edit undone, a save is the map as read;
  redone, the saved `war3map.w3a` holds exactly the four modifications with their levels and data pointers beside
  the map's own records. The third makes a custom buff of an effect and finds exactly its name in the saved
  `war3map.w3h`, a file Reign of Chaos's map did not have. The 43 retail `w3a` and 30 `w3h` files read and write
  back byte for byte (`maptool -roundtrip` on copies, 2026-12-06). `wc3_ability_map.*` (`make test-wc3-engine`)
  casts a custom Holy Light whose modifications are shaped as the tab writes them and heals and pays what the map
  says, and `process_map_launch.objects_map_plays_its_custom_units` plays a map `maptool -objects` gave such an
  ability through the editor's own write path.
- **Not yet.** A buff or unit list as names (`abuf`, a `UnitID` field show ids); an icon preview; World Editor's
  derived value for a new level; an in-game test of a buff the tab made.

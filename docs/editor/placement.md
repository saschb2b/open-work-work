# M3: placement (begun)

Part of the [map editor](../editor.md).

Placement so far: World Editor's Doodad palette and placing doodads and destructables, its Unit palette and placing
units, buildings, heroes, items and start locations ([below](units-and-items.md)), its Region and Camera palettes
([below](regions-and-cameras.md)), and the properties dialogs of what is placed ([object properties](object-properties.md)).
The menu bar gained
World Editor's Layer menu (`WESTRING_MENU_LAYER`): Terrain (`WESTRING_MENU_TERRAIN`, T) shows the terrain palette,
Doodads (`WESTRING_MENU_DOODADS`, D) the Doodad palette in its place, titled `WESTRING_PALETTE_DOODADS`, Units
(`WESTRING_MENU_UNITS`, U) the Unit palette, Regions (R) and Cameras (C) theirs. **TODO:** T, D, U, R and C are the
letters the strings underline; World
Editor's own keys are in its accelerator table, not in its data.

![The Doodad palette over Twisted Meadows in a German install: the Trees/Destructibles category with its icon in the drop-down, the objects of the map's tileset by name, a destructable's suffix after its name; twelve trees just placed show as markers in rows on the left](../images/editor-m3-doodads.jpg)

The picture is a hidden-window run on `(4)TwistedMeadows.w3x` with a local patch (not committed) that opens the palette
on Trees/Destructibles and places twelve Summer Tree Walls through `Ed_PlaceAt`; the outline at the left is where a
click would place the next one.

| Code | What it holds |
|---|---|
| `games/warcraft-3/common/w3_placing.c`, `w3_placing.h` | The two tables' palette columns (DDX schemas through the pathing tables' reader), which rows a map's palette lists (`W3_PlaceListed`), a new placement with World Editor's defaults (`W3_NewPlacement`), the rules a placement keeps (`W3_PlaceCheck`), the ground under a point (`W3_GroundZ`, shared with the terrain brushes) and the generator (`W3_Rand`) |
| `games/warcraft-3/editor/ed_doodad.c`, `ed_doodad.h` | The palette's state (`edd`): its categories, every object with its name, the map's list, the chosen object; the palette window; a click's placement; the outline under the pointer |
| `ed_we.c` | `Ed_LoadCategories`: `[DoodadCategories]` and `[DestructibleCategories]` in file order; the strings file is `UI\WorldEditStrings.txt` with `UI\WorldEditGameStrings.txt` after it |
| `ed_doc.c` | `Ed_Place`: a record put at the end of its file as one edit (`CMD_PLACE`), undo takes it out again |
| `ed_tileset.c` | `Ed_SetTileset` makes the palette's list again (`Ed_DoodadOpen`) when the tileset changes |
| `ed_ui.c`, `ed_view.c` | The Layer menu; a left press on the map places while an object is chosen |
| `common/stb_slk.h`, `games/warcraft-3/sheet/sheet.c` | `Stb_IniCacheKeys`: a section's keys and values in file order, for sections whose keys are data |
| `tools/maptool.c` | `-doodads`: a map's placements against `W3_PlaceCheck`; `-units`: `war3mapUnits.doo`'s against `W3_UnitCheck` |
| `games/warcraft-3/common/w3_units.c`, `w3_units.h` | [Units and items](units-and-items.md): the unit and item tables' palette columns (`W3_LoadUnitTables`: `UnitData.slk`, `UnitUI.slk`, `UnitBalance.slk`, `ItemData.slk`, `MiscData.txt`'s `BuildingAngle`, the start location's texture), an object's kind and footprint (`W3_UnitSiteOf`), a new placement with World Editor's defaults (`W3_NewUnit`), the rules it keeps (`W3_UnitCheck`), the neutrals' player numbers (`W3_NeutralSlot`) |
| `games/warcraft-3/editor/ed_unit.c`, `ed_unit.h` | The Unit palette's state (`edu`): every unit, item and the start location with its name and icon from the profile files, the map's owners and list, the menus; the palette window; a click's placement; a start location keeping its `war3map.w3i` player start (`Ed_StartApply`, called by `Ed_Apply`) |

- **The categories.** `UI\WorldEditData.txt`'s `[DoodadCategories]`, then `[DestructibleCategories]`, in file order:
  a row `<letter>=WESTRING_KEY,icon` (retail 1.29.2, both editions: `O` Props, `S` Structures, `W` Water, `C` Cliff,
  `E` Environment, `Z` Cinematic; `D` Trees/Destructibles, `P` Pathing Blockers, `B` Bridges/Ramps, icons
  `ReplaceableTextures\WorldEditUI\Doodad-*`). A key that is not one letter is logged and left out; at most
  `ED_MAX_CATEGORIES` (16). The palette shows them as a drop-down with their icons, as World Editor does (its
  `WESTRING_DTYPE_DESTRUCTABLE` is "Trees/Destructibles", the drop-down's entry).
- **The objects.** Every row of `Doodads\Doodads.slk` and `Units\DestructableData.slk` whose `category` is the
  category's letter, in the category's table. Its name is the string its `Name` names; a destructable's
  `EditorSuffix` (`_`: none) follows it ("Dämonentor (diagonal 1)"). The destructables' names are in
  `UI\WorldEditGameStrings.txt`, their suffixes and most doodads' names in `WorldEditStrings.txt`; the editor reads
  both as one file, the game strings after. A row without a `Name` shows its id, logged. The list holds the rows the
  open map's palette offers: `tilesets` `*` or naming the map's tileset letter, and `version` 1 (The Frozen Throne's)
  only in a map whose `war3map.doo` is version 8; the 45 `.w3m` maps of the install hold only version 0 rows. Modify
  Tileset makes the list again for the new letter (and nothing chosen). It is sorted by name ignoring ASCII case.
  **TODO:** World Editor sorts as its list control does; not compared. The list is `ED_OBJECT_ROWS` (18)
  `[StandardLabel]` rows high. **TODO:** the palette is World Editor's own dialog resource, not in its data; its
  arrangement is not compared.
- **Placing.** A click on an object's name chooses it (again, or Escape, puts it down); while one is chosen a left
  press on the map places it, the object stays chosen, and an outline shows under the pointer where the next one
  would go. **TODO:** whether World Editor places again while a held button moves is not compared; a click places
  one. A placement is one edit (`WESTRING_UNDO_ADD_DOODAD`, "Add Doodads"): its record goes at the end of
  `war3map.doo` with the next creation number, and the pathing under its texture is rebuilt
  ([pathing](pathing.md)). Selecting, dragging and deleting placed objects, one or several: [selection](selection.md).
- **The defaults** (`W3_NewPlacement`), drawn from one generator in a fixed order:
  - variation: a random one below `numVar`;
  - facing: `fixedRot` in degrees, or with -1 a random angle from 0 to 2 pi;
  - scale: with `canPlaceRandScale` 1 one scale for all three axes from `minScale` to `maxScale`, else `defScale`.
    **TODO:** `DestructableData.slk` has no `defScale` and every 1.29.2 row has `canPlaceRandScale` 1, so a
    destructable without it takes 1, unmeasured;
  - position: an object with a pathing texture puts the texture's lower-left corner, turned with the object
    (`W3_FootTurns`), on the 64-unit grid from the map's corner; one without stays where it was clicked;
  - z: the ground between the cell's four vertices, bilinear; a doodad whose `floats` is 1 and whose nearest vertex is
    under water lies on the water surface (`Water.slk` `<tileset>Sha`) where that is higher;
  - flags 2 (visible, solid), life 100 for a destructable and 255 for a doodad, and in version 8 the item table -1
    with no item sets; skin is the id, written only in 1.32+ layouts (the 1.29.2 install has none).
  - creation number: one past the highest the file holds. **TODO:** 148 of the 187 maps leave numbers unused, those
    of deleted objects; whether World Editor counts on from the highest or keeps a counter of its own they cannot
    tell.
- **How close.** `maptool -doodads` over the 187 maps below the install's `Maps` folder (`.w3m` with `War3.mpq`'s
  tables, `.w3x` with `War3x.mpq`'s over them): 744,437 placements, 5,060 of ids no table lists, 59,326 of objects
  the map's palette would not offer (another tileset or edition: `FrozenThrone\(4)LostTemple.w3x`, tileset I, holds
  4,317 of them). Of the 739,377 the tables list, 658,212 (89.02%) keep every rule; what breaks one is what a maker
  changed afterwards in World Editor's properties dialog:

  | Rule | Placements | Maps | What the maps hold instead |
  |---|---|---|---|
  | variation | 0 | 0 | |
  | facing | 16 | 7 | |
  | scale | 6,222 | 106 | scales set apart on one axis |
  | grid | 233 | 5 | objects moved off the grid |
  | z | 30,383 | 169 | 29,390 carry the flag `4` (the maker set z) |
  | flags | 73,641 | 182 | `3` on 41,066 destructables and about 3,100 doodads; `6` and `7` add the z flag |
  | life | 5,197 | 22 | 40 on 4,957 destructables |

  Floating doodads: 9,361 lie on the water surface without the z flag, 556 on dry ground at the ground, as the rule
  says. Variations and random facings are spread evenly over their range. **TODO**, not settled by the maps: the
  scales hold 38,826 exactly at `minScale` and 30,299 exactly at `maxScale`, beside about 29,000 in each 0.02 between,
  so whether World Editor clamps a wider draw or the makers typed the bounds is open; what flags `3` means; the 993
  placements off the ground without the z flag (ground changed after placing, or a rule not found).
- **Not yet.** The properties dialogs (`DoodadPropsDialog`, `UnitPropertiesDialog`): owner,
  facing, scale, variation, life, gold and item drops of a placed object; a map's own doodad, destructable, unit and
  item data beyond the model (`war3map.w3d`, `war3map.w3b`, `war3map.w3u`, `war3map.w3t`). Units and items:
  [below](units-and-items.md).

```bash
build/bin/maptool -doodads "Maps/(4)LostTemple.w3m" -data War3.mpq -v                 # counts per rule, first break
build/bin/maptool -doodads "Maps/FrozenThrone/(2)EchoIsles.w3x" -data War3.mpq -data War3x.mpq
```

- **Checks.** `editor.ini_keys_list_a_section_in_file_order`, `editor.doodad_palette_follows_the_edition_and_map`,
  `editor.a_placement_takes_world_editors_defaults`, `editor.new_placements_keep_every_rule` and
  `editor.places_doodads_by_mouse_from_the_palette` in `make test-commands` (`test_editor_doodads.c`), on the
  pathing map `Maps\Editor\Pathing.w3m` and its Frozen Throne twin `Pathing.w3x` (`tools/wc3fixturegen.py
  pathing-tft`: war3map.doo version 8). The fixture tables of each edition (`resources-src/EditorData/War3` and
  `War3x`) have rows no retail table has: `XTst` (random facing and scale, the 4 by 4 wall), `XFix` (`fixedRot` 90,
  `defScale` 1.3; 180 and 1.4 in TFT, so its 2 by 6 `XOdd.tga` turns a quarter), `XRoc` (other tilesets only: A and N),
  `XNon` (floats, no texture), The Frozen Throne's `XTft` (version 1), and the destructables `XBrg` (a bridge with
  an `EditorSuffix`) and `XBar`, their names in `WorldEditGameStrings.txt` with `XNon`'s, the suffix in
  `WorldEditStrings.txt`; Reign of Chaos's categories are `Q`, a key `QQ` (no letter, logged), `K` and `T`,
  The Frozen Throne's `K`, `Q`, `T` and `B` with their own icons. Covered: the categories and lists of each edition
  and map; XFix on the grid a quarter up the cliff with its fixed facing and scale, its texture's 12 cells rebuilt,
  XNon on the water at 60 (28 in TFT) and on the cliff at 128, XBar's life, creation numbers 5 to 8, undo and redo,
  the saved `war3map.doo` (version 7 and 8 with the item table); every listed object placed 64 times keeping every
  rule with each variation, and each rule broken by the change the maps' makers made; by mouse in both editions the
  Layer menu, the drop-down, a bridge chosen by its name, the outline, a click placing it with its pathing, the Edit
  menu's undo, Escape, then the redone bridge selected, dragged and deleted, and Terrain again. `editor.modify_tileset_changes_the_base_tileset`
  (`test_editor_tileset.c`) checks the list follows the tileset: Northrend lists only `XRoc`, `XNon` and `XBrg`, undo all five
  of Lordaeron Summer's again.

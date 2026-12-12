# Object Editor

Part of the [map editor](../editor.md), milestone [M4: map properties and object data (begun)](map-properties.md).

The Module menu (`WESTRING_MENU_MODULE`, after Advanced) opens World Editor 1.29.2's Object Editor
(`WESTRING_MENU_OBJECTEDITOR`, F6, as World Editor's Module menu has it) as a window of `[ObjectEditor]`'s
`Dlg_Size` titled `WESTRING_OBJECTEDITOR`, which moves, sizes and closes. It has an Edit and a View menu of its own
([raw data and Find](object-find.md)), a tab per
kind (Units, Items, Destructables, Doodads, [Abilities, Buffs/Effects](abilities.md), [Upgrades](upgrades.md):
`WESTRING_OE_TYPECAT_*`; the window opens as wide as the tabs need) along `Tabs_Pos`, and
from `Pane_Pos` down the
tab's objects as a tree on the left and the chosen object's fields on the right. Every field comes from the kind's
`*MetaData.slk`, every text from `WorldEditStrings.txt`; nothing about a field is in C.

| Part | Where it comes from |
|---|---|
| Fields | `Units\UnitMetaData.slk` (units and items, picked by `useUnit`, `useBuilding`, `useHero`, `useItem`), `Units\DestructableMetaData.slk`, `Doodads\DoodadMetaData.slk`, read through one schema (`w3_meta_schema`): `ID` (the modification's id), `field` and `slk` (the column and table a standard object's value comes from: `UnitData`, `UnitBalance`, `UnitUI`, `UnitWeapons`, `UnitAbilities`, `ItemData`, `DestructableData`, `DoodadData`, or `Profile`, the race and item `*Func.txt` and `*Strings.txt` files), `index` (the element of a comma list when another field reads the same cell, as `ubpx` and `ubpy` share `Buttonpos`), `category`, `displayName`, `type`, `minVal`, `maxVal`, `stringExt`, `repeat` (a doodad's numbered columns `vertR01` ...); `Units\UpgradeMetaData.slk` for [upgrades](upgrades.md), whose standard objects are the rows of `Units\UpgradeData.slk` and whose `Profile` is the races' `*UpgradeFunc.txt` and `*UpgradeStrings.txt` |
| Labels | `[ObjectEditorCategories]` in `UI\WorldEditData.txt` names each category's `WESTRING_OE_CAT_*` (its `&` dropped); a field shows as "Category - Name", a repeated one once per variation with `WESTRING_OE_TYPECAT_SUFFIX_DOODVAR` after it |
| Choices | `UI\UnitEditorData.txt`: a field type's section, `NN=data,WESTRING_KEY[,version]` for `NN` below `NumValues` |
| Tree | `WESTRING_UE_STANDARDUNITS`, `WESTRING_UE_CUSTOMUNITS` and the other tabs'; units by the Unit palette's race, Melee or Campaign and group, items by class, destructables and doodads by the Doodad palette's category; names as the palettes give them (`Name`, then `EditorSuffix` unless `_`) |
| Menu | `WESTRING_MENU_OE_UNIT_NEW`, `_DELETE`, `_RESETSEL`, `_COPY`, `_PASTE` and the other tabs', `WESTRING_MENU_OE_MODIFYFIELD`, `WESTRING_MENU_OE_RESETFIELD` |
| Dialogs | the value dialog in `[StringDialog]`'s size, titled `WESTRING_UE_DLG_EDITVALUE` and the other tabs' with the field's label, `WESTRING_UE_ENTERNUMBER` or `WESTRING_UE_ENTERSTRING`, `WESTRING_TRUE`/`FALSE`; the new object dialog of `[NewObjectDialog]` (`NameLabel`, `NameEdit`, `PalLabel`, `Pal`), titled `WESTRING_UE_CREATECUSTOMUNIT` with `WESTRING_NAME` and `WESTRING_UE_BASEUNIT` |

- **Values.** A field shows the map's modification, else (a custom object) its base's modification, else the tables'
  value of its base: a number as World Editor writes it (a real with two places), a `bool` as True or False, each
  comma element of a type with choices as the choice's string, a `WESTRING_` key as its string, a `TRIGSTR_`
  reference as its `war3map.wts` text. A modified value is drawn purple. **TODO:** that a custom object shows its
  base's modifications is the game's rule (`g_metadata.c`); World Editor's colour for a modified value is not compared.
- **Editing.** Enter, a double click or Modify Field opens the value dialog: a check box for a `bool`, a drop-down for
  a type with choices, a check box per choice for a type ending in `List` or `Flags`, else a text field (a number
  clamped to `minVal` and `maxVal`; [a typed value](object-value.md) has the dialog's part in it). A `stringExt` field (names, tooltips) goes into its `war3map.wts` entry, a new
  one when it has none, as the Map Properties texts do. OK sets the value only when it changed. Reset Field removes
  the modification; Reset Object every one of the object's. New makes a custom object of the chosen base, named in
  the dialog; Ctrl+C and Ctrl+V copy an object into a new custom one with its modifications (a copied text gets its
  own `war3map.wts` entry); Delete deletes a custom object. **TODO:** World Editor's keys are its own; whether it
  clamps or refuses a number out of its limits is not compared.
- **The id.** A new custom object's id is the kind's letter (a unit's base's first letter, `I`, `B`, `D`) and the
  lowest three-digit number in `0-9A-Z` no record of the file and no standard object holds in either case: `h000`
  from `hfoo`, then `h001`; `I00A` follows `I009` in the 1.29.2 maps.
- **One edit.** Each change is one undoable edit (`CMD_OBJECTS`) of the kind's file and `war3map.wts` as bytes before
  and after, named `WESTRING_MENU_OBJECTEDITOR` in the Edit menu (**TODO:** World Editor's strings have no undo name
  for it). A map without the kind's file gets one of version 2 (`w3d` with its level and data-pointer words), which
  undo removes again, so an undone map saves byte-identical; a file is written back in the version it was read in.
  A file the codecs keep as read is not edited (logged). After an edit the Unit palette lists the map's custom units
  and items beside their bases (`Ed_UnitCustoms`) and the placed objects resolve their models again.
- **The version column.** `War3.mpq`'s metadata is `War3x.mpq`'s, version column and all: 139 of
  `UnitMetaData.slk`'s 267 rows, and every row of `DestructableMetaData.slk`'s 52 and `DoodadMetaData.slk`'s 35, are
  version 1. So it does not mark The Frozen Throne's fields, and every field and choice shows in both editions.
  **TODO:** whether World Editor hides some in a Reign of Chaos map is not compared. The tree lists The Frozen
  Throne's objects only in its maps, as the palettes do.

How close: `maptool -objects` over every map of a 1.29.2 install, with no strings file passed (2026-12-05):

| Maps | Object files | Custom objects (World Editor's ids) | Modifications | Not placed |
|---|---|---|---|---|
| Blizzard's 187 maps (`Maps/` without `Download/`) | 38 (4 at version 1) | 965 (964) | 33,976 | 35 |
| 37 downloaded maps (`Maps/Download/`) | 96 (4 at version 1) | 6,822 (6,793) | 171,473 | 152 |

- Every modification of the standard objects and of the 7,787 custom ones lands on a field of the metadata, at
  its level, in its type, except the "Not placed" column. Three custom objects have a base no table lists.
- Blizzard's 35 are all `(4)WarChasers.w3m`: its version-1 `war3map.w3u` changes items (`ratf`, `crys`, `ankh`)
  with the item fields `igol`, `isto`, `ihtp`, `iabi`. **TODO:** Reign of Chaos's first editor seems to have kept
  items in the unit file; where 1.29.2's World Editor shows these is not settled without running it. The editor
  does not show them and keeps them in the file.
- The downloaded maps' 152 are tools' writes: unit ids such as `unsf` and `uico` in item files, and three values
  stored in another type than their field's (`ucol`, `ua1z`). They stay in the file as read.

```bash
cd '/path/to/Warcraft III'; find Maps -name '*.w3[mx]' | while read -r m; do maptool -objects "$m" -data War3.mpq -data War3x.mpq -v; done
```

| File | What it does |
|---|---|
| `games/warcraft-3/common/w3_objects.c`, `w3_objects.h` | The Object Editor's data, shared with `maptool`: each kind's fields (`W3_LoadObjData`), the choices (`W3_LoadObjEnums`, `W3_ObjEnum`), a standard object's value (`W3_ObjBase`), and the edits World Editor makes: `W3_ObjSet`, `W3_ObjSetText`, `W3_ObjReset`, `W3_ObjNewId`, `W3_ObjAdd`, `W3_ObjRemove`, `W3_ObjNewFile` |
| `games/warcraft-3/common/w3_mapdoc.c` | `W3Map_AddData` and `W3Map_Remove`: a file the map did not have, made and undone |
| `games/warcraft-3/editor/ed_object.c`, `ed_object.h` | The Object Editor's state (`edoe`): the data, labels and choices, the tree, a field's value as shown, and every edit (`Ed_ObjSetField` ... `Ed_ObjApply`) |
| `games/warcraft-3/editor/ed_object_ui.c` | The window, its Edit menu and keys, the tabs, tree and field list; the value and new object dialogs |
| `ed_unit.c`, `ed_ui.c`, `ed_doc.c`, `ed_we.c` | The map's custom units and items in the Unit palette (`Ed_UnitCustoms`); the Module menu; the edit's undo and redo; the layout parts and strings |
| `tools/maptool_objects.inc` | `maptool -objects`: every object file of a map against the metadata; `-new BASE`, `-obj ID.FIELD[:LEVEL]=VALUE` (the level of an upgrade's leveled field, 1 when left out) and `-place ID,X,Y,PLAYER` edit it as the editor does, `-save` writes the map |

```bash
build/bin/maptool -objects "Maps/FrozenThrone/(4)TwistedMeadows.w3x" -data War3.mpq -data War3x.mpq -v
build/bin/maptool -objects Launch-direct.w3m -data War3.mpq -data War3Local.mpq -obj hfoo.uhpm=777 -new hfoo \
    -obj h000.uhpm=555 -place hfoo,0,0,0 -place h000,256,0,0 -save Launch-objects.w3m
```

- **Checks.** `editor.object_editor_shows_every_field_by_its_world_editor_name` and
  `editor.object_editor_edits_are_undoable_and_save_as_world_editor_does` in `make test-commands`
  (`test_editor_objects.c`), in both editions by mouse and keyboard on the pathing maps (which hold the codec
  fixture's `w3u`, `w3t`, `w3b` and `w3d`, with custom `h000` and `h001`). The fixture metadata has fields of every
  shape (a `Profile` list split by `index`, a `bool`, a type with choices, a flags list, a building-only and an
  item-only field, version 1 fields, a doodad field repeated 3 times) with limits, choices and categories of its own;
  the tables carry the columns they name, the strings `-R` and `-X`. The first opens each tab through the Module menu
  and the tree and finds every field the metadata gives the object's class drawn by its World Editor label with the
  tables' value. The second sets a Footman's hit points through Enter and the value dialog (one edit, which Undo names
  by the object, the field and both values ([edit names](object-filter.md#edit-names)), the value purple), undoes it to a save identical to the map, redoes it, resets the field from the window's
  Edit menu, copies and pastes (`h002`), deletes, makes a new unit named in the dialog (its name a new `war3map.wts`
  entry, listed in the Unit palette), undoes all to a save identical to the map, redoes all and saves a map whose
  `war3map.w3u` holds it. `process_map_launch.objects_map_plays_its_custom_units` (`make test-wc3-map-launch`) plays
  `Launch-objects.w3m`, made by `maptool -objects` at fixture time: with `wc3_load_units_from_map_data` the Footman
  has 777 hit points and the custom `h000` 555.
- **Not yet.** The Reset button
  (`Reset_Pos`), Rename, Reset All, View > Sort By Name, the toolbar's New buttons
  (`ToolBarIcon_OE_New*`), icons in the tree; the bases in the new object dialog as palettes rather than a list; a
  custom object's changed race or model in the Unit palette (its base's are used; its name and icon are
  [its own](object-find.md)).

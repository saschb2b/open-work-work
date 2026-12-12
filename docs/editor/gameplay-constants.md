# Gameplay Constants and Game Interface

Part of the [map editor](../editor.md), milestone [M4: map properties and object data (begun)](map-properties.md).

Advanced > Gameplay Constants (`WESTRING_MENU_GAMECONSTANTS`) and Advanced > Game Interface
(`WESTRING_MENU_GAMEINTERFACE`) are one dialog over two text files of the map: `war3mapMisc.txt`, the constants the
game reads before its own `Units\MiscGame.txt`, and `war3mapSkin.txt`, the interface's texts, icons, models and
sounds. `games/warcraft-3/common/w3_misc.c` reads the fields and edits the text, `games/warcraft-3/editor/ed_misc.c`
is the dialog and its edit, `maptool -misc` does the same from the command line.

## What World Editor's data says

| Data | Where | What it gives |
|---|---|---|
| `[MiscDataDialog]` | `UI\WorldEditLayout.txt` | `Dlg_Size` (400 by 300 in 1.29.2), `UseCustomCheck_Pos`, `RawDataCheck_Pos` (from the bottom left), `Border`, `ValueListY`, `ButtonH`, `BottomH`: one section for both dialogs |
| `WESTRING_MISCDATADLG_*`, `WESTRING_SKINDATADLG_*` | `UI\WorldEditStrings.txt` | the titles, "use custom" (one each), the column heads, Edit Value and Reset Value, Display Values As Raw Data, the value dialog's title (`%s` is the field) |
| `Units\MiscMetaData.slk` | `War3.mpq`, `War3x.mpq` (the same file) | 223 fields: `field` and `section` (the key and its INI section: `Misc` 192, `HERO`, `TALT`, `TWN1` to `TWN9`), `displayName` (`WESTRING_MISCVAL_*`), `type`, `minVal`, `maxVal`, `stringExt`, `canBeEmpty` |
| `UI\SkinMetaData.slk` | `War3.mpq`, `War3x.mpq` | 854 fields with the same columns (`WESTRING_SKINVAL_*`): `CustomSkin` 298 (icons 233, models 41, sound labels 19, music 2), `FrameDef` 336 and `Errors` 216 (texts), `Categories` 4 |

The 545 texts of `SkinMetaData.slk` (329 of `FrameDef`, all 216 of `Errors`) have no name of their own: their
`displayName` is the word `FrameDefDefault` or `ErrorStringDefault`, and World Editor names them by
`WESTRING_SKINVAL_FRAMEDEF_DEFAULT` ("Text - General - '%s'") and `WESTRING_SKINVAL_ERROR_DEFAULT` ("Text - Message -
'%s'") with the field's standard text as `%s` (`ed_misc_formats`; which word stands for which string is the one
pairing the data does not spell out).

The standard value of a field is not in the metadata. It is the game's own:

| Section | Read from |
|---|---|
| `Misc`, `HERO`, `TALT`, `TWN*` | `Units\MiscData.txt`, `Units\MiscGame.txt`, `Units\ItemFunc.txt`, `Units\ItemStrings.txt`, the first that has the key |
| `CustomSkin` | `UI\war3skins.txt`'s `[Default]` |
| `FrameDef` | `UI\FrameDef\GlobalStrings.fdf`'s string list (`KEY "text",`) |
| `Errors` | `Units\CommandStrings.txt` |
| `Categories` | `Units\UnitGlobalStrings.txt` |

35 of the 223 constants have a standard value in none of these files in 1.29.2 (`FoodCeiling`, `UpkeepUsage`,
`UpkeepGoldTax`, `UpkeepLumberTax` and the `DependencyOr`, `XPFactor` and `Name` rows of some sections): World
Editor's defaults for them are in its executable, and the list shows them empty. **TODO:** not read from the exe.
The game's own values for the four food constants are in
[food and upkeep](../games/warcraft-3/food-and-upkeep.md#stock-values).

The types that hold numbers are `bool`, `int`, `real`, `unreal`, and the lists `intList` and `unrealList` (commas);
`defenseTable` and `attackTable` are lists of reals. Every other type (`string`, `unitList`, `icon`, `model`,
`soundLabel`, `musicFile`) is edited as text (`w3_misc_types`).

## The files in retail maps

Of the 377 maps of the 1.29.2 install (227 below its `Maps` folder, 150 inside the archives), 86 have a
`war3mapMisc.txt` (1,011 keys; 44 of them below `Maps`, 897 keys) and 91 a `war3mapSkin.txt` (1,230 keys; 31 below
`Maps`, 1,048 keys). `tools/oww.py misc` runs `maptool -misc` over every one and sums them; it finds:

- **Shape.** `[Section]`, `Key=Value` lines, CRLF, a blank line after each section. Three skin files use bare LF; the
  DotA maps' begin with UTF-8's byte order mark and end without a newline; values hold `//` (a URL), so a `//` only
  starts a comment at the start of a line.
- **Texts.** 370 skin values are `TRIGSTR_nnn` references into `war3map.wts` (the `stringExt` fields), all of which
  resolve. No constant is one.
- **Keys the metadata lacks.** 12, all in skin files: a `[CmdMove]` section (`Tip`, `Ubertip`, `Hotkey`) and
  `LOADING_WAITING_FOR_PLAYERS` in `[FrameDef]` in two custom maps, and `VictoryMusic` and `DefeatMusic` in
  `[CustomSkin]` in four of The Frozen Throne's campaign maps (the metadata's fields are `VictoryMusic_V1` and
  `DefeatMusic_V1`: `war3skins.txt` has a key per edition). Written by hand or by another tool; they are kept.
- **Values outside the limits.** 31 constants are outside `minVal` and `maxVal` (`UpkeepUsage=10000,...` against 1 to
  300 in 19 maps, `MinUnitSpeed=0.0` against 1 to 522): World Editor takes a value past its limits when Shift is held
  on OK. **TODO:** the editor refuses them (`W3_MiscValid`) and has no Shift; a value the map already holds is shown
  and kept.

## What the game reads

The game module loads the map's `war3mapSkin.txt` into `game.config.map_skin` at the map boundary
(`G_ApplyMapGameDataSet`) and asks it before the stock data, as 1.29.2 does:

| Section | Replaces | Where |
|---|---|---|
| `CustomSkin` | `UI\war3skins.txt` art, models, sounds, music | `hud_write.c`, `minimap_render.h`, `Theme_PlayerString` |
| `FrameDef` | a `GlobalStrings.fdf` StringList entry (`UPKEEP_NONE`, `DAMAGETIP_*`, `QUESTS`) | `UI_GetString` through `UI_SetStringOverride(G_MapFrameDefText)` (`g_map_skin_text.c`) |
| `Errors` | a `Units\CommandStrings.txt` error, race variants comma-separated (`Nofood`) | `G_ResolveCommandErrorText` |

A `TRIGSTR_nnn` value resolves through `war3map.wts`. Castle Fight v1.14b (epicwar 106495) sets `UPKEEP_NONE` to its
web site, the armor and damage tooltips to its own table and `Nofood` to "Not enough food"; until `[FrameDef]` and `[Errors]`
were read, the game showed the stock texts. Test: `wc3_map_skin_texts.framedef_and_errors_sections_replace_the_stock_texts`.

## The codec

Both files are kinds of the [map-file codecs](codecs.md) (`W3F_MISC`, `W3F_SKIN`) that hold the bytes as they are
(`blobFile_t`), so a save writes back what was read. The edit works on the text, a key at a time (`W3_TxtSet`,
`W3_TxtUnset`):

- a key the file has gets its value replaced in place;
- a new key goes after its section's last key, a new section after the text with a blank line behind it, in the
  text's newline style (CRLF for a new file);
- a key taken out takes its section with it once nothing but blank lines is left of it;
- sections and keys are found without regard to case; the byte order mark, comments, unknown keys and a missing last
  newline stay.

`maptool -misc` sets every key of a file to its own value and counts the keys that do not leave every byte in place:
none of the 2,241 does.

A `stringExt` field's text goes into `war3map.wts` behind the reference the key holds, or a new entry, as the Map
Properties texts do (`W3_SetText`, [Map Properties](map-properties.md)).

## The dialog

![Gameplay Constants over a copy of Legion TD Mega in a German install: use custom gameplay constants ticked, the constants by World Editor's names with the map's own values in magenta, Edit Value and Reset Value, Display Values As Raw Data](../images/editor-m4-gameplay-constants.jpg)

- **Use custom** (`UseCustomCheck_Pos`) is ticked when the map has the file. Without it the list shows the standard
  values in grey and nothing is edited; OK then takes the file out of the map, and `war3map.wts` keeps what it held.
  **TODO:** World Editor asks `WESTRING_WARNING_RESETGAMEPLAYCONSTANTS` first and may keep an empty file; not
  compared, the question is not asked.
- **The list** (from `ValueListY` to `BottomH` above the bottom, `Border` at the sides) has the column heads and every
  field of the metadata by its `displayName`, in the names' order, with its value: the map's own in the Object
  Editor's changed colour, else the standard value; a flag as `WESTRING_TRUE` or `WESTRING_FALSE`, a `TRIGSTR_`
  reference as its text. **TODO:** the layout has no column widths and no order; two equal columns and the names'
  order are not compared with World Editor.
- **Display Values As Raw Data** (`RawDataCheck_Pos`) shows `Section - Key` and the value as the file holds it.
- **Edit Value** (or a double click) opens the value dialog, `[StringDialog]` sized as the Object Editor's: a check
  box for a flag, a text field otherwise. OK or Enter sets the value when the field takes it (`W3_MiscValid`: a
  number within `minVal` and `maxVal`, each element of a list, empty only with `canBeEmpty`); a refused value leaves
  the dialog open and the reason in the log. **Reset Value** takes the key out. Both buttons are `ButtonH` high and
  as wide as their texts (`ED_MISC_PAD`); **TODO:** the layout gives no width, and World Editor's context menu
  (`WESTRING_MISCDATADLG_CM_*`) is not built.
- **OK** makes what differs from the map's file and `war3map.wts` one edit, named by the dialog's title
  (`CMD_MISC`, bytes before and after); Cancel drops the copies. The melee check follows ([melee maps](melee.md):
  custom gameplay constants, and in The Frozen Throne a custom game interface, are reasons a map is no melee map).

`Ed_Unchanged` (a save of an unchanged document writes the archive as read) now counts files: a file taken out of
the map is a change even when no file left has an edit.

## maptool -misc

```bash
build/bin/maptool -misc "<map>" -data "<War3.mpq>" [-data "<War3x.mpq>"]... [-set SECTION.KEY[=VALUE]]... [-save "<out>"] [-v]
```

Prints for each of the two files its bytes, keys, the keys of no field, the values their field does not take (`-v`
names them), the `war3map.wts` references and the unresolved ones, and the keys the text edit does not find again
(`DIFFER`, exit status 1). `-set` sets a key as Edit Value does (the file made when the map has none), `-set
SECTION.KEY` takes it out, `-save` writes the map; test-assets makes `Maps/Launch-misc.w3m` this way.

## Tests

| Test | What it proves |
|---|---|
| `editor.gameplay_constants_edit_war3mapmisc_as_world_editor_does` (`test_editor_misc.c`, ROC and TFT) | by mouse: the fields by name with each edition's standard values, a number set and one past its limit refused, a flag by double click, a text into `war3map.wts`, raw data, Reset Value; one edit, undo and redo, a save read back, "use custom" unticked takes the file out |
| `editor.game_interface_edits_war3mapskin_and_its_texts` | the skin fields with standard values from `war3skins.txt`, `GlobalStrings.fdf` and `CommandStrings.txt`; a text set in a map without the file, undone |
| `editor.map_text_files_change_a_key_and_keep_every_other_byte` | the text edit on a hand-written file |
| `process_map_launch.misc*` (`make test-wc3-map-launch`) | the game runs with `Maps/Launch-misc.w3m`'s decay time and holds its gold icon |
| `wc3_mapcodec.*` | the codec maps hold both files and write them back |

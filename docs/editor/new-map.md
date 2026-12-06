# New Map

Part of the [map editor](../editor.md), milestone [M1: the editor shell (built)](shell.md).

File > New Map (`WESTRING_MENU_NEW`, Ctrl+N) and the toolbar's first button (`WESTRING_TOOLBAR_NEW`, `ToolBarIcon_New`
of `[WorldEditArt]`) ask the save-changes question when the open map has changed (Yes on a map without a file of its own
asks for a name first; Cancel stops there), then show World Editor 1.29.2's Create New Map dialog
(`WESTRING_CREATENEWLEVEL`). The dialog's Cancel changes nothing. OK builds the map (`W3_NewMap`), writes it as
`Maps\Test\<WESTRING_UNTITLED>.w3m` (`.w3x` in The Frozen Throne) in the user's folder, where the renderer reads it, and
opens it as an untitled document: its path is `Maps\<WESTRING_UNTITLED>` with no disk file, it is unchanged, its history
is empty. Save asks for a name as Save As does, suggesting that path, and writes the map into the user's `Maps` folder:
OK's files byte for byte, and `war3map.j` beside them ([below](#the-script-comes-with-the-first-save)). A failure is World Editor's error on the status bar and the dialog stays.

| Part | Where it comes from |
|---|---|
| Geometry | `UI\WorldEditLayout.txt`'s `[NewMapDialog]`: `Dlg_Size` and each part's `_Pos` and `_Size` (`SizeLabel`, `SizeXLabel`, `SizeXMenu`, `SizeYLabel`, `SizeYMenu`, `PlaySizeLabel`, `PlaySizeXLabel`, `PlaySizeX`, `PlaySizeYLabel`, `PlaySizeY`, `SizeDescLabel`, `SizeDesc`, `TileSetLabel`, `TileSetPal`, `CliffLabel`, `CliffMenu`, `WaterLabel`, `WaterName`). `TileSetMenu` and `TexName` have a size only and stack at the top left of `TileSetPal`; `WaterPal` and `RandHeight` have a position only. The same in all four 1.29.2 archives (`Dlg_Size=394,295`) |
| Texts | `UI\WorldEditStrings.txt`: `WESTRING_CREATENEWLEVEL`, `WESTRING_NEWMAP_SIZE`, `_SIZEX`, `_SIZEY`, `_PLAYSIZE`, `_PLAYSIZEX`, `_PLAYSIZEY`, `_SIZEDESC`, `_DEFTILE`, `_DEFCLIFF`, `_DEFWATER`, `WESTRING_RANDOMHEIGHT`, `WESTRING_NONE`, `WESTRING_SHALLOWWATER`, `WESTRING_DEEPWATER`, `WESTRING_UNTITLED`; the size's name from `[MapSizes]` as Map Properties names it. The new map's own texts from `UI\WorldEditGameStrings.txt`: `WESTRING_DEFAULT_MAPNAME`, `_MAPSUGGESTEDPLAYERS`, `_MAPDESC`, `_MAPAUTHOR` (`WESTRING_UNKNOWN`), and `WESTRING_PLAYER` and `WESTRING_FORCE` with ` 1` |
| Choices | `UI\WorldEditData.txt`: `[WorldEditMisc]` `DefaultMapSize` (1.29.2: `64,64`), `MinimumMapSize` (32), `MaximumMapSize` (480), `DefaultTileset` (`L`); `[TileSets]` for the tileset menu; `[MiscBrushes]` `ShallowWater` and `DeepWater`, the Apply Cliff buttons; `[TerrainCellRarity]` for each vertex's ground variation. The tiles are the tileset's own lists, as Modify Tileset builds them (`Ed_Standard`: `TerrainArt\Terrain.slk`'s tiles of its letter and `CliffTypes.slk`'s cliff types, in the tables' order) |

- **Size.** Width and height go from `MinimumMapSize` to `MaximumMapSize` in steps of the minimum (15 sizes in
  1.29.2). The playable area beside them is the size less the camera margins 6, 6, 4, 8, with its `[MapSizes]` name.
- **Tile and cliff level.** The tileset's menu, the chosen tile's name and its tiles as palette buttons; the cliff
  type laid with the tile is the first whose `CliffTypes.slk` `groundTile` is that tile, the list's first for a tile
  none lays. Initial Cliff Level goes from 0 to 15 and starts at 2, ground zero.
- **Water.** None, Shallow Water (one cliff layer above the ground's) or Deep Water (two), as the cliff palette's
  buttons make it; a click on the chosen one goes back to None. A tileset whose `[MiscBrushes]` lacks a button has
  no such choice.
- **Random height field** moves every vertex by up to 256 raw height units and smooths the result three times into
  hills (**TODO:** World Editor's shape is its code's).

## The map the editor starts with

Started without a map (`-editor`, or the launcher's Editor button), the editor opens New Map's map of the dialog's
first choices without showing the dialog: `DefaultMapSize`, `DefaultTileset` and its first tile, cliff level 2, no
water, no random heights (`Ed_NewMapStart`). It is untitled and unchanged, so Open, New Map and Exit ask nothing.
World Editor does the same while its preference "Create a new map on start-up" (`WESTRING_NEWMAPONSTARTUP`) is on,
which is its default; here the preference is the cvar `ed_new_map_on_start`, 1 in the shipped
`games/warcraft-3/share/config.cfg` and kept in the user's config (`+set ed_new_map_on_start 0` starts the editor
empty, as it did before). A map named after `-editor` opens instead. What fails (a tileset without tiles, no user
folder) is World Editor's error on the status bar, and the editor has no map.
`editor.starts_with_a_new_map_of_world_editors_defaults` (`test_editor_startmap.c`) covers each edition: the map
of the fixtures' defaults, a named map, and the cvar at 0. **TODO:** World Editor 1.29.2's own start map (its tile,
its cliff level) is not compared, as the dialog's defaults are not; its Preferences dialog is not built, so the
preference has no checkbox yet.

## What OK writes

What OK writes, in World Editor's order behind a 512-byte HM3W header (the map's name, `war3map.w3i`'s flags and
player count):

| File | Contents |
|---|---|
| `war3map.w3e` | version 11; the size plus one vertex each way, its lower left corner at minus half its size (centred on the world's origin); every vertex at ground zero (`0x2000`) on the cliff level, tile and cliff type, its ground variation drawn by `[TerrainCellRarity]` and its cliff variation from 0 to 2; the map edge flag on each tile's lower left vertex outside the playable area; the water level `0x2000` dry, else over the cliff level |
| `war3map.w3i` | format 25, editor version 6060; flags `0x8814` (melee, masked areas partially visible, waves on cliff shores, item classification) and `0x4000` in The Frozen Throne; terrain fog 3000, 5000, 0.5, black; the margins with their playable area and camera bounds (`W3_CameraBounds`); one user player (Human, its start at the origin) and one force holding every player; the four optional tables, empty |
| `war3map.wts` | the texts as `TRIGSTR_001` to `006`: name, suggested players, description, author, player 1, force 1; CR LF CR LF after the last `}` |
| `war3map.doo`, `war3mapUnits.doo` | empty, version 8 subversion 11 |
| `war3map.w3r`, `war3map.w3c` | empty, versions 5 and 0 |
| `war3map.wpm`, `war3map.shd`, `war3mapMap.blp`, `war3map.mmp` | built from the terrain as a save of a changed map builds them ([pathing](pathing.md), [shadows](shadows.md), [minimap](minimap.md)) |
| `war3map.wtg`, `war3map.wct` | the default triggers of `UI\TriggerData.txt`: `[DefaultTriggerCategories]` (Initialization) and `[DefaultTriggers]` (Melee Initialization, its map initialization event and its actions), named by `WorldEditStrings.txt`; version 4 and 0 in Reign of Chaos, 7 and 1 in The Frozen Throne ([the trigger files](map-script.md#the-trigger-files)) |

## The script comes with the first save

OK writes no `war3map.j`: World Editor writes the script when it saves, and so does the editor. The first save (and
test-play, which saves) writes [the whole script](map-script.md#the-whole-script) from the map's files and its
default triggers: the globals, what was placed since OK, the Melee Initialization trigger, the players, `main` and
`config`. Warcraft III 1.29.2 does not start a map without a script; the saved map has one. Module > Trigger Editor
(F4) before the first save adds an empty `war3map.j`, which leaves the map unchanged until something is typed or
pasted into it ([script](script.md)); a save fills a script still empty, and keeps a pasted one (rewriting its World
Editor parts when it is in World Editor's form). `maptool -script <map> -j <file> -save <out>` puts a script in from
outside, `maptool -jassgen <map> -save <out>` writes the one the editor's save writes.

Read off the 187 maps of the 1.29.2 install with `maptool -newmap`, which builds New Map's map at each map's size,
tileset, tile lists and margins and compares what a map keeps from New Map until its author resizes it:

- the terrain is centred on the origin in 146 maps (the other 41 were resized), and its camera bounds are New Map's
  in exactly those 146; the playable area follows the margins in all 187;
- the map edge flag is New Map's vertex for vertex in 171; six centred maps differ by one edge row or column:
  `(4)Deadwaterdrop` (193 of 9,409 vertices), `(6)DarkForest` (321 of 25,921), `(8)TheCrucible` (321),
  `(4)DevilsCauldron` (12 of 18,721), `(4)Roundabout` (152 of 25,921), `(6)SunrockCove` (385 of 37,249);
- all four agree in 140: 25 of the 43 Reign of Chaos maps, 114 of the 142 Frozen Throne maps, 1 of the 2 scenarios;
- `-v` over the map edge, where an author rarely paints: camera margins 6, 6, 4, 8 in 80 maps; height `0x2000` in
  117 and dry water `0x2000` in 106; cliff layer 2 in 45; the cliff type whose `groundTile` is the tile in 104; of
  the 86 maps whose edge is under water, 62 two layers deep and 16 one; cliff variations 0 to 2 in the two maps with
  untouched margins (`(6)HavenOfTheDamned`, `(12)WormWar`);
- `war3map.w3i`: fog 3000, 5000, 0.5 in 95; flags `0x4`, `0x10`, `0x800` and `0x8000` in 132, 137, 134 and 140 of the
  142 Frozen Throne maps, `0x4000` in all of them; 6060 the newest editor version; player 1 a user in every map; one
  force with all player bits in each of the 159 maps with one force; 72 Frozen Throne maps number their texts from
  `TRIGSTR_001` in New Map's order; all 187 end `war3map.wts` with CR LF CR LF.

| Code | What it holds |
|---|---|
| `games/warcraft-3/common/w3_newmap.c`, `.h` | `W3_NewMap`: the map from a `w3NewMap_t` (size, margins, tileset and its lists, tile, cliff type, level, water, random heights and seed, `[TerrainCellRarity]`, edition, texts, the pathing, shadow and minimap tables) as a document, every file encoded and decoded; `W3_NewWater`; `w3_new_margins`. Shared by the editor and `maptool` |
| `games/warcraft-3/editor/ed_newmap.c`, `.h` | The dialog from the data (`ednm`, `Ed_LoadNewMap`), the command (`Ed_CmdNewMap`, `Ed_NewMapDialog`), its frame and OK |
| `ed_doc.c` | `Ed_OpenFile`: the map just written opened from its disk bytes at its game path; `Ed_Write` writes the script at a save (`Ed_MapScriptSave`) and logs a `war3map.j` still missing |
| `ed_mapscript.c` | `Ed_MapScriptTriggers`: the default triggers from `UI\TriggerData.txt` and the editor's strings ([the generated script](map-script.md)) |
| `ed_ui.c`, `ed_we.c` | The File item, Ctrl+N and the toolbar button; New Map after the save-changes question (`AFTER_NEW`); `Ed_ReadPart` (a layout part's `_Pos` and `_Size`, shared with Map Properties) |
| `ed_script.c` | `Ed_CmdScripts` adds an empty `war3map.j` to a map without one; `Ed_ScriptMissing` |
| `ed_tileset.c`, `ed_path.c`, `ed_minimap.c` | `Ed_Standard` and `Ed_TileButton` for the tile palette; `Ed_PathSets` and `Ed_MinimapTables`, the tables OK builds the derived files from |
| `games/warcraft-3/common/w3_mapdoc.c` | `W3Map_Add`, used by `W3_NewMap`, the Trigger Editor's empty script and `maptool -script` |
| `tools/maptool_newmap.inc` | `maptool -newmap`: the comparison with a map, `-v`'s counts, and `-save` from the `-data` archives' World Editor files |

```bash
build/bin/maptool -newmap "Maps/FrozenThrone/(4)TwistedMeadows.w3x" -v          # centre same, map edge differs on 0 ...
build/bin/maptool -newmap -data War3.mpq -data War3Local.mpq -save New.w3m
build/bin/maptool -script New.w3m -data War3.mpq -j war3map.j -save New-scripted.w3m
```

- **Checks.** In `make test-commands` (`test_editor_newmap.c`, 13,116 assertions in five tests), each in both
  editions: `editor.new_map_data_follows_the_edition` (the parts, strings and `[WorldEditMisc]`);
  `editor.new_map_builds_a_world_editor_map` (`W3_NewMap`'s files, terrain, flags, texts and refusals, every file
  back to its bytes through the codecs); `editor.new_map_by_mouse_opens_an_untitled_map` (File > New Map, the size
  menus changing the playable area and its name, a tile, Deep Water, cliff level 3, the random height field, OK; the
  map untitled, unchanged, its history empty, the renderer on the copy below `Maps\Test`; Ctrl+S and Save As writing
  those files and the generated `war3map.j`); `editor.new_map_asks_to_save_changes_first` (Ctrl+N and the toolbar on a changed map: Cancel, No and
  the dialog's Cancel keep it, No and OK replace it with World Editor's choices); `editor.new_map_takes_a_custom_text_trigger`
  (Ctrl+N, OK, F4 showing the default triggers in [the Trigger Editor](triggers.md), a new trigger converted to custom text and a line typed into it, Ctrl+S; the saved archive's script is written from the triggers and holds the line). The
  fixture data gives Reign of Chaos `DefaultMapSize=64,32`, sizes 32 to 128 and tileset `L` (the second `[TileSets]`
  row), The Frozen Throne `32,64`, 32 to 96 and `N`, `[NewMapDialog]` numbers off retail's (`Dlg_Size=404,305` and
  `412,309`), `Editor-Toolbar-NewMap-R` and `-X`, and no `ShallowWater` in The Frozen Throne. test-assets writes
  `Maps/Launch-newmap.w3m` and `.w3x` with `maptool -newmap -save` from those archives, checks them with `maptool
  -roundtrip`, and puts in the script the test pastes (`tools/wc3fixturegen.py newmap-script`) with `maptool -script
  -j -save`; `process_map_launch.newmap_roc_plays` and `newmap_tft_plays` (`make test-wc3-map-launch`) launch them,
  their `config()` setting up player 1 and their `main()` asserting it; `Maps/Launch-generated.w3m` and `.w3x` are the
  same maps with a Footman, a region and a camera put in and the script `maptool -jassgen -save` writes
  ([the generated script](map-script.md)). `wc3_mapcodec.*` round-trips both.
- **Not yet.** **TODO**, not compared with
  maps World Editor 1.29.2's New Map makes (World Editor is not run here): the tile the dialog starts on and whether it
  keeps the last choices; the size menus' steps; the cliff level's start and range; the water palette (whether None is a
  button); the tile palette's layout; the cliff type for a tile no cliff type lays (`Lgrd`, `Ygsb`); the random height
  field and the water flag under the vertices it lifts; the flags; player 1's race and start; the editor version; the
  cliff variations; Ctrl+N.

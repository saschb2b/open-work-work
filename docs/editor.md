# World editor (plan)

**Status: M0 is built ([the map-file codecs](#m0-map-file-codecs-built)), and so is M1: the launcher
([Starting it](#starting-it-one-launcher)) and the editor shell ([M1](#m1-the-editor-shell-built)), built from
[World Editor's own data](#world-editors-own-data) since 2026-12-03; M2 has begun with the terrain palette
([M2](#m2-terrain-begun)), M3 with the Doodad and Unit palettes and the properties dialogs ([M3](#m3-placement-begun))
and M4 with Map Properties and the Object Editor ([M4](#m4-map-properties-and-object-data-begun)); M5, the map
script, is built ([M5](#m5-the-map-script-built)); M6 is planned.** This page is the
target model and the order of work for Open Work Work's own map editor. It becomes the editor's subsystem doc as the
code lands: each milestone replaces its plan text with what was built, and the page loses "(plan)" when version 1
ships.

## Goal

World Editor 1.29.2, reimplemented the way Open Work Work reimplements the game: new code that builds its windows,
texts, palettes, brushes, Object Editor fields and trigger functions from World Editor's own data in the player's
archives ([below](#world-editors-own-data)), so it looks and works like World Editor, needs the player's Warcraft III
files as the game does, and runs natively on Linux, Windows and the Steam Deck, with features World Editor lacks on top.
It saves maps that play in Open Work Work and open in Blizzard's World Editor, and starts the map in the game in one
step. It is not a second program to install: the game's launcher offers Play and Editor side by side. No Blizzard code
or data is in the repository.

It is not a recompilation of `World Editor.exe` either, any more than the engine is one of `Warcraft III.exe`. That
file is about 4.7 MB of x86 Windows code, whose licence forbids decompiling it and whose translation an open-source
repository could not publish; recompiled, it would still need the Windows API underneath, which is what Wine already
provides. Its resources hold only 60 icons and one dialog: World Editor's interface is in the data files.

**Version 1:** open and save `.w3m`/`.w3x`, terrain, placing doodads, destructables, units and items, regions,
cameras, map properties, the Object Editor, the map script as JASS, test-play. **Later:** the GUI Trigger Editor,
Sound Editor, Import Manager, AI Editor and Campaign Editor.

## What exists to build on

| Need | Already there |
|---|---|
| Reading and writing a map | the map-file codecs and the map document (M0, [below](#m0-map-file-codecs-built)): every file the editor needs, byte for byte, and a saved archive |
| Writing map archives | `SFileCreateArchive`, `SFileCreateArchiveWithPrefix`, `SFileAddFile`, `SFileAddFileFromBuffer` in `common/mpq.c`; `mpqtool create`/`pack` (`tools/mpqtool.c`) |
| How the game reads a map | `common/world.c` and `games/warcraft-3/common/world_w3.c` (`cm_w3_readers[]`): `w3i` (formats 18, 25, 28 to 33), `w3e`, `doo`, `war3mapUnits.doo`, `w3r`, `wpm`, `shd`, `wts`, `j`, `w3u`, `w3t`, `w3b`, `w3d`, `w3a`, `w3h`, skins and misc text, minimap and preview images |
| Formats, field by field | [Map (W3M/W3X)](games/warcraft-3/file-formats/map.md), [SLK](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/file-formats/slk.md), [MDX](games/warcraft-3/file-formats/mdx.md) |
| Drawing the map | `renderer/` and `games/warcraft-3/renderer/` (terrain, cliffs, water, MDX, weather); `tools/maptool.c` already opens a map in its own window with a draggable camera (244 lines) |
| Unit, item, ability and doodad data | `games/warcraft-3/sheet/` and `g_metadata.c` schema tables (the Object Editor's fields); `g_metadata.c` already loads `Units\AbilityMetaData.slk` |
| World Editor's texts and data | `FindConfigValue("WorldEditStrings", key)` (`g_main.c`, tested in `t_slk.c`) and the menu's `UI_LoadWorldEditStrings` (`menu_map_data.c`); `UI\WorldEditData.txt` is read for loading screens (`hud_loading.c`), map sizes (`menu_map_data.c`) and blight (`r_game.c`) |
| Checking a script | the JASS parser and VM (`games/warcraft-3/jass/`) |
| Pathing and doodad footprints | `PathTextures\*.tga` loading (`M_LoadPathTex`) and the pathing grid the game builds from `wpm` |
| Writing BLP images | `tools/blpgen.c` |
| Writing map files in tests | `tools/wc3fixturegen.py` (launch maps, and a codec map of every file per `w3i` format), `tools/wc3terrainfixturegen.py` |

The game itself reads no `w3c` (cameras), `w3s` (sounds), `w3q` (upgrades), `war3map.imp` (imports), `.mmp` (minimap
icons) or `wtg`/`wct` (GUI triggers). The codecs read and write all of these but `wtg`/`wct`, which stay raw until M6.

## World Editor's own data

World Editor relates to these files as the game relates to its FDF: they hold its interface, and the editor reads them
at run time from the player's archives, through the normal search order, as the game reads its own. Found in the
Battle.net 1.29.2 Legacy install (2026-12-03, `mpqtool ls`/`cat`); Reign of Chaos reads `War3.mpq` and
`War3Local.mpq`, The Frozen Throne `War3x.mpq` and `War3xLocal.mpq` over them.

| File | Archives | Holds | Drives |
|---|---|---|---|
| `UI\WorldEditStrings.txt` | `War3Local`, `War3x`, `War3xLocal` | 7,683 `WESTRING_*` texts in the install's language, 366 of them menu texts (`WESTRING_MENU_FILE` ...) | every menu, button, label, tooltip and message (M1 on) |
| `UI\WorldEditGameStrings.txt` | `War3Local`, `War3x`, `War3xLocal` | more `WESTRING_*` texts in the same `[WorldEditStrings]` section, such as tileset names (`WESTRING_LOCALE_*`), the destructables' names (all 194 `WESTRING_DEST_*` of 1.29.2's `War3xLocal`) and 27 doodads' (`WESTRING_DOOD_*`; the other 422 and the `WESTRING_EDITORSUFFIX_*` are in `WorldEditStrings.txt`) | read together with `WorldEditStrings.txt`, after it |
| `UI\WorldEditLayout.txt` | all four | 158 sections: position and size in pixels, from the top left of the window, of every dialog and its controls (`ScenarioDialog`, `MapPropsDialog`, `PrefsDialog`, `ObjectEditor`, `UnitPropertiesDialog`, `RegionPropsDialog`, `NewMapDialog`, `TilesetDialog`, `ImportManager`, `AIEditor`, `CampaignEditor` ...), and the shared `OKCancelButtons`, `StandardLabel`, `StandardEditBox` | every dialog's geometry (M1 on); each section has a `...Mac` variant from the Mac World Editor, which the editor does not use |
| `UI\WorldEditData.txt` | `War3`, `War3x` | `TileSets`, `TerrainLights`, `UnitLights`, `DoodadCategories`, `DestructibleCategories`, `SkyModels`, ambience and music lists, `LoadingScreens`, `PrologueScreens`, `ObjectEditorCategories`, `MapSizes`, `Palette`, `CliffBrushes`, `PathingBrushes`, `RegionBrushes`, `HeightBrushes`, `BrushShapes`, `BrushSizes00`/`01`, `TerrainCellRarity`, `MinimapGeneration`, `WorldEditColors`, `WorldEditArt`, `WorldEditSounds` | palettes, brushes, tilesets and map properties' choices (M2 to M4) |
| `Units\UnitMetaData.slk`, `AbilityMetaData.slk`, `AbilityBuffMetaData.slk`, `UpgradeMetaData.slk`, `DestructableMetaData.slk`, `MiscMetaData.slk`, `Doodads\DoodadMetaData.slk` | `War3`, `War3x` | one row per Object Editor field: `ID`, `field`, `slk`, `index`, `category`, `displayName` (a `WESTRING` key), `sort`, `type`, `minVal`, `maxVal`, `canBeEmpty`, `useHero`/`useUnit`/`useBuilding`/`useItem`, `version` (in `War3.mpq` too: [no edition mark](#object-editor)) and more | the Object Editor's fields, their order, editors and limits (M4) |
| `UI\UnitEditorData.txt` | `War3`, `War3x` | the choices of each field type (`attackType`, `armorType`, `moveType`, `targetList`, `unitRace` ...) | the Object Editor's drop-down lists (M4) |
| `UI\TriggerData.txt` | `War3`, `War3x` | `TriggerCategories`, `TriggerTypes`, `TriggerTypeDefaults`, `TriggerParams`, `TriggerEvents`, `TriggerConditions`, `TriggerActions`, `TriggerCalls`, `DefaultTriggerCategories`, `DefaultTriggers` | the Trigger Editor (M6) |
| `UI\TriggerStrings.txt` | `War3Local`, `War3x`, `War3xLocal` | the texts of every trigger function | the Trigger Editor (M6) |
| `Scripts\common.j`, `Scripts\Blizzard.j` | `War3`, `War3x` (the same files) | the natives, types, globals and Blizzard's functions a map script calls | the script check (M5) |
| `UI\AIEditorData.txt` | `War3`, `War3x` | `AIFunctions` | the AI Editor (later) |
| `ReplaceableTextures\WorldEditUI\*.blp` | `War3` (149), `War3x` (30) | toolbar icons (`Editor-Toolbar-NewMap` ... `Editor-Toolbar-Undo`, `ToolBar00` to `07`), palette and brush icons (`CliffBrush00` ...), trigger and Object Editor icons (`Actions-*`, `Editor-Trigger*`, `ObjectEditor-Custom*`), logos | every icon |

**What is not in the data.** The main window's arrangement (which menus there are and which commands each holds, the
toolbar's order, the tool palette, the minimap and the status bar) is World Editor's code. The editor writes that
structure as tables in C, each entry naming its text by `WESTRING` key and its icon by `WorldEditUI` file, from World
Editor 1.29.2 as it runs; never as English text or pixel constants.

**Rules,** as AGENTS.md gives them for the game's FDF: no dialog geometry in C, it comes from `WorldEditLayout.txt`
through a DDX schema table; no UI text in C, it comes from `WorldEditStrings.txt`, so a German install gets a German
editor; a missing file, section or key is logged to `stderr` once and never replaced by a guess. A feature World Editor
lacks (an enhancement) uses the same controls and keeps its own texts and positions in a shipped data file under
`games/warcraft-3/share/`, never mixed into World Editor's keys.

## Design

- **One codec per map file, shared with the game.** Each file gets a reader and a writer over one file-shaped struct,
  defined by a DDX schema table as AGENTS.md asks, in `games/warcraft-3/common/` next to `world_w3.c`. The game keeps
  using the readers; the editor adds the writers. A file the editor does not understand is kept byte for byte and
  saved back unchanged, so nothing is lost.
- **A map document.** The editor holds the decoded files in one document struct. Every edit is a command on that
  document, which gives undo and redo. Saving writes each changed file and repacks the archive with its listfile.
- **Versions stay.** A map keeps its own format versions (`w3i` 18 or 25, `w3e` 11, `doo` 8). A new map is a Frozen
  Throne `.w3x` in the 1.29.2 formats.
- **Code and module.** `games/warcraft-3/editor/` (its row is in AGENTS.md's layout table) builds `libeditor`, a
  module like `libgame` and `libmenu`: `openwarcraft3` loads it and talks to it through one function table each way
  (`editorImport_t`, `editorExport_t` in `client/editor.h`), as Quake 2 talks to `game.dll`. It draws the map with the
  renderer of the window it runs in (the engine hands it its `refExport_t`, as `maptool` uses `librenderer`), links
  `libshared` and `libsheet` (World Editor's INI files), and compiles the map codecs itself; `libjass` joins when the
  script (M5) needs it. It never reaches the server or the game module: test-play starts
  `openwarcraft3 -data <data> +map <saved map>` as a new process, so a crash in the game cannot cost unsaved edits.
  There is no second executable and no second setup ([Starting it](#starting-it-one-launcher)).
- **UI toolkit.** The game's UI draws Warcraft III's own FDF frames and has no tree views, property tables or text
  editors. The editor draws with [Nuklear](https://github.com/Immediate-Mode-UI/Nuklear): a single-header ANSI C
  immediate-mode toolkit with an SDL2 and OpenGL 3 backend, vendored as checked-in sources in its own `vendor/` folder
  like the other vendored code. Dear ImGui would do the same but brings C++ into a C-only build. Nuklear is only the
  drawing layer: it places each control where `WorldEditLayout.txt` puts it (`nk_layout_space`, pixel rectangles),
  with World Editor's texts and icons, styled like a Windows dialog, so the windows are World Editor's
  ([its data](#world-editors-own-data)). Controls Nuklear lacks, such as a tree with icons for the Object and Trigger
  Editors, are built once on top of it.
- **The viewport** is the game's renderer, as in `maptool`. Editing overlays (brush circle, selection boxes, region
  rectangles, the pathing view) are drawn by the editor on top, never by changing what the renderer reads from the game.

## Starting it: one launcher

Players and map makers start the same program the same way: [the launcher](first-run-setup.md)
(`client/cl_launcher.c`, run from `common/main.c` before any data is mounted) is the page every start shows. It grew
out of the first-run setup, which stays as its install chooser (`client/cl_setup.c`), and is laid out like the big
studios' launchers: the structure (a game page, one large Play button, the tool's button beside it, an edition picker,
settings, news), never Blizzard's app or its branding.

| Launcher part | Does | State |
|---|---|---|
| The install | The Warcraft III folder in use, with Change (the install list, folder picker, drop, in-game browser) | Built |
| Edition | Reign of Chaos or The Frozen Throne, remembered (`cl_launcher_expansion`) | Built |
| **Play** | Mounts the data and continues into the main menu in the same window | Built |
| **Editor** | Loads `libeditor` and continues into the editor in the same window; shown only when the module is present | Built: a `libeditor.dll`/`.so`/`.dylib` beside the program that exports `GetEditorAPI` shows it (`CL_EditorPresent`, `client/cl_editor_lib.c`); `CL_Launcher` returns `LAUNCH_EDITOR`, and `common/main.c` mounts the data and runs the editor (`CL_Editor`). Releases leave the module out until version 1 (decision 4), so players see no button yet |
| Update | The updater's state (`CL_UpdateStatus`) with Update, the download's progress, Restart | Built; the main menu's box is gone |
| What's new | The latest release's title and entries, with Release Notes | Built, from `update.json`'s `title` and `entries` ([updates.md](updates.md#whats-new)) |
| Settings | Video mode, fullscreen, "start the game directly" | Built. The notes come in English only; a language setting waits for translated notes |
| Quit | | Built |

- **Starting without it.** `-play` (and any `+map`, `+menu_*`, `+load`, `-connect` or `-data` start, as before)
  skips the launcher; **Start the game directly** in its settings does too, and `-launcher` brings it back.
  `-editor [map]` opens the editor directly, with the map when a game path follows (`-editor Maps\MyMap.w3x`); a copy
  without the module opens the launcher, which says there is no editor yet. The installer's Start menu gets "Open
  Work Work" (the launcher) and, when the editor ships, "Open Work Work Editor" (`-editor`); a Steam Deck
  non-Steam-game entry can use `-play`.
- **Steam Deck Game Mode** keeps the controller path (A, B, X, Y, Start, D-pad). The Editor button stays hidden
  there: the editor wants a mouse and keyboard, which Desktop Mode has.
- **One window, one renderer.** The launcher brings up the renderer once; Play keeps it (and reloads its start-up
  assets once the data is mounted, `CL_LauncherMounted`), so the game starts no second window and loads no art twice.
  Editor does the same: the editor draws in that window with that renderer.
- **Boundary.** The launcher is engine code and names no game rule; it shows what the editor module and the updater
  report through their function tables.

## Milestones

Each milestone ends with its tests in `make test` and a working editor build; later ones build on earlier ones.

| | Work | Done when |
|---|---|---|
| M0 | **Built**, [below](#m0-map-file-codecs-built): codecs for `w3i`, `w3e`, `doo`, `war3mapUnits.doo`, `w3r`, `w3c`, `w3s`, `wts`, `j`, `wpm`, `shd`, `imp`, `mmp` and the object files (`w3u`, `w3t`, `w3b`, `w3d`, `w3a`, `w3h`, `w3q`); the map document; save a map as a new archive | Every file of every generated fixture map reads and writes back byte-identical (`wc3_mapcodec.*`); `maptool -roundtrip` over the 337 maps of the 1.29.2 install does the same; a saved copy plays in `make test-wc3-map-launch` |
| M1 | **Built**: the launcher (above): the setup screen became the page every start shows, with Play, Editor, Update, What's new and Settings; `-play` and `-editor`. The editor shell behind its Editor button ([below](#m1-the-editor-shell-built)), its menus, toolbar, dialogs and messages from `WorldEditStrings.txt`, `WorldEditLayout.txt` and `WorldEditUI`: new map ([below](#new-map)), open, save, save as; the viewport with `maptool`'s camera; layer toggles (doodads, units, pathing, regions); undo and redo; test-play; [scripted control](#scripted-control) for agents and tests through `com_cmdfile` | Play reaches the main menu and Editor the editor in the same window, through the real event path (`launcher.*`, `editor.*` in `make test-commands`; the launcher also by controller, the editor by mouse and keyboard, and by a command file alone); a map opened and saved without edits is identical to the original (the codec maps, ROC and TFT); test-play starts it in the game with the right command line; every text and dialog place comes from each edition's World Editor files (fixture archives, ROC and TFT); a map File > New Map makes reads back byte for byte and, with a script pasted in, plays (`process_map_launch.newmap_*`) |
| M2 | **Begun** ([below](#m2-terrain-begun)): the terrain palette's height brushes (raise, lower, plateau, noise, smooth) with its shapes and sizes, and Apply Texture (the map's ground tiles and blight, each painted vertex drawing its cell from `TerrainCellRarity`), Apply Cliff (cliff layers, deep and shallow water, ramps) with the map's cliff types, a stroke as one undoable edit that lifts what stands on the ground, the renderer redrawing changed segments, the map's blight and the baked shadows; `wpm` rebuilt where an edit touches it, as World Editor builds it ([pathing](#pathing)); `shd` baked where an edit changes it, from the cliff and doodad models and the sun ([shadows](#shadows)); the Advanced menu's Modify Tileset, Replace Tiles and Replace Cliff Type ([Modify Tileset](#modify-tileset)) and Apply Texture's Boundary and Remove Boundary; the minimap (`war3mapMap.blp`, `MinimapGeneration`) and its icons (`mmp`) rebuilt when a changed map is saved ([minimap](#minimap)). Brushes, shapes and sizes from `WorldEditData.txt` (`HeightBrushes`, `CliffBrushes`, `BrushShapes`, `BrushSizes00`/`01`), tiles from `TileSets`, icons from `WorldEditUI` | Edited terrain plays in the game with matching pathing and shadows; brush operations have tests on the document |
| M3 | **Begun** ([below](#m3-placement-begun)): the Doodad palette (Layer menu, `DoodadCategories` and `DestructibleCategories` over `Doodads.slk` and `DestructableData.slk`, the map's tileset and edition) and placing doodads and destructables with World Editor's defaults, one undoable edit each with its pathing and shadows, checked against every retail map by `maptool -doodads`; placed doodads, destructables, units and items drawn as their models ([models in the viewport](#models-in-the-viewport)), checked by `maptool -models`; the Unit palette ([units and items](#units-and-items): the map's players and the neutrals, races and Melee or Campaign from `UnitData.slk`, `UnitUI.slk`, `UnitBalance.slk` and the profile files, items by level and class from `ItemData.slk`, the start location) and placing them with World Editor's defaults, one undoable edit each, a start location one per player with its `war3map.w3i` start, checked against every retail map by `maptool -units`; the Region and Camera palettes ([regions and cameras](#regions-and-cameras): drawing, moving, resizing and deleting regions, cameras made from the view and dragged, `RegionPropsDialog`, `ColorDialog` and `CameraPropsDialog`, each change one undoable edit), checked against every retail map by `maptool -regions` and `-cameras`; the properties dialogs of placed objects ([object properties](#object-properties): `UnitPropertiesDialog` and `DoodadPropsDialog`, owner, facing, life, mana, level and attributes, gold, waygate, colour, variation, scale, item drops read and kept, each OK one undoable edit; a changed owner and gold proven in the game by `make test-wc3-map-launch`). To come: the unit-creation functions of `war3map.j`, without which a World Editor map's placed or changed units do not play ([below](#object-properties)) | Placed objects appear in the game where they were put; footprints block pathing as in the game (units' and buildings' footprints are the game's: World Editor stamps none into `war3map.wpm`) |
| M4 | **Begun** ([below](#map-properties)): the Map Properties dialog from the Scenario menu, its pages from `MapPropsDialog`, `MP_*` and `FogControls` with the choices of `MapSizes`, `LoadingScreens`, `PrologueScreens`, `SoundEnvironment`, `Weather.slk` and `EnvironmentSounds.slk`, its texts edited in `war3map.wts`, one undoable edit; the [Object Editor](#object-editor) from the Module menu with its Units, Items, Destructables and Doodads tabs: every field of the `*MetaData.slk` tables by its World Editor label (`ObjectEditorCategories`, `displayName`) with the choices of `UnitEditorData.txt`, standard and custom objects in a tree, a field changed or reset, custom objects made, copied and deleted with World Editor's ids, each one undoable edit of `w3u`, `w3t`, `w3b` or `w3d` and `war3map.wts`, checked against every retail map by `maptool -objects`. To come: resizing the map; players, forces, tech tree and the rest of the scenario (`w3i`) in the `ScenarioDialog` layouts; the Abilities, Buffs/Effects and Upgrades tabs | A map saved with changed properties plays in the game (`process_map_launch.props*`); a custom unit made in the editor plays in the game with its changed fields; every field the metadata lists for ROC and TFT shows with its World Editor name |
| M5 | **Built** ([below](#m5-the-map-script-built)): the map's `war3map.j` in the Trigger Editor's window (Module menu, F4) with line numbers, a run of typing as one undoable edit; the check (`jass_check`, the VM's parser against the edition's `common.j` and `Blizzard.j`) on Validate Map Triggers, before a save and before test-play; errors at their line in `ScriptErrorDialog`, nothing saved or tested while they stand; `war3map.wtg` and `war3map.wct` kept, with a warning once. **TODO:** it stands in for M6's GUI Trigger Editor; World Editor's type checks | A map whose script was edited plays its triggers in the game (`process_map_launch.script*`); `maptool -script` passes all 374 maps of the 1.29.2 install |
| M6 | The GUI Trigger Editor: read and write `wtg` and `wct`, the categories, types, events, conditions and actions from `TriggerData.txt` with their texts from `TriggerStrings.txt` and icons from `WorldEditUI`, and generate `war3map.j` the way World Editor does | Every retail map's triggers round-trip and generate a script that plays like the original |

Until M6, a map whose triggers were made in World Editor's GUI keeps `wtg` and `wct` unchanged. Editing its JASS
directly in M5 is possible, but World Editor would write the script again from the GUI triggers the next time it saves
that map; the editor says so when such a map's script is changed.

## M0: map-file codecs (built)

Every map file the editor needs is read into one file-shaped struct and written back from it, byte for byte. Each file
is a DDX-style schema table (AGENTS.md) walked by one engine: the same walk reads the bytes into the struct and writes
them back, so a reader and its writer cannot disagree about a field.

| Code | What it holds |
|---|---|
| `games/warcraft-3/common/w3_codec.c`, `.h` | The grammar engine. An `mcField_t` row is a scalar, a string, an array (its count from a `uint32` on disk, one element, the rest of the file, the product of two fields, or a field already read), an optional trailing table (`MC_HAS`), a check (`MC_CHECK`: magic, supported version) or a custom production (`MC_CALL`). Rows can depend on a field of the file, the record or its parent. `MC_Walk` reads or writes, `MC_Release` frees |
| `games/warcraft-3/common/w3_mapfiles.c`, `.h` | One struct and one schema per file, the codec registry `w3_codecs[]` (archive name, alias, grammar, layout choice), `W3_DecodeFile`, `W3_EncodeFile`, `W3_FreeFile`, `W3_FileKind` |
| `games/warcraft-3/common/w3_mapdoc.c`, `.h` | The map document: `W3Map_Open` reads every file of an archive held in memory, `W3Map_Decode` decodes what a codec knows (`war3map.w3i` first), `W3Map_Save` writes a new archive behind the map's own HM3W header with a fresh `(listfile)`, `W3Map_RoundTrips` compares one file, `W3Map_Add` adds a file built in memory (encoded, then decoded again, as an opened map holds it) |
| `common/mpq.c` | `SFileCreateArchiveWithPrefix` (writes a header before the MPQ, offsets relative to the MPQ as Storm reads them) and `SFileCountFiles` (block-table files, named or not) |
| `tools/maptool.c` | `maptool -roundtrip <map> [-mpq <archive>] [-save <out>] [-v]`; `tools/oww.py roundtrip` runs it over every map of your `.wc3data` install ([tools](https://github.com/saschb2b/open-work-work/blob/dev/tools/README.md#maptool)) |

These are compiled into `libgame` and `libmenu` with the rest of `games/warcraft-3/common/`; `maptool` includes them
directly. The game still reads maps with its own readers in `common/world.c`; moving those onto the codecs is not part
of M0.

| File | Versions | Layout |
|---|---|---|
| `war3map.w3i` | formats 18, 25, 28 to 33 | game version and script language from 28, enemy priorities, modes and data version from 31, zoom from 32, minimum zoom from 33; the upgrade, tech, random unit and (25+) random item tables are each optional at the end |
| `war3map.w3e` | 11, 12 | 12 has 16-bit ground words |
| `war3map.doo` | 7 (RoC), 8 (TFT) | 8 adds drop tables; then special doodads. Reforged's 13 stays raw |
| `war3mapUnits.doo` | 7 and 8, subversions 9 and 11 | 11 adds the drop table and hero attributes. Random flag 0 carries a level word, 1 a group and position, 2 its own table; any other value carries nothing (see below) |
| `war3map.w3r` | 5 | |
| `war3map.w3c` | 0 | |
| `war3map.w3s` | 1 | versions 2 and 3 (1.31+) stay raw |
| `war3map.wts` | text | entries kept as exact text: lead (`STRING n`, comments, `{`), text, close; byte order mark (also UTF-8's re-encoded through CP1252 or CP1250, [Map Properties](#map-properties)), newlines and blank lines survive |
| `war3map.j`, `war3map.shd` | bytes | |
| `war3map.wpm` | 0 | |
| object files | 1, 2, 3 | 3 holds several sets per object; level and data pointer words in `w3a` and `w3q` always, in `w3d` from version 2 |
| `war3map.imp` | 1 | flags 5 and 8: under `war3mapImported\`, 10 and 13: the path as written |
| `war3map.mmp` | 0 | |

Every other file (`wtg`, `wct`, images, imports, misc text) is kept byte for byte. A file whose bytes do not fit its
grammar stays raw with the reason in its note and is saved as read. Bytes a grammar does not reach become the struct's
tail and are written back; none of the 337 retail maps has one, except text after the last `}` of a `wts`.

**Layouts the file does not record.** A map saved by 1.32 or later has a skin rawcode after each placement's scale
(`doo`, `war3mapUnits.doo`); 1.31 or later writes local pitch, yaw and roll for each camera (`w3c`). `W3_MapContext`
takes the saving game's version from the `w3i` (format 28+); the codec reads with the layout it implies and, when that
leaves bytes over or fails, keeps the other layout if it reads the file exactly. The same rule is in `common/world.c`
(`CM_SKIN_GAME_VERSION`).

**Saving.** `(listfile)` is written anew; `(attributes)` (CRCs and times of the old blocks) and `(signature)` no longer
match and are dropped. A map without a listfile is read through the well-known names and the names in
`war3map.imp`; files no name reaches cannot be carried over, and `maptool` reports how many.

**Checks.** `make test-wc3-engine` runs `wc3_mapcodec.*` in its RoC and TFT shards: every file of every map
test-assets generates (Transport, the launch maps, Launch-saved, MapOverlay, Human03, NightElfX04, and the codec maps
`Maps/Codec/RoC.w3m`, `TFT.w3x`, `F28.w3x`, `F31.w3x`, `F32.w3x`, `F33.w3x` from `tools/wc3fixturegen.py codec-*`, one
per `w3i` format with every field and layout set) round-trips, saves to an identical archive, and decodes its
authored fields; broken files stay raw; an HM3W header and an edit survive a save. test-assets writes
`Maps/Launch-saved.w3m` with `maptool -roundtrip -save` from Launch-direct, and `make test-wc3-map-launch` plays it.

**Retail result (2026-12-02).** `maptool -roundtrip` over the Battle.net 1.29.2 Legacy install: 337 maps, every file
back byte for byte and every saved copy identical, HM3W headers included. That is the 187 maps under `Maps/` and the
campaigns inside the archives: 44 Reign of Chaos maps in `War3Local.mpq`, 53 Frozen Throne maps in each of `War3x.mpq`
and `War3xLocal.mpq` (`War3.mpq` holds none). 89 have `w3i` format 18 and 248 format 25. `w3d` comes in version 1
without level words (the TFT campaign) and version 2 with them.

**Found on the way.** Retail `(4)Roundabout.w3x` gives its start locations and gold mines random flag 641 with no
data after it. `CM_ReadUnit` in `common/world.c` rejected any flag but -1 to 2 and stopped, so the game placed only
the first 2 of that map's 144 units, while the codec read all of them. The game's reader now follows the codec's rule
(any other flag carries nothing), tested on the codec fixture maps.

## M1: the editor shell (built)

`openwarcraft3 -editor [map]`, or the launcher's Editor button, opens the editor in the launcher's window: World
Editor's menu bar (File, Edit, View) and toolbar, the map through the game's renderer with overlays over it, and a
status bar. Every text, icon and dialog size comes from [World Editor's own data](#world-editors-own-data) in the
player's archives, so a German install shows a German editor; the shell is drawn in the colours of a Windows dialog.

![The editor with Echo Isles open in a German install: World Editor's menus and toolbar, the terrain, doodad markers in green and a unit marker in orange](images/editor-m1.jpg)

| Code | What it holds |
|---|---|
| `client/editor.h` | The module interface, `EDITOR_API_VERSION` 3 (2: `refExport_t` gained `UpdateMapFile`, [M2](#m2-terrain-begun); 3: the console's commands, [scripted control](#scripted-control)): `editorImport_t` (the window's `refExport_t`, file reads, the map list, loose and user map paths, cvars, `StartGame`, `AddCommand` to `InsertText`) and `editorExport_t` (`Init`, `Shutdown`, `Event`, `Frame`). The module exports only `GetEditorAPI` |
| `client/cl_editor_lib.c` | Finds the module beside the program (`SDL_GetBasePath()`, then its `../lib/`): `CL_EditorPresent` for the launcher, `CL_Editor` for `-editor` and the button. Kept apart so the launcher's tests decide whether a module is there |
| `client/cl_editor.c` | The host. `CL_EditorRun` fills the import, runs the `+` commands (`+screenshot`, `+com_frame_limit`) and the editor's frames at about 60 a second: window events, `com_cmdfile` or the command buffer once, the [scripted](#scripted-control) events, `re.BeginFrame`, `Frame`, `re.EndFrame`. `StartGame` is `CreateProcessW` with `CL_EditorCommandLine`'s quoting on Windows and `posix_spawn` elsewhere; `CL_EditorArgs` reads `-editor [map]` |
| `games/warcraft-3/editor/ed_main.c` | `GetEditorAPI`, SDL events into Nuklear input, the frame, the font (`fonts/NotoSans-Regular.ttf` with Latin, Greek and Cyrillic glyphs), the Windows colours, `Ed_Fail` |
| `ed_we.c` | World Editor's data: `UI\WorldEditStrings.txt` by `WESTRING` key, `UI\WorldEditLayout.txt` through a DDX schema |
| `ed_doc.c` | The document (`edDoc_t`): open, save, save as, test-play's copy, the history of edits |
| `ed_view.c` | The camera, the overlays, picking (the models first, then the markers) and dragging |
| `ed_ui.c` | The menus as a table of items with their shortcuts, the toolbar, the Open, Save As and save-changes dialogs, the status bar, test-play |
| `ed_gl.c`, `ed_nuklear.c`, `ed_nuklear.h` | Nuklear's SDL2 + OpenGL 3 backend in the renderer's context, Nuklear itself, its one configuration ([vendor/nuklear](https://github.com/saschb2b/open-work-work/blob/dev/vendor/nuklear/README.md)) |
| `shared/source/matrix4.c` | `Matrix4_fromViewAngles`, `Matrix4_fromViewQuat`, `Matrix4_sunLight`: the view and sun matrices the client, the MDX renderer, `maptool` and the editor share |

- **World Editor's strings.** `ed_we.c`'s `ed_string_keys` names one `WESTRING` key per text the shell shows
  (`edString_t`); `Ed_Text` returns it as World Editor shows it. `UI\WorldEditStrings.txt` comes from the edition's
  archives: `War3Local.mpq` in Reign of Chaos, `War3xLocal.mpq` in The Frozen Throne, whose file replaces the others
  whole. A value naming another key (`WESTRING_TOOLBAR_UNDO=WESTRING_MENU_UNDO`) is that key's, up to four deep; quotes
  around a value go (`"Ctrl+"`), and so do the `&` of menu mnemonics (`&&` is one `&`). A key the file lacks is logged
  and shows as the key itself. The strings the shell uses: `APPNAME`; `MENU_FILE`, `EDIT`, `VIEW`, `NEW`, `OPEN`,
  `SAVE`, `SAVEAS`, `TESTMAP`, `EXIT`, `UNDO`, `REDO`, `CLEAR`, `DOODADS`, `UNITS`, `PATHING`, `REGIONS`;
  `UNDO_TRANSLATE_` and `UNDO_DELETE_` `DOODAD`/`UNIT` (the Edit menu names the edit Undo takes back: "Rückgängig:
  Doodads löschen"); `TOOLBAR_NEW`, `OPEN`, `SAVE`, `UNDO`, `REDO`, `TESTMAP`; `OK`, `CANCEL`, `YES`, `NO`, `FILTER`,
  `SAVECHANGES`, `DOODADS`, `UNITS`; `HOTKEY_MOD_CONTROL` and `HOTKEY_DELETE` for the keys beside menu items ("STRG+Z");
  `ERROR_CANTOPEN`, `CANTLOAD`, `CANTSAVE`, `CANTEXECUTE`, `SYSTEMERROR`.
- **World Editor's layout.** `ed_layout_schema` reads `UI\WorldEditLayout.txt` (`War3.mpq`, `War3x.mpq`; pixels) with
  `Stb_IniDecode`, so libeditor links libsheet. The shell uses three sections, not their `...Mac` twins:
  `[StringDialog]` (`Dlg_Size` is the client area; `Msg_Pos`, `Msg_Size`, `Edit_Pos`, `Edit_Size`, and `MsgIncrement`,
  how far the field moves down below a message), `[OKCancelButtons]` (`OKC_Size`; `Left_Pos` for OK and `Right_Pos` for
  Cancel, measured from the client area's lower right) and `[StandardLabel]` (`Height`, a list row). A key it reads and
  the file lacks is logged and stays 0. Nuklear places each part at its pixels (`nk_layout_space`), with the window's
  padding and spacing at 0 and the title bar and border added around the client area.
- **The dialogs.** Save As is `[StringDialog]` without a message, titled with the File item's string less its dots.
  Open is `[StringDialog]` with `WESTRING_FILTER` as its message: the field filters the maps the game can start
  (`FS_ListMaps`) and is the path OK opens; a list `ED_LIST_H` (300) pixels high below it picks one, a double click
  opens it. World Editor opens maps with the system's file dialog, which `WorldEditLayout.txt` does not place, so the
  list's height is the shell's own. The save-changes question is World Editor's message box: titled `WESTRING_APPNAME`,
  "`WESTRING_SAVECHANGES` <map>?" at `Msg_Pos`, at least `Dlg_Size` wide, and Yes, No, Cancel, Yes as far left of No
  as OK is of Cancel.
- **The toolbar** is World Editor's, as far as the shell has the actions: New, Open, Save | Undo, Redo | Test Map, its
  icons the files `UI\WorldEditData.txt`'s `[WorldEditArt]` names (`ToolBarIcon_New`, `_Open`, `_Save`, `_Undo`,
  `_Redo`, `_TestMap`: `ReplaceableTextures\WorldEditUI\Editor-Toolbar-NewMap.blp`, `-OpenMap`, `-SaveMap`, `-Undo`,
  `-Redo` and `Editor-TestMap.blp` in 1.29.2, all in `War3.mpq`; a key the file lacks is logged and the button has no
  icon), loaded with `re.LoadTexture` and drawn with Nuklear through `re.GetTextureGLName`, which
  `refExport_t` gained for this, last so the members before it keep their offsets. A button shows its `WESTRING_TOOLBAR_`
  string while the pointer rests on it. A button is flat until the pointer is on it; while its action cannot run it is
  its icon alone, faded (`ED_TOOL_FADE`), as Windows greys a toolbar button. Menu items that cannot run, and the menu
  titles while a dialog is up, keep their face and show their text in Windows' grey (`Ed_Grey`).
- **Not in the data.** Which menus there are and what each holds, the toolbar's order and groups, the bars' heights
  and the Open list's height are World Editor's code; they are tables and `#define`s in `ed_ui.c` and `ed_local.h`,
  their texts and icons from the data. So are the colours (Windows 10's system colours) and the 13-pixel font, which
  `[StandardLabel]`'s 16-pixel rows and the 18-pixel fields hold with a 1-pixel field padding.
- **Opening.** A map inside the data's archives opens as well as a loose one. A decoded file that would not write
  back byte for byte stays raw (logged), so a save can never change it. A map needs a decoded `war3map.w3e`.
- **Saving.** Save writes the map's own disk file. A map inside an archive has none, so Save asks for a name: Save As
  takes a path below `Maps` and writes it into the user's folder (`FS_UserMapDiskPath`: `%APPDATA%\warcraft-3\Maps\`,
  `~/.local/share/warcraft-3/Maps/`), where the game finds it by that path. When every decoded file still encodes to
  the bytes it was read as (`Ed_Unchanged`), the save writes the archive exactly as read; otherwise `W3Map_Save` packs
  a new archive, which becomes the document's base for the next comparison. A map with files no name reaches saves
  only unchanged.
- **The status bar** shows on the left what went wrong last as World Editor's error and the path ("Datei kann nicht
  geöffnet werden. (Maps\X.w3x)"), with the detail in the log (`Ed_Fail`); an open or save that works clears it. On
  the right: the map's path, `*` when changed, and its doodads and units (`WESTRING_DOODADS`, `WESTRING_UNITS`).
- **Edits and the history.** An edit is a command (`edCmd_t`): a move with its old and new position, or a delete that
  holds the record while it is out of the file. The history keeps `ED_MAX_HISTORY` (256) of them: undo and redo walk
  it, a new edit ends the redo branch, the oldest is forgotten when it is full. The document remembers where in the
  history it was saved, so undoing back there makes it unchanged again; once that point has left the history, the map
  stays changed. M1's edits: drag a doodad's or unit's marker, Delete the selected one.
- **The viewport.** `tools/maptool.c`'s camera: 34 degrees down, 1650 units away, a 50 degree field of view. A drag on
  the map pans, the wheel zooms from 400 to 4000 units. The renderer draws the map's ground as the game does
  (`re.RegisterMap`, `re.RenderFrame`): terrain, cliffs, water. The view sets `RDF_NOFOG`: the renderer's fog of war
  is filled by the game's server, which the editor never runs, and the map draws black without it. The overlays are
  Nuklear shapes on a background canvas drawn after it, from the document: doodads (green) and units (orange) as
  markers, the selected one larger and white; pathing (`war3map.wpm`: unwalkable red, unbuildable blue, blight purple)
  as tinted runs on the ground; regions (`war3map.w3r`) outlined in their colour with their names, and since M3 the
  selected one white and the cameras (`war3map.w3c`) as markers with a line ([M3](#regions-and-cameras)). View toggles each;
  pathing starts off. Placed doodads, destructables and units are entities in the game, sent by its server, so M1
  drew them as markers; M3 draws their models from the document ([models in the viewport](#models-in-the-viewport)),
  and a marker stays only where no model loads.
- **Budgets.** The backend indexes vertices with 16 bits, so a frame draws at most `ED_MAX_MARKERS` (6000) markers and
  `ED_MAX_PATH_RUNS` (6000) pathing runs; the log says to zoom in when a frame first has more. Zoomed out, one run
  steps over several cells.
- **Test-play** (File > Test Map, Ctrl+F9) writes the document as it is to `Maps\Test\<name>` in the user's folder and
  starts `openwarcraft3 -data <data> -tft|-roc +map Maps\Test\<name>` as a process of its own: a `.w3x` always with
  `-tft`, a `.w3m` in the edition the editor runs. The document keeps its path and its unsaved state.
- **Keys.** Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+F9, Ctrl+Q (Exit), Ctrl+Z, Ctrl+Y, Delete; Escape deselects. **TODO:** World
  Editor's accelerator table is in its code, not its data; Ctrl+N is not compared.
- **Builds.** `make build` makes `build/lib/libeditor.dll`/`.so`, except with `GL_BACKEND=gles3`: the backend draws
  with desktop GL calls GLES lacks. A development build has the module, so its launcher shows Editor; releases leave it
  out until version 1 (decision 4; `dist-scripts/*/package.sh`, and the Flatpak lists its modules by name).
- **Checks.** `editor.*` in `make test-commands` runs the editor through `CL_EditorRun` with the module linked in. A
  step pushes clicks and keys through SDL's queue between frames; typed text goes to the module's `Event` directly,
  since sdl2-compat crashed on a queued `SDL_TEXTINPUT`. A stand-in for `ed_gl.c` keeps each frame's texts, marker
  squares, polygons and images, and a stand-in renderer has flat ground and textures that are names only. World
  Editor's files come from `build/editor-data/{War3,War3Local,War3x,War3xLocal}.mpq`, packed from
  `games/warcraft-3/tests/resources-src/EditorData/` and mounted as the game mounts them (`War3x*` only with
  `fs_expansion` 1). Their values are no retail file's ("Datei-R", `Dlg_Size=341,61`); the Reign of Chaos strings
  lack `WESTRING_MENU_REGIONS`, name one key from another and quote one value, and The Frozen Throne's base strings
  must never show. The archives are packed to `build/editor-data/`, not below `build/tests/`: the game mounts every
  `.mpq` below its data folder, and their strings would replace `tests.mpq`'s in the engine tests. Covered: the strings
  and layout of each edition; the toolbar's icons, faded while Undo or Redo cannot run, a tooltip and its Redo button;
  greyed menu items and titles; the Edit menu naming the edit; Save As and the save-changes question placed by each edition's layout; the
  codec maps `RoC.w3m` (opened by `-editor`'s map, saved as by keyboard) and `TFT.w3x` (File > Open, its filter and
  list, Save As, by mouse) saved byte for byte; undo, redo, the redo branch and a full history on the document; an
  undone edit saving byte for byte and a real one packing an archive that holds it; World Editor's errors on the
  status bar; dragging a marker, then Ctrl+Z and Ctrl+Y; the View toggles; test-play's arguments and copy; the
  save-changes question; `CL_EditorCommandLine`'s quoting and `CL_EditorArgs`. `launcher.editor_button_opens_the_editor`
  covers the button and `-editor` in the launcher.
- **Found on the way.** Four Nuklear behaviours. The click that opens a dialog also took the keyboard away from its
  name field in the same frame, so the field is focused in the first frame without a mouse press. With the pointer
  resting on the menu bar, Nuklear made the bar its active window every frame and left the dialog read-only, so typing
  went nowhere; the bars take no input while a dialog is up. And a middle-aligned label's rectangle is not its
  button's: Nuklear puts its top half the font's height above the button's middle and makes it half the button high.
  Last, Nuklear shows a disabled widget by scaling its colours by `disabled_factor`, which darkens its face and leaves
  black text black; the shell sets the factors to 1 and greys the text itself.

### New Map

File > New Map (`WESTRING_MENU_NEW`, Ctrl+N) and the toolbar's first button (`WESTRING_TOOLBAR_NEW`, `ToolBarIcon_New`
of `[WorldEditArt]`) ask the save-changes question when the open map has changed (Yes on a map without a file of its own
asks for a name first; Cancel stops there), then show World Editor 1.29.2's Create New Map dialog
(`WESTRING_CREATENEWLEVEL`). The dialog's Cancel changes nothing. OK builds the map (`W3_NewMap`), writes it as
`Maps\Test\<WESTRING_UNTITLED>.w3m` (`.w3x` in The Frozen Throne) in the user's folder, where the renderer reads it, and
opens it as an untitled document: its path is `Maps\<WESTRING_UNTITLED>` with no disk file, it is unchanged, its history
is empty. Save asks for a name as Save As does, suggesting that path, and writes the map into the user's `Maps` folder
byte for byte as OK made it. A failure is World Editor's error on the status bar and the dialog stays.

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

What OK writes, in World Editor's order behind a 512-byte HM3W header (the map's name, `war3map.w3i`'s flags and
player count):

| File | Contents |
|---|---|
| `war3map.w3e` | version 11; the size plus one vertex each way, its lower left corner at minus half its size (centred on the world's origin); every vertex at ground zero (`0x2000`) on the cliff level, tile and cliff type, its ground variation drawn by `[TerrainCellRarity]` and its cliff variation from 0 to 2; the map edge flag on each tile's lower left vertex outside the playable area; the water level `0x2000` dry, else over the cliff level |
| `war3map.w3i` | format 25, editor version 6060; flags `0x8814` (melee, masked areas partially visible, waves on cliff shores, item classification) and `0x4000` in The Frozen Throne; terrain fog 3000, 5000, 0.5, black; the margins with their playable area and camera bounds (`W3_CameraBounds`); one user player (Human, its start at the origin) and one force holding every player; the four optional tables, empty |
| `war3map.wts` | the texts as `TRIGSTR_001` to `006`: name, suggested players, description, author, player 1, force 1; CR LF CR LF after the last `}` |
| `war3map.doo`, `war3mapUnits.doo` | empty, version 8 subversion 11 |
| `war3map.w3r`, `war3map.w3c` | empty, versions 5 and 0 |
| `war3map.wpm`, `war3map.shd`, `war3mapMap.blp`, `war3map.mmp` | built from the terrain as a save of a changed map builds them ([pathing](#pathing), [shadows](#shadows), [minimap](#minimap)) |

**A new map has no script.** `war3map.j`, `war3map.wtg` and `war3map.wct` are not written: the game runs no
`config()` or `main()` for such a map, and Warcraft III 1.29.2 does not start it until it has a script. Module >
Trigger Editor (F4) on it adds an empty `war3map.j`, which leaves the map unchanged until something is typed or
pasted into it ([script](#script)); `maptool -script <map> -j <file> -save <out>` puts one in from outside. A save or
test-play of a map without a script logs one line naming the missing `war3map.j`. **TODO:** World Editor writes
`war3map.j` itself: its skeleton (globals, `InitGlobals`, the Melee Initialization trigger, `main`, `config`) around
the parts `W3_JassRewrite` writes from `war3map.w3i` (`w3_jassgen.c`, PR #88), once #88 is merged; `war3map.wtg` and
`war3map.wct` come with M6's GUI Trigger Editor.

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
| `ed_doc.c` | `Ed_OpenFile`: the map just written opened from its disk bytes at its game path; `Ed_Write` logs a missing `war3map.j` |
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

- **Checks.** In `make test-commands` (`test_editor_newmap.c`, 13,114 assertions in five tests), each in both
  editions: `editor.new_map_data_follows_the_edition` (the parts, strings and `[WorldEditMisc]`);
  `editor.new_map_builds_a_world_editor_map` (`W3_NewMap`'s files, terrain, flags, texts and refusals, every file
  back to its bytes through the codecs); `editor.new_map_by_mouse_opens_an_untitled_map` (File > New Map, the size
  menus changing the playable area and its name, a tile, Deep Water, cliff level 3, the random height field, OK; the
  map untitled, unchanged, its history empty, the renderer on the copy below `Maps\Test`; Ctrl+S and Save As writing
  those bytes); `editor.new_map_asks_to_save_changes_first` (Ctrl+N and the toolbar on a changed map: Cancel, No and
  the dialog's Cancel keep it, No and OK replace it with World Editor's choices); `editor.new_map_takes_a_pasted_script`
  (Ctrl+N, OK, F4 on a map without a script, a script typed in as one edit, Ctrl+S; the saved archive holds it). The
  fixture data gives Reign of Chaos `DefaultMapSize=64,32`, sizes 32 to 128 and tileset `L` (the second `[TileSets]`
  row), The Frozen Throne `32,64`, 32 to 96 and `N`, `[NewMapDialog]` numbers off retail's (`Dlg_Size=404,305` and
  `412,309`), `Editor-Toolbar-NewMap-R` and `-X`, and no `ShallowWater` in The Frozen Throne. test-assets writes
  `Maps/Launch-newmap.w3m` and `.w3x` with `maptool -newmap -save` from those archives, checks them with `maptool
  -roundtrip`, and puts in the script the test pastes (`tools/wc3fixturegen.py newmap-script`) with `maptool -script
  -j -save`; `process_map_launch.newmap_roc_plays` and `newmap_tft_plays` (`make test-wc3-map-launch`) launch them,
  their `config()` setting up player 1 and their `main()` asserting it. `wc3_mapcodec.*` round-trips both.
- **Not yet.** The script World Editor writes (above, after #88) and the trigger files (M6). **TODO**, not compared with
  maps World Editor 1.29.2's New Map makes (World Editor is not run here): the tile the dialog starts on and whether it
  keeps the last choices; the size menus' steps; the cliff level's start and range; the water palette (whether None is a
  button); the tile palette's layout; the cliff type for a tile no cliff type lays (`Lgrd`, `Ygsb`); the random height
  field and the water flag under the vertices it lifts; the flags; player 1's race and start; the editor version; the
  cliff variations; Ctrl+N.

## M2: terrain (begun)

The first parts of World Editor's terrain palette: Apply Texture, Apply Cliff with Cliff Type, and the height brushes;
and the Advanced menu's tile lists ([Modify Tileset](#modify-tileset)). The palette window stands at the window's
right below the toolbar while a map is open, titled `WESTRING_PALETTE_TERRAIN`, with icon buttons under
`WESTRING_BRUSH_TEXTURE`, `WESTRING_BRUSH_CLIFF`, `WESTRING_BRUSH_CLIFFTYPE`, `WESTRING_BRUSH_HEIGHT`,
`WESTRING_BRUSHSHAPE` and `WESTRING_BRUSHSIZE`, as many to a line
as the widest of `[HeightBrushes]`, `[BrushShapes]` and the size sections has (5 in retail), so the map's tiles and
Apply Cliff's eight brushes take two or more lines. **TODO:** World Editor 1.29.2's order of the sections is in its
own dialog resource, not in its data; this order is not compared. A brush (a height brush, a ground tile, Blight or a
cliff brush) stays chosen until it is clicked again or Escape puts it down; while one is chosen, a left press on the
map paints instead of selecting, and the vertices it would change are marked under the pointer.

![The terrain palette over Echo Isles in a German install: World Editor's five height brushes, the circle and square shapes and five sizes from its WorldEditData.txt, the chosen shape and size under its green SelectedButtonOverlay](images/editor-m2.jpg)

![The Death Sheep in a German install: Apply Texture shows the map's nine Cityscape tiles and Blight, each as its texture's upper-left cell, above the height brushes; the map's blight lies on the ground of Death Regeon](images/editor-m2-textures.jpg)

![A Lordaeron Summer test map made with Apply Cliff, drawn with a German install's data: a plateau one layer up with a ramp down its south side, a pillar two layers up, a grass cliff one layer up, and a pond of shallow water with deep water at its west end; Apply Cliff's eight brushes and Cliff Type's two cliffs in the palette](images/editor-m2-cliffs.jpg)

The renderer draws a map's terrain, and takes the editor's changes to it, only when the map's sides are whole
32-cell segments, so the 9 by 9 vertex test maps cannot be drawn. The picture above is a 33 by 33 vertex map built
for it, brushed by the editor's own code, saved and opened with `-editor`; it stays out of the repository.

| Code | What it holds |
|---|---|
| `ed_we.c` | `Ed_LoadData`: the palette, the cell rarities, Smooth's weights, `[MiscBrushes]` (`ed_misc`: Blight, Boundary, Remove Boundary and Apply Cliff's water and ramp), `[TileSets]` and Apply Cliff's buttons from `UI\WorldEditData.txt`; `Ed_LoadTiles` and `Ed_LoadCliffs`: every ground tile's and cliff type's name, picture and `convertTo` (the cliff type's `groundTile`) from `TerrainArt\Terrain.slk` and `TerrainArt\CliffTypes.slk`; all read while the strings file is still open, which `UI\WorldEditGameStrings.txt` follows; `Ed_LoadLayout`'s `ed_parts`: the tileset dialogs' parts |
| `ed_terrain.c` | The brushes on `war3map.w3e`'s vertices (heights, ground tiles, blight, the boundary, cliff layers and types, water, ramps), a stroke from press to release, `Ed_TerrainPush` (any vertex edit as one undoable command), the terrain edit's undo and redo, the marks under the pointer, the blight mask the view hands the renderer |
| `ed_tileset.c`, `ed_tileset.h` | The Advanced menu's dialogs: Modify Tileset with its revert question, Replace Tiles and Replace Cliff Type, their edits (`CMD_TILESET`, `CMD_REPLACE_TILES`, `CMD_REPLACE_CLIFFS`), `Ed_SetTileset`; the header holds the dialogs' parts (`edPart_t`) and `edTileset_t` |
| `ed_ui.c` | `Ed_Palette`, the palette window; `Ed_PaletteOpen`, Apply Texture's and Cliff Type's buttons for the map just opened; the Advanced menu; the Edit menu names a terrain edit `WESTRING_UNDO_TERRAIN_BRUSH` |
| `client/tr_public.h`, `renderer/r_main.c`, `games/warcraft-3/renderer/r_game.c` | `re.UpdateMapFile(name, data, size)`: a changed file of the drawn map, last in `refExport_t` so the members before it keep their offsets |
| `games/warcraft-3/renderer/w3m/r_war3map.c` | `_W3M_UpdateMapFile`: takes `war3map.w3e` only (anything else is refused, logged); `R_W3Retile`, the terrain built again for new tile lists |
| `games/warcraft-3/common/w3_pathing.c`, `w3_pathing.h` | [Pathing](#pathing): `war3map.wpm`'s cells from the terrain, the doodads and the game's tables; the editor and `maptool -pathing` build them; `W3_PathingTiles` takes new tile lists |
| `games/warcraft-3/common/w3_mapfiles.h` | `W3_InTileset`: a tile or cliff type id of a tileset, as Modify Tileset and `maptool -tileset` make a tileset's own lists |
| `games/warcraft-3/common/w3_shadow.c`, `w3_shadow.h` | [Shadows](#shadows): `war3map.shd`'s cells from the terrain, the cliff models and the shadow doodads, the sun and the tables (`W3_LoadShadowTables`); `W3_ReadMesh`, an MDX's triangles without the renderer; the editor and `maptool -shadows` bake them |
| `games/warcraft-3/editor/ed_path.c` | Which `wpm` cells an edit rebuilds and which `shd` cells it bakes, and the cells before and after it for undo and redo |
| `games/warcraft-3/common/w3_minimap.c`, `w3_minimap.h` | [Minimap](#minimap): `war3mapMap.blp`'s picture (`W3_BuildMinimap`) and `war3map.mmp`'s icons (`W3_BuildMinimapIcons`) from the terrain, the placements and the tables (`W3_LoadMinimapTables`, `W3_MinimapFor`); the editor and `maptool -minimap` build them |
| `games/warcraft-3/common/w3_blp.c`, `w3_blp.h` | `W3_ReadBLP` (BLP1 JPEG through `stb_image`, or paletted) and `W3_WriteBLPJpeg`, a baseline JPEG encoder writing the BLP1 World Editor writes |
| `games/warcraft-3/editor/ed_minimap.c`, `ed_minimap.h` | `Ed_Minimap`: on save, the changed map's picture and icons built again in the document; `Ed_FreeMinimap` |
| `games/warcraft-3/common/w3_mapdoc.c` | `W3Map_Changed`: a decoded file no longer encodes to the bytes it was read as (save's unchanged check and the minimap's) |
| `tools/maptool_minimap.inc` | `maptool -minimap`: the rebuilt picture against the map's per band, the icons record by record; `-save` writes the picture or the map with both rebuilt |

- **The data.** `[HeightBrushes]`, `[BrushShapes]`, `[BrushSizes00]` (the circle's) and `[BrushSizes01]` (the
  square's) in `UI\WorldEditData.txt` (`War3.mpq`; `War3x.mpq`'s replaces it whole), rows `0=` up to the first
  missing one, at most `ED_PALETTE_ROWS` (19, Apply Texture's 16 tiles and its three `[MiscBrushes]` rows). A row is
  `WESTRING_KEY,icon`: the key's string is the button's tooltip, the icon a `ReplaceableTextures\WorldEditUI` image
  named without its extension (`HeightBrush00`), which `re.LoadTexture` finds as `.blp`. Retail 1.29.2's rows: Raise `HeightBrush00`, Lower `04`, Plateau `01`, Noise `03`,
  Smooth `02`; shapes circle `TextureBrush03` and square `SquareSizeBrush03`; sizes `WESTRING_1`, `2`, `3`, `5`, `8`
  with `TextureBrush00`, `01`, `02`, `04`, `07` (circle) and `SquareSizeBrush00` to `07` (square). The row's place in
  `[HeightBrushes]` is the brush's action (`edBrush_t`), as World Editor's code gives it. A size row's size is the
  number in its key (`WESTRING_5` is 5): the data names it nowhere else (TODO in `ed_we.c`). A size past
  `ED_MAX_BRUSH` (16) is cut to it, logged; `[BrushShapes]` rows past the two that have sizes are dropped, logged.
  `[Palette]` `ButtonSize_Medium` (24) is the button's side, `[WorldEditColors]` `SelectedButtonOverlay`
  (`96,0,255,0`: alpha, red, green, blue) is drawn over the chosen buttons. What the file lacks is logged and stays 0.
- **The brushes.** A size counts vertices across: an odd size centres on the vertex nearest the pointer, an even one
  on the nearest cell's middle; the circle leaves out the vertices farther from its centre than half its size. Each
  application weighs a vertex `1 - (d / (size / 2 + 0.5))^2` by its distance `d` from the centre (the square measures
  `d` along the larger axis). Raise and Lower move a vertex `ED_RAISE_STEP` (64 raw, 16 world units) times its weight;
  Plateau sets it to the height of the vertex nearest the press; Noise moves it up to `ED_NOISE_STEP` (48 raw) either
  way. Smooth follows `[WorldEditMisc]`, whose comment gives the rule: the new height is `w1 * oldZ + w2 * avgZ`, `avgZ`
  the average of the neighbouring vertices, with `SmoothBrushWeightsNormal=0.80,0.20` and, while Shift is held,
  `SmoothBrushWeightsReverse=1.00,0.05` (the same in both editions). The editor counts heights from ground zero
  (`0x2000` raw), averages the eight neighbours that are on the map as they were before this application, and applies
  it to every vertex under the brush without the fall-off; without weights in the data Smooth changes nothing (logged).
  **TODO:** whether "neighbouring" means the eight or the four, whether the cliff layer counts in Z, and where Z is
  counted from (which matters to the reverse pair only, whose weights do not sum to 1) are not compared with World
  Editor 1.29.2. Heights stay within `ED_HEIGHT_MIN` and `ED_HEIGHT_MAX` (0 to 0x3FFF raw). Only the height (a vertex's
  first two bytes in version 11 and 12) changes; cliff layers and flags do not. **TODO:** the step sizes, the fall-off,
  the tick and the height range are the editor's own; World Editor 1.29.2 has not been measured for them. Compare one
  stroke there and here vertex by vertex and replace them.
- **Apply Texture.** Its buttons are the open map's ground tiles in `war3map.w3e`'s order, at most `ED_MAX_TILES`
  (16, the four ground bits of version 11; a version 12 map's further tiles are logged and left out), then
  `[MiscBrushes]` `Blight=WESTRING_BLIGHT,TerrainArt\Blight\Lords_Blight`, Boundary and Remove Boundary (below), each
  when the data has it. A tile's tooltip is its `TerrainArt\Terrain.slk` `name` string (`WESTRING_TILE_DIRT`), its
  picture the upper-left cell of its texture `dir\file` (`TerrainArt\LordaeronSummer\Lords_Dirt`), a quarter of the texture's height square; a tile the table
  lacks shows its id and no picture (logged). Painting a tile sets each vertex under the brush to that ground tile and
  takes its blight flag away; a vertex that was another tile draws its ground variation from `[TerrainCellRarity]`:
  ids `00` to `15` are an extended texture's extra cells, `16` the original lower right and `17` the original upper
  left (`r_war3map_utils.c`'s `SetTileUV` reads them so), each with a weight "normalized by their sum" (retail: 85 for
  `16`, `17`, `00`, `04`, `08`, `12`; 10 for `01`, `05`, `09`, `13`; 4 for `02`, `06`, `10`, `14`; 1 for `03`, `07`,
  `11`, `15`; the cells of the 1.29.2 maps come in these proportions). A vertex that already had the tile keeps its
  cell, so a held brush does not reshuffle what it painted. Blight sets the vertex's blight flag (`0x20` of the ground
  byte in version 11, `0x80` of the ground word in 12) and leaves its tile. A texture stroke paints at the press and
  wherever the pointer moves, besides the tick, and ends as the height brushes' do (one `CMD_TERRAIN` edit; the
  pathing around it rebuilt from the tile's `Terrain.slk` flags and the blight). **TODO:** whether World Editor 1.29.2
  draws a new cell when a tile is painted over itself, and whether a tile takes blight away, is not compared; the maps
  show only the cells' frequencies. `[TileSets]` also names a blight texture per tileset, which World Editor may show
  on the Blight button instead of `[MiscBrushes]`' one.
- **Boundary.** `[MiscBrushes]` `Nothing=WESTRING_NOTHINGTILE,ReplaceableTextures\WorldEditUI\BoundaryPlace` and
  `Unnothing=WESTRING_REMOVENOTHINGTILE,ReplaceableTextures\WorldEditUI\BoundaryRemove` (1.29.2, both editions alike;
  "Boundary" and "Remove Boundary") are Apply Texture's last buttons, after Blight: the data puts them among the
  texture brushes, and their keys name a tile ("nothing tile"). Boundary sets each vertex's boundary flag (`0x80` of
  the ground byte in version 11, `0x200` of the ground word in 12), Remove Boundary clears it; the tile, blight and
  variation stay. A stroke rebuilds the pathing around it: a tile whose south-west corner is boundary is `0xCE`,
  closed to walking, flying and building, as in the 1.29.2 maps ([pathing](#pathing)). Of the 187 maps, 30 have
  boundary vertices (`maptool -tileset` counts them): most lie outside the playable area (`war3map.w3i`'s margins;
  `(4)LostTemple` 10,282, 15 of them inside), but 25 maps have some inside and a few fence off ground with them
  (`(4)Predators` 9,405 of 10,372, `(6)Demon'sCrossing` 1,948, `(8)RockQuarry` 1,026, `(6)GnollWood` 319,
  `(4)WarChasers` 228). The camera bounds in `war3map.w3i` do not follow them. The renderer draws boundary ground as
  any other. **TODO:** whether World Editor 1.29.2 marks the boundary in its viewport, where in its palette it shows
  the two buttons (the data says only that they are `[MiscBrushes]`), and whether a tile or Blight takes the boundary
  away (here neither), are not compared.
- **Apply Cliff.** Its buttons are `[CliffBrushes]`' rows, then `[MiscBrushes]` `DeepWater`, `ShallowWater` and
  `Ramp`. Retail 1.29.2 (the same in both archives): Decrease Two `CliffBrush07`, Decrease One `06`, Same Level `02`,
  Increase One `03`, Increase Two `04`, Deep Water `CliffBrush00`, Shallow Water `01`, Ramp `RampBrush00`.
  `[CliffBrushes]`' rows are the layer brushes in row order, as their texts name them (`WESTRING_DECTWO` to
  `WESTRING_INCTWO`); rows past the five are cut and a missing `[MiscBrushes]` row is left out, both logged. A vertex keeps its cliff layer in the low
  four bits of its cliff byte (`ED_MAX_LAYER` 15; layer 2 is ground zero) and its cliff type, an index into
  `war3map.w3e`'s cliff list, in the high four. The rules, read off the 187 maps of the 1.29.2 install:
  - A layer brush gives each vertex under it the layer of the vertex nearest the press moved by its step, within 0
    and 15, the Cliff Type chosen and no ramp flag. The heights stay: no map's cliff edit shows a height change, and
    the layer alone moves the ground (a layer is `TILE_SIZE`, 128 units).
  - No cell of any map has corners more than `ED_LAYER_SPAN` (2) layers apart; cliff models exist for 0, 1 and 2
    (configurations `A`, `B`, `C`). After a cliff or water brush, a vertex `d` vertices away (rows or columns,
    whichever is more) from the nearest one the brush changed keeps its layer within `2d` of the brush's layer, which
    keeps the rule with the least change. **TODO:** whether World Editor moves the vertices around so, or stops the
    brush, is not compared.
  - A water surface lies at a layer's ground: water level `0x2000` for layer 2, `0x200` more for each layer up. Shallow
    water's ground lies one layer under it, deep water's two (with Lordaeron's `LSha` height -0.7, 38.4 and 166.4 units
    deep: the pathing's shallow and deep, [below](#pathing)). So Shallow Water and Deep Water lower the ground one and
    two layers under the layer pressed on, set the water flag (`0x40` of the ground byte in version 11, `0x100` in 12)
    and give the surface of the layer pressed on; the dry vertices in the ring around the brush take the same level,
    as 96% of the maps' dry vertices next to water have their water's. **TODO:** whether a cliff brush takes water away
    from the ground it raises, which layer counts as pressed when a stroke begins on water (here the vertex's), and
    which vertices around a stroke take the level, are not compared.
  - Every ramp of the maps is three vertices deep across a one-layer cliff: the foot (on the lower layer, which the
    renderer lifts half a layer, `W3E_RampMidpoint`), the vertex below it and the one above it on the upper layer, all
    three flagged (`0x10` of the ground byte, `0x40` in version 12), and as wide as the brush was (3 to 15 vertices,
    most 5 to 8). Ramp flags each vertex under the brush that is such a foot, with its two neighbours; where there is
    no one-layer cliff it changes nothing. A layer brush over a ramp takes the ramp away. **TODO:** how World Editor
    takes a ramp away, and a foot on two sides at a cliff's corner (two ramps here), are not compared.
  - Nibble 15 (`BZ_WC3_NO_CLIFF_TEXTURE`) is no cliff type; the renderer then searches the vertices around.
- **Cliff Type.** Its buttons are the open map's cliff types in `war3map.w3e`'s order, at most 15, each named by
  `TerrainArt\CliffTypes.slk`'s `name` string (`WESTRING_CLIFF_CLdi`) and drawn as its `groundTile`'s texture cell, as
  Apply Texture draws that tile; a type the table lacks shows its id, a row without a name or a known `groundTile` is
  logged. The first is chosen when a map opens; the cliff and water brushes give the chosen one. On a map without cliff
  types the vertices keep theirs. **TODO:** World Editor's Cliff Type pictures, and whether Apply Cliff paints the
  type's `groundTile` onto the ground, are not compared; the renderer lays it on cliff cells as it draws them, so a
  grass cliff raised on dirt shows grass with hard edges beside it.
- **A stroke.** The press keeps a copy of every vertex and applies the brush once; while the button is down it applies
  again every `ED_BRUSH_TICK` (100 ms) where the pointer is (`Ed_BrushFrame`, from the frame's `Ed_ViewFrame`); a
  texture or cliff brush also applies wherever the pointer moves, and a cliff brush keeps the layer of its press for the
  whole stroke, so holding it changes nothing more. Let
  go, the rectangle of vertices that differ from the copy (the layers a cliff brush moved around it included) becomes
  one `CMD_TERRAIN` edit holding them before and after,
  so undo and redo restore every byte. The doodads and units whose ground moved (the ground between a cell's four
  vertices, as the game decodes a vertex: height, cliff layer, `HEIGHT_COR`) move up or down with it, and the edit
  keeps each one's z before and after; the game spawns a doodad at the z `war3map.doo` stores, so a raised hill would
  bury it otherwise. **TODO:** whether World Editor 1.29.2 moves placed doodads and units with the ground has not been
  checked. A save holds the new heights and z; a stroke undone saves the map as read.
- **The renderer.** After each application and each undo or redo, the editor encodes `war3map.w3e` and hands it to
  `re.UpdateMapFile`. The renderer refuses a file whose version, size or corner differs (logged), or a map whose sides
  are not whole 32-cell segments (every World Editor map size is); new tile lists build the whole terrain again
  ([Modify Tileset](#modify-tileset)); otherwise it decodes the vertices, marks ramp midpoints as a map load does,
  compares each vertex with the one it has and marks the changed ones' segments dirty, so only those rebuild (ground, cliffs, water); the camera height map and the shore waves (from
  `war3map.w3i`'s flags, read when the map registered) are rebuilt.
- **Blight in the viewport.** The renderer draws blight from the view's `terrain_mask`, which a game fills from its
  server's blight; the editor fills it from the vertices' blight flags, one cell of `TILE_SIZE` per vertex from the
  map's corner (`ed.doc.blight`), with a new generation after every change, so a map's blight shows as it is painted.
  Before, the editor drew no blight at all. The blight texture is the tileset's, as the renderer loads it for any map.
- **The pathing.** A stroke rebuilds the `war3map.wpm` cells its vertices decide, as [below](#pathing).
- **The shadows.** A stroke bakes the `war3map.shd` cells its vertices can shade, as [below](#shadows).
- **The minimap.** Saving a map a stroke changed draws its `war3mapMap.blp` and `war3map.mmp` again, as
  [below](#minimap).
- **Not yet.** The brushes' measurements against World Editor 1.29.2 (the TODOs above and in
  [Modify Tileset](#modify-tileset)) are the next parts.
- **Checks.** `editor.terrain_palette_follows_the_edition`, `editor.height_brushes_shape_the_vertices`,
  `editor.a_terrain_stroke_is_one_edit_with_what_stands_on_it`, `editor.paints_terrain_by_mouse_from_the_palette`,
  `editor.apply_texture_shows_the_maps_tiles`, `editor.texture_brushes_paint_tiles_and_blight`,
  `editor.a_texture_stroke_is_one_edit_with_its_pathing` and `editor.paints_textures_by_mouse_from_the_palette` in
  `make test-commands` (`games/warcraft-3/tests/test_editor_terrain.c`, sharing `test_editor.c`'s hand through
  `test_editor.h`). The fixture `WorldEditData.txt` of each edition has its own icons, sizes, button size, colour,
  cell rarities (Reign of Chaos draws only `03`, `16` and `17`, 1 : 2 : 5; The Frozen Throne only `09`, its `17`
  missing) and Smooth weights (0.70/0.30 and 1.00/0.10; 0.50/0.50 and 0.90/0.20); the Reign of Chaos one names a size
  past the limit through a key the strings lack and has a Blight row, The Frozen Throne one none; both have Boundary
  and Remove Boundary with their own icons. The fixture `Terrain.slk` of each edition names `Ldrt` and `Lgrs`, The
  Frozen Throne's with its own grass texture, and the tiles [Modify Tileset](#modify-tileset)'s tests take. The height
  brushes paint the codec maps' 5 by 5 vertices (version 11, and 12 for `F33.w3x`), the textures the pathing map's 9
  by 9 (and `F33.w3x`); the stand-in renderer keeps the last `UpdateMapFile`, the last view's blight mask, and gives
  terrain textures a size so a button's cell can be checked.
  Apply Cliff: `editor.apply_cliff_follows_the_edition`, `editor.cliff_brushes_set_layers_and_settle`,
  `editor.water_brushes_flood_below_the_layer_pressed`, `editor.ramp_brush_joins_the_layers_of_a_cliff`,
  `editor.a_cliff_stroke_is_one_edit_with_what_stands_on_it` and `editor.raises_cliffs_by_mouse_from_the_palette`
  (`test_editor_cliff.c`) on the pathing map, whose fixture lists the cliff types `CLdi` and `CLgr`. Reign of Chaos'
  `WorldEditData.txt` has the five layer rows and Ramp, Deep Water and Shallow Water; The Frozen Throne's a sixth layer
  row (cut) and no Shallow Water, so Ramp is its seventh button. The fixture `CliffTypes.slk` gives `CLdi` the ground
  tile `Ldrt` and `CLgr` `Lgrs` in Reign of Chaos, the other way round in The Frozen Throne. Turning off the settling,
  the shore or the ramp's neighbours makes the tests fail.
  `renderer_terrain.map_editor_terrain_update_marks_only_changed_segments` in `make test-renderer-model` (Linux) covers
  the renderer's side: an unchanged file marks nothing, a changed vertex marks its segment, a seam vertex both, a new
  ramp its midpoint, and another size, a short file or another file name is refused.
  Boundary: `editor.boundary_brushes_close_the_tiles_they_mark` (`test_editor_tileset.c`, both editions and version
  12): the flag alone changes, a stroke closes the tile it marks (`0xCE`) and opens the one it clears, undo puts every
  byte and cell back.

### Modify Tileset

World Editor's Advanced menu (`WESTRING_MENU_ADVANCED`) holds, as far as the editor has them and in their
`WorldEditStrings.txt` order, `WESTRING_MENU_MODTILESET`, `WESTRING_MENU_REPLACETILES` and
`WESTRING_MENU_REPLACECLIFFTYPE`. They change `war3map.w3e`'s tile lists (its base tileset letter, custom flag, ground
tiles and cliff types) and the vertices that name them; `ed_tileset.c` holds them.

![Modify Tileset over Twisted Meadows in a German install: the base tileset's menu on Lordaeron Summer, the map's tiles with the cliff tiles outlined red, Use custom tileset on and Northrend's tiles under the additional textures, every part where UI\WorldEditLayout.txt's TilesetDialog puts it](images/editor-m2-tileset.jpg)

![Twisted Meadows after Modify Tileset took Northrend: each tile on the ground became its Terrain.slk convertTo counterpart, and the viewport draws the map with Northrend's textures, cliffs and water](images/editor-m2-tileset-northrend.jpg)

- **The data.** `UI\WorldEditLayout.txt`'s `[TilesetDialog]`, `[ReplaceTilesDialog]` and `[ReplaceCliffTypeDialog]`
  place every part (`<Part>_Pos` and `<Part>_Size`, `ed_we.c`'s `ed_parts`); `UseCustom` and `SwapCheck` have a
  position only, so a checkbox is as wide as its text and box (`ED_CHECK_W`, 24 pixels) and a label high.
  `UI\WorldEditData.txt`'s `[TileSets]` lists the base tilesets, `L=WESTRING_LOCALE_LORDAERON_SUMMER,<blight texture>`,
  in the menus' order (1.29.2 has 18 rows; `//#LINENOBETA` and commented rows are passed over; the INI cache keeps no
  order, so the section is read from the text). Their names are in `UI\WorldEditGameStrings.txt`, the strings World
  Editor shares with the game, which the editor reads after `WorldEditStrings.txt` as one text. A tileset's own lists
  are the `TerrainArt\Terrain.slk` tiles whose id begins with its letter and the `TerrainArt\CliffTypes.slk` cliff
  types whose id's second letter it is, in the tables' order (`W3_InTileset`). `Terrain.slk`'s `convertTo` gives a
  tile's counterparts in the other tilesets (`Ldrt` lists `Fdrt`, `Wdrt` and more; at most `ED_CONVERTS`, 20; 1.29.2's
  longest has 16), `CliffTypes.slk`'s `groundTile` the tile a cliff type lays: a cliff tile.
- **Modify Tileset** (`WESTRING_MODIFYTEXTURES`) is `Dlg_Size` large with Use custom tileset
  (`WESTRING_MODTEX_USECUSTOM`) on and `DlgNoExtra_Size` without the additional textures. Its parts:
  - The base tileset's menu (`WESTRING_MODTEX_BASETILESET`). Picking another tileset makes the lists that tileset's
    own; each tile the vertices stand on becomes the first of its `convertTo` ids in the new tileset, each cliff type
    the new tileset's one whose ground tile is its own ground tile's counterpart; one with no counterpart takes the
    list's first, logged. A tileset whose tables give it no tile or no cliff type is not taken, logged.
  - The base palette: the lists' ground tiles, each its texture's upper-left cell as Apply Texture draws it, the chosen
    one overlaid and named above them, the cliff tiles outlined red (`WESTRING_MODTEX_CLIFFNOTE`: "Cliff tiles (red)
    may not be added, removed, or replaced"; the colour is World Editor's code's, not its data's). With Use custom
    tileset on, Shift Left and Shift Right move the chosen tile in the list (the vertices keep their tiles), Remove Tile
    takes it out (not a cliff tile, not the last) and its vertices take the list's first. Space used and space left
    count tiles of `ED_MAX_TILES` (16).
  - Additional textures (`WESTRING_MODTEX_ADDITIONALTEX`, custom only): a menu of `[TileSets]` and that tileset's own
    tiles. Add Tile puts the chosen one at the list's end, Replace Tile in the chosen base tile's place, whose vertices
    then stand on it; neither takes a cliff tile or a tile the list has, and Add Tile no seventeenth.
  - Turning Use custom tileset off with lists that are not the base tileset's own asks
    `WESTRING_WARNING_REVERTINGTILESET` in `[StringDialog]`'s size: Yes makes them its own (as picking the tileset
    does), No keeps the custom tileset.
  - OK makes the changes one edit (`CMD_TILESET`, `WESTRING_UNDO_MODIFY_TILESET` in the Edit menu): every vertex takes
    its tile's and cliff type's new place, `war3map.w3e` the lists, letter and custom flag, `war3map.w3i` the letter
    (`ground`; a map keeping `w3i` raw keeps its letter, logged), the whole map's pathing is rebuilt from the new
    tiles' `Terrain.slk` flags and water, Apply Texture and Cliff Type show the new lists, and the Doodad palette
    ([M3](#m3-placement-begun)) the new tileset's objects. OK on the lists as the map has them is no edit; Cancel drops the changes. Undo and redo put the vertices, lists, letter and pathing back.
    A map listing more than `W3_MAX_GROUNDS` (64) tiles or cliff types is not opened in the dialog (a message).
- **Replace Tiles** (`WESTRING_REPLACE_TILES`) and **Replace Cliff Type** (`WESTRING_REPLACE_CLIFFTYPE`): an old and a
  new of the map's tiles (cliff types) in two menus, named as the palette names them, and Swap (`..._SWAP`). OK moves
  every vertex on the old one to the new one, with Swap every one on the new one to the old; the vertices keep their
  variations. One edit (`CMD_REPLACE_TILES`, `CMD_REPLACE_CLIFFS`; `WESTRING_UNDO_REPLACE_TILES`, `..._CLIFFTYPE`) that
  rebuilds the pathing where vertices changed, unless none did.
- **The renderer.** `re.UpdateMapFile` takes a `war3map.w3e` with another tileset or other tile lists and builds the
  terrain again whole as at registration (`R_W3Retile`): a new tileset's archive, Blight texture and water style, the
  segments, cliffs, ground layers, shore waves and camera heights. The renderer has no light per tileset, so nothing
  else follows. Another version, size or corner is still refused (logged).
- **The 1.29.2 maps** (`maptool -tileset` over the 187 below the install's `Maps` folder, with `War3x.mpq`'s tables
  over `War3.mpq`'s): every map's `war3map.w3e` letter is its `war3map.w3i` letter. 149 of the 166 without the custom
  flag hold exactly their tileset's own lists; the other 17 add cliff types (`(2)HillsOfGlory`'s `CLno`) or a tile
  (`(3)Nighthaven`'s `CAc2`), and `FrozenThrone\(4)TurtleRock` lists 17 cliff types, more than a vertex's four bits
  name. Of the 21 with the flag, 20 hold other lists. The maps hold 6 to 11 ground tiles, none near 16, and 1 to 3
  cliff types but TurtleRock. In 10 maps a cliff type lays a tile the map does not list (TurtleRock 15 of them, the
  others one). Lordaeron Summer (39 maps), Ashenvale and Barrens (23 each) and Sunken Ruins (17) are the most used.
- **TODO**, not compared with World Editor 1.29.2: what a new base tileset does to a custom tileset's own tiles (here
  the lists become the new tileset's) and to a tile without a counterpart (here the list's first); which tile a removed
  tile's vertices take (here the first); which buttons it greys when (here what the cliff note and the 16 tiles
  forbid); whether the additional palette lists a tileset's tiles or all, and how it counts the texture space (here one
  of 16 per tile); whether a palette's title stands above its buttons (`BasePalTitle`, `ExtraPalTitle`); whether
  Replace Tiles keeps variations and Replace Cliff Type repaints the ground under the cliffs (here no); whether it
  rebuilds the whole map's pathing (here yes); when it sets the custom flag, as 17 maps hold lists other than their
  tileset's own without it.

```bash
build/bin/maptool -tileset "Maps/(2)HillsOfGlory.w3m" -data War3.mpq -data War3x.mpq -v   # map's lists, tileset's own
```

Checks: `editor.tileset_data_follows_the_edition`, `editor.modify_tileset_changes_the_base_tileset`,
`editor.modify_tileset_edits_a_custom_tileset` and `editor.replaces_tiles_and_cliff_types_by_mouse`
(`games/warcraft-3/tests/test_editor_tileset.c`, by mouse in both editions) on the pathing map, whose undo puts every
vertex, list and cell back and whose save holds the new lists. The fixture `[TileSets]` lists Northrend, Lordaeron
Summer and Sunken Ruins (with a `//#LINENOBETA` line and a commented row) in Reign of Chaos and Lordaeron Summer and
Northrend in The Frozen Throne, each named from its own `WorldEditGameStrings.txt`; `Terrain.slk` adds `Lrok`, `Ndrt`
and `Nsnw` (snow, unwalkable in Reign of Chaos only, so the rebuilt pathing tells the editions apart) with `convertTo`
chains, `CliffTypes.slk` `CNdi` on `Ndrt`; each edition's `WorldEditLayout.txt` and strings give the three dialogs
their own sizes and texts. The texts are short: Nuklear cuts a text to its widget, and a test finds a button by its
text. `renderer_terrain.map_editor_tile_list_change_rebuilds_the_terrain` in `make test-renderer-model` (Linux): new
tile lists and a new tileset are taken and the terrain built again; another size is refused.

### Pathing

`war3map.wpm` ([format](games/warcraft-3/file-docs/shd-wpm.md)) follows the edits as World Editor 1.29.2 writes it:
an edit rebuilds the cells it touches and leaves every other cell as the map holds it. The rules were read off the
maps of the 1.29.2 install cell by cell; `maptool -pathing` rebuilds a whole map with them and counts the cells that
differ from the ones it holds.

- **A cell.** Cells are a quarter of a tile side, `(w3e width - 1) * 4` by `(height - 1) * 4`, row 0 at the south. A
  cell's nearest corner is vertex `((x + 2) / 4, (y + 2) / 4)`; its tile has corners `(x / 4, y / 4)` to one more.
  - A tile whose south-west corner carries the map edge (`0x4000` of the water word) or the boundary flag is `0xCE`.
  - Otherwise the cell starts as `0x40` (unswimmable) with the flags of its nearest corner's ground tile from
    `TerrainArt\Terrain.slk` `walkable`, `flyable`, `buildable` (`0x02`, `0x04`, `0x08` where 0).
  - Water: a corner is wet when its water flag is set and the surface (`(waterlevel - 0x2000) / 4` plus
    `TerrainArt\Water.slk` `height` of `<tileset>Sha` in tiles) lies over its ground. A wet nearest corner deeper than
    `W3_PATH_DEEP` (52 world units) makes deep water (tile flags without `0x40`, plus `0x0A`); shallower, shallow water
    (tile flags without `0x40`, plus `0x08`) where all four tile corners are wet, else shore (`0x48` over the tile's
    flags). The 1.29.2 maps put their deepest shallow cell at 51.90 and their shallowest deep one at 52.15. Water.slk
    `impassable` (Outland's abyss) makes any wet cell `0xCA`.
  - A tile whose corners lie on different cliff layers and are not all ramps is `0xCA` over its flags, unless its
    nearest corner is deep, or the whole tile is under water with a corner deep: then deep water. A ramp's low end lies
    half a layer up, where the renderer draws it (`W3E_RampMidpoint`), and water is measured from there: of the ramp
    rules tried, this matched 43 maps more and 1 fewer than measuring from the unlifted ground.
  - Blight at the nearest corner adds `0x20`.
- **The stamps.** The doodads of `war3map.doo`, in its order. A doodad stamps its `Doodads\Doodads.slk` `pathTex`
  (`PathTextures\*.tga`, uncompressed, row 0 at the bottom unless the origin bit says otherwise): red adds `0xC2`, green
  `0x04`, blue `0x08`. The texture is drawn for an object facing 270 degrees and turned counter-clockwise with it to
  the nearest quarter turn, its centre on the object's position rounded down to a cell. A destructable whose
  `Units\DestructableData.slk` `walkable` is 1 (a bridge) clears every cell its texture marks to `0x00`; other
  destructables, units and ids no table lists stamp nothing (the game places them), and `_` or `none` is no texture.
- **Which cells an edit rebuilds.** A stroke: `W3_VertexCells` of its vertex rectangle, the tiles they are corners of
  and the cells nearest them. A doodad's move: its texture's cells where it stood and where it stands; a delete: where
  it stood; a placement ([M3](#m3-placement-begun)): where it stands. Units, buildings and start locations
  ([units and items](#units-and-items): World Editor 1.29.2 stamps no footprint of theirs) and doodads that stamp
  nothing rebuild nothing. The edit keeps the cells before and after (`edPathCmd_t`, up to two rectangles), so undo and redo put back
  what the map held, even where it differs from the rules. Opening a map rebuilds nothing: World Editor does not
  either, and the 1.29.2 maps hold blocks of cells it left from before an edit.
- **When the pathing stays as read.** A map without `war3map.wpm`, one whose `wpm` or `doo` is kept raw, a `wpm` not
  as large as the terrain, or game data missing one of the four tables: the log says which, and edits change no cell.
- **The tables are the edition's**, read at `Ed_Init` through the editor's file system: The Frozen Throne's archives
  replace Reign of Chaos's tables whole. The textures are read once each and logged once when missing.
- **How close.** `maptool -pathing` over the 187 maps below the 1.29.2 install's `Maps` folder, with `War3x.mpq`'s
  tables over `War3.mpq`'s: 83 come back identical, and 0.430% of all their cells differ. 81% of those lie in three
  scenario maps whose own object data changes footprints, `(8)AzerothGrandPrix` (20.7%) and `(10)ExtremeCandyWar2004`
  and `2005` (6.9% each); most other maps differ in under 0.2% of their cells, in blocks World Editor left unrebuilt.
- **TODO**, not settled by the maps:
  - what the game reads `0x80` as (World Editor sets it with every wall; `WC3_PATH_SOLID` in `common/terrain.h`);
  - whether blight follows the nearest corner only;
  - whether a doodad without the wall channel stamps (the identical maps hold none);
  - a map's own doodads and destructables (`war3map.w3d`, `war3map.w3b`), which can change a `pathTex` or add an
    object, are not read yet;
  - the 270 degrees and the quarter turns fit every identical map; `MiscData.txt` `BuildingAngle` has the same value
    but is not read.

```bash
build/bin/maptool -pathing "Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -v   # cells that differ, by value
```

Checks: `pathing.*` in `make test-commands` (`games/warcraft-3/tests/test_pathing.c`: every cell rule, the footprint
channels and row order, the quarter turns, a bridge clearing in placement order, a rebuild staying inside its
rectangle, the tables read from SLK text); `editor.a_stroke_rebuilds_the_pathing_around_it`,
`editor.a_doodad_edit_rebuilds_its_footprint`, `editor.pathing_follows_the_edition` and
`editor.pathing_that_does_not_fit_stays_as_read` (`test_editor_pathing.c`) on `Maps\Editor\Pathing.w3m`
(`tools/wc3fixturegen.py pathing`), whose every cell is `0x01`, which no rule builds, so a test sees which cells an
edit rebuilt. The fixture tables in `resources-src/EditorData` give Reign of Chaos `LSha` -0.5 and an unbuildable
`Lgrs` and The Frozen Throne -0.75 and a buildable one, so one cell is deep water in one edition and shallow in the
other; the pathing textures are generated into the editor's `War3.mpq` (`pathtex`). `wc3_mapcodec.*` round-trips the
pathing map too.

### Shadows

`war3map.shd` ([format](games/warcraft-3/file-docs/shd-wpm.md)) follows the edits as World Editor 1.29.2 bakes it: an
edit bakes the cells it can change and leaves every other cell as the map holds it. The rules were measured on the
maps of the 1.29.2 install; `maptool -shadows` bakes a whole map with them and counts the cells that differ from the
map's own. The baker is `games/warcraft-3/common/w3_shadow.c`, GL-free, shared by the editor and `maptool`. World
Editor's strings name its two stages, "Computing Heights" and "Adding Object Shadows".

- **A cell.** One byte per pathing cell, `(w3e width - 1) * 4` by `(height - 1) * 4`, row 0 at the south:
  `0xFF` (`W3_SHADOW_DARK`) where the sun does not reach the ground at the cell's centre, else `0x00`.
- **The sun** is `UI\MiscData.txt` `[Light] Direction`, the vector from the sun to the world: (0.3, 0.3, -0.25) in
  1.29.2, so shadows fall north-east, 1.2 units in x and in y for each unit down.
- **The heights.** Each cell's height at its centre: where a cliff model stands, the top of that model; elsewhere the
  ground between the tile's four vertices (height, layer, `HEIGHT_COR`), a ramp's low end lifted half a layer as the
  renderer draws it (`W3_GroundVertex`). The cliff model is the one the renderer's `R_MakeCliff` picks and places:
  `Doodads\Terrain\<dir>\<dir><cfg><n>.mdx`, `<dir>` the `TerrainArt\CliffTypes.slk` `cliffModelDir` of the tile's
  cliff type (`rampModelDir` on a ramp), `<cfg>` its corners' layers over the lowest (north-west, north-east,
  south-east, south-west; `A B C`, or `L H X` on a ramp's corners), turned -90 degrees, a ramp moved a tile toward its
  low side, its vertices on the lowest layer over the ground beneath them. `<n>` is the cliff variation of the tile's
  south-west vertex, 0 where that file is missing: it took `(4)LostTemple` from 98.733% to 98.898% of its cells and
  `(4)TwistedMeadows` from 98.592% to 98.971%.
- **Terrain shadows.** From a cell's height a ray rises towards the sun, sampled every `W3_SHADOW_STEP` (8 world units
  of height) over the heights between cell centres; the cell is dark where the ray passes under them. Sampling at the
  cell's centre beat a quarter, three quarters and a whole cell either way; a whole-cell shift of the result was
  worse, and an epsilon or an overhang changed nothing.
- **Object shadows.** A placed doodad whose `Doodads\Doodads.slk` `shadow` is 1 casts its model's triangles in their
  bind pose, turned by its angle, scaled by `war3map.doo`'s scale times the row's `defScale`, at its x, y and z; a cell
  is dark where its ray passes through a triangle above it. `defScale` took Dustwallow Keys from 95.17% to 99.44% and
  Typhoon from 90.65% to 96.41%. The model is `file` followed by the placement's variation, at most `numVar` minus
  one, when `numVar` is over 1, and `file` alone otherwise or when that file is missing. Destructables (trees among
  them), units and special doodads cast nothing: the game draws their shadows itself (`DestructableData.slk` `shadow`
  names a texture).
- **Which cells an edit bakes.** A stroke: `W3_VertexShadows` of its vertex rectangle, the tiles whose cliff models
  its vertices choose or reach (`W3S_CLIFF_SEARCH` and `W3S_CLIFF_REACH`, 4 tiles round them), widened along the
  shadows by their reach (the highest ground or doodad top over the lowest ground, times the slope). A tile-list edit
  ([Modify Tileset](#modify-tileset), Replace Cliff Type) bakes the whole map, as every cliff's model may change. A
  doodad's move, delete or placement: `W3_ShadowsOver` of its model's cells (`W3_CasterCells`) where it stood and
  where it stands. Units, and doodads that cast nothing, bake nothing. The edit keeps the cells before and after
  (`edCmd_t.shade`, as the pathing's), so undo and redo put back what the map held. Opening and saving bake nothing,
  so a map saved unedited keeps its `shd` byte for byte. A bake reads only the heights its rays cross, the rectangle
  and the reach towards the sun, so a stroke costs what its rectangle does.
- **When the shadows stay as read.** A map without `war3map.shd`, one whose `shd` or `doo` is kept raw, a `shd` that
  is not one byte per pathing cell, or game data missing `Doodads.slk`, `CliffTypes.slk` or the sun: the log says
  which, and edits bake nothing. A model that is missing or has no triangle geosets is logged once and casts nothing.
- **The viewport redraws them.** When a stroke ends, and after a doodad's edit, its undo and its redo, `ed_path.c`
  (`Ed_ShadeRedraw`) hands the document's cells to the renderer: `re.UpdateMapFile("war3map.shd", cells, size)`
  rewrites the terrain's shadow texture as loading the map wrote it (`R_W3UpdateShadows` in
  `games/warcraft-3/renderer/w3m/r_war3map.c`, alpha half the cell). A buffer that is not one byte per pathing cell of
  the open map, or one sent with no map open, is refused and logged.
- **The models are read here, not by the renderer.** `W3_ReadMesh` reads an MDX's `GEOS` chunk: the vertices and
  triangle lists (`VRTX`, `PTYP`, `PVTX`), past the chunks it does not need (`NRMS`, `GNDX`, `MTGC`, `MATS` with its
  extents, `UVAS`/`UVBS`), into one block. The renderer's loader (`games/warcraft-3/renderer/mdx/r_mdx_load.c`)
  allocates through the renderer's import table (`ri.MemAlloc`) and keeps the whole model for drawing, so neither the
  editor's document code nor `maptool` can call it.
- **How close.** `maptool -shadows` over the 284 maps of the 1.29.2 install (the `Maps` folder, and the campaigns in
  `War3Local.mpq` and `War3x.mpq`), with `War3x.mpq`'s tables over `War3.mpq`'s. Three hold no shadow at all and are
  left out: `(8)Deadlands`, `(12)WormWar` and `(6)BlizzardTD` were never baked. *Found* is the share of the map's
  shadowed cells the bake shades too, *extra* the cells it shades that the map leaves lit, as a share of the map's
  shadowed cells, *match* the share of all cells that agree:

  | Maps | Number | Found | Extra | Match | Lowest match |
  |---|---:|---:|---:|---:|---|
  | Reign of Chaos campaign | 44 | 98.07% | 7.38% | 98.316% | 96.64% NightElf06 |
  | Reign of Chaos melee | 43 | 96.84% | 7.74% | 99.004% | 97.71% (4)MysticIsles |
  | Reign of Chaos scenario | 2 | 99.76% | 5.49% | 98.664% | 98.47% (4)WarChasers |
  | The Frozen Throne campaign | 53 | 97.84% | 10.88% | 97.423% | 85.48% OrcX02_04 |
  | The Frozen Throne community | 2 | 96.68% | 11.63% | 98.781% | 98.68% (2)Amazonia |
  | The Frozen Throne melee | 129 | 96.37% | 11.50% | 98.377% | 90.99% (8)GoldRush |
  | The Frozen Throne scenario | 8 | 93.40% | 8.64% | 98.008% | 95.49% (8)AzerothGrandPrix |
  | All | 281 | 96.98% | 10.01% | 98.324% | |

  `(4)LostTemple`: 42,221 cells shadowed in both, 960 only in the map, 3,553 only in the bake (98.898%).
- **TODO**, the gaps the maps show, none settled:
  - doodads whose z is fixed (`war3map.doo` flag `0x4`), such as the spires sunk 13 to 50 units into the ground on
    Typhoon and Copper Canyon: the maps leave the cells under them lit and their shadows shorter. Skipping them,
    casting from the ground's z, lowering them 50 or 100, scaling them 0.7 or 0.5, and dropping self-cover or back
    faces were each no closer;
  - straight cliff edges sit about a cell from the map's: on `(4)LostTemple` a `BAAB` cliff's shadow ends at cells
    153-156 in the map and 154-157 in the bake; the cause is not found;
  - a map's own doodad data (`war3map.w3d`), which can change a model, a scale or `shadow`, is not read by the bake
    (the viewport reads its model);
  - the models are in their bind pose; World Editor may pose them in their stand sequence first (the rocks, columns
    and statues the maps bake have one unanimated bone, so their poses are the same);
  - the lowest maps (OrcX02_04, (8)GoldRush) have not been looked at one by one.

```bash
build/bin/maptool -shadows "Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq                 # counts the cells
build/bin/maptool -shadows "Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -save lt.shd   # keep the bake
```

Checks: `shadows.*` in `make test-commands` (`games/warcraft-3/tests/test_shadows.c`, on a terrain and models built
there with a sun and a table scale no retail file has: the MDX reader with every chunk of a retail geoset and a
strip it skips; a doodad's shadow along the sun and none against it; a cliff's model asked for by its corners, type
and variation and shading its low side; a bake staying inside its rectangle and agreeing with a bake of the whole
map; a raised vertex's and a moved doodad's cells holding every cell they change; no bake without a sun above);
`editor.shadows_stay_as_read_until_an_edit`, `editor.a_stroke_bakes_the_shadows_around_it`,
`editor.a_doodad_edit_bakes_its_shadow`, `editor.a_placed_doodad_bakes_its_shadow` and
`editor.shadows_follow_the_edition` (`test_editor_shadows.c`) on `Maps\Editor\Pathing.w3m`, whose `shd` cells are all
`0x01`, which no bake writes, so a test sees which cells an edit baked. The fixtures in `resources-src/EditorData`
give each edition its own sun in `UI\MiscData.txt` ((0.4, 0.2, -0.5) and (-0.2, 0.6, -0.4)), `Doodads.slk` a `shadow`
column (`XTst` and `XFix` cast, `XFix` at `defScale` 1.3 in Reign of Chaos and 1.4 in The Frozen Throne) and
`CliffTypes.slk` the folders `TCliff` and `TRamp`; `tools/wc3fixturegen.py pathtex` generates the models (`XTst`'s
variation 0 `Wall0.mdx`, `XFix`'s `Post.mdx`, the cliff's four `TCliff` tiles) into the editor's `War3.mpq`.

### Minimap

A map's preview is `war3mapMap.blp` (the picture) and `war3map.mmp` (the icons drawn over it: Custom Game, the LAN
screens, the map browser and the loading screen show both). Saving a map whose terrain, margins or placements changed
draws both again as World Editor 1.29.2 draws them. The rules were read off the maps of the 1.29.2 install;
`maptool -minimap` rebuilds a whole map with them and measures the result against the map's own. The builder is
`games/warcraft-3/common/w3_minimap.c`, GL-free, shared by the editor and `maptool`; `w3_blp.c` writes the file.
World Editor.exe was never run: everything below comes from the maps and the game's tables.

- **When.** `Ed_Write` calls `Ed_Minimap` before `W3Map_Save`. It rebuilds both files when `war3map.w3e`,
  `war3map.w3i`, `war3map.doo` or `war3mapUnits.doo` no longer encodes to the bytes it was read as (`W3Map_Changed`).
  A map opened and saved, or one whose edits were all undone, keeps both byte for byte. The log names the reason and
  the files stay as read when: `war3map.w3i` is kept raw (its margins are unknown), the map lacks either file,
  `war3map.mmp` or a placement file is kept raw, or the game data lacks a table. **TODO:** World Editor writes both
  files into every map; a map without them does not get them yet.
- **The file.** BLP1, JPEG compression, 256 by 256 (`W3_MINIMAP_SIZE`), one mipmap, alpha bits 0. The shared JPEG
  header at byte 156 is the `uint32` 572 and then a tables-only JPEG stream: IJG quality 40 (`W3_MINIMAP_QUALITY`,
  the tables of every 1.29.2 minimap), the standard Huffman tables, an EOI the 572 leaves out, zeros to 1180. The
  frame starts at 1180 with SOF0: four components, blue, green, red, alpha, ids 0 to 3, every one on table 0 and not
  subsampled. Picture type 5 when every pixel is opaque, 3 when the picture has transparent margins.
  `STBI_WARCRAFT3_BLP_JPEG_RGBA_BANDS` makes `stb_image` read the four bands back without a colour transform.
- **The frame.** The picture shows the playable area: `war3map.w3e`'s vertices less `war3map.w3i`'s margins (left,
  right, bottom, top). The longer side spans the 256 pixels. Along the shorter side `count = floor(side * 256 /
  longer)` pixels are drawn after `pad = (256 - count) / 2` (integer) transparent ones, and a tile is `k = (256 - 2 *
  pad) / side` pixels. Pixel (x, y) shows the terrain at vertex `x0 + (x + 0.5 - pad) / k`, `y1 - (y + 0.5 - pad) /
  k`. Every alpha mask of the 187 maps below the install's `Maps` folder matches this rule.
- **A pixel's colour**, in this order:
  - the ground tile of the vertex south-west of the point: the average colour of its texture's base cells, the left
    square of an extended texture (`TerrainArt\Terrain.slk` `dir` and `file`);
  - a cliff where the cell's four corners lie on different layers: the upper-left quarter of the cliff texture of the
    highest corner's cliff type (`TerrainArt\CliffTypes.slk` `texDir` and `texFile`), the tileset archive's own
    (`L.mpq\...`) before the base one;
  - water over the vertex: `TerrainArt\Water.slk`'s row `<tileset>Sha`, `mmRed`, `mmGreen`, `mmBlue` laid over at
    `mmAlpha`, once, and a second time where the water is deeper than `W3_PATH_DEEP` (52);
  - a doodad or destructable whose `Doodads.slk` or `DestructableData.slk` row has `showInMM` and `useMMColor`: its
    `MMRed`, `MMGreen`, `MMBlue` over its pathing texture's footprint (the texture's pixels / 4 tiles a side).
  - Then `UI\WorldEditData.txt` `[MinimapGeneration]`: a median filter of `MedianRadius` (2 in 1.29.2), noise of
    `NoisePercent` (10) and a Gaussian blur of `BlurRadius` (0.5), each inside the drawn rectangle.
- **The icons** (`war3map.mmp`): type 0 for a gold mine (its `Units\UnitAbilities.slk` `abilList` holds `Agld`), 1
  for a neutral building (`Units\UnitUI.slk` `nbmmIcon`), 2 for a start location (`sloc`). Gold mines and neutral
  buildings come first in `war3mapUnits.doo`'s order, then the start locations in theirs. The position is the unit's
  pixel in the frame above, x rounded down and y up. The colour is stored blue, green, red, alpha: a start location's
  is its player's `ReplaceableTextures\TeamColor\TeamColorNN.blp`, the others are white.
- **How close.** `maptool -minimap` over the 187 maps below the 1.29.2 install's `Maps` folder, with `War3x.mpq`'s
  tables over `War3.mpq`'s. *Picture* is the average difference per colour band over the drawn pixels, *within 16*
  the share of bands no more than 16 apart; *icons* counts records equal in type, position and colour. No pixel is
  drawn by one picture and transparent in the other on any map.

  | Maps | Number | Picture | Within 16 | Icons | Maps with every icon |
  |---|---:|---:|---:|---:|---:|
  | Reign of Chaos melee | 43 | 8.74 | 85.6% | 1,040 of 1,065 | 18 |
  | Reign of Chaos scenario | 2 | 24.41 | 49.5% | 4 of 20 | 1 |
  | The Frozen Throne melee | 130 | 9.72 | 83.4% | 3,200 of 3,285 | 57 |
  | The Frozen Throne scenario | 10 | 12.43 | 77.1% | 62 of 174 | 0 |
  | The Frozen Throne community | 2 | 7.30 | 89.8% | 28 of 28 | 2 |
  | All | 187 | 9.72 | | 4,334 of 4,572 | 78 |

  Best `(4)Borderlands` (4.07), `(4)LostTemple` 12.58 with 20 of 21 icons, `(2)EchoIsles` 6.72 with every icon;
  worst `(1)TheDeathSheep` (40.96) and `(8)AzerothGrandPrix` (35.75).
- **TODO**, the gaps the maps show, none settled:
  - the icons that differ on the melee maps are start locations whose colour the map carries from an older editor:
    purple 191, 0, 255, green 0, 255, 0 and pink 230, 53, 170 are in no `TeamColor` texture or data file, and the
    older maps' yellow is 255, 252, 1 against the texture's 255, 252, 0;
  - a map's own object data (`war3map.w3u`, `w3d`, `w3b`) is not read, so a custom neutral building, gold mine or
    recoloured doodad shows as the tables say: the scenario maps' icons (`(6)BlizzardTD`, the tower defences) differ
    for it;
  - the noise's generator and seed are not World Editor's (`W3_MM_SEED`), so the noise differs pixel by pixel;
  - blight is not drawn in its own colour; `showInMM` without `useMMColor` draws nothing;
  - no retail map places an icon outside its playable area, so the clamp to 0..255 is not checked;
  - `TeamColor12` to `23` are optional: an install without them gives those players black.

```bash
build/bin/maptool -minimap "Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq                 # how close
build/bin/maptool -minimap "Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -save lt.blp -v  # keep it, icons
build/bin/maptool -minimap "Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -save lt.w3m     # the map with both
```

Checks: `editor.minimap_draws_ground_cliffs_water_and_marks`, `editor.minimap_frames_a_long_map_and_orders_its_icons`,
`editor.minimap_writes_world_editors_blp`, `editor.a_changed_map_is_saved_with_a_rebuilt_minimap` and
`editor.an_unchanged_map_keeps_its_minimap` in `make test-commands` (`games/warcraft-3/tests/test_editor_minimap.c`)
on `Maps\Editor\Pathing.w3m` and `.w3x`. Their `war3mapMap.blp` is 4 by 4 of one colour, which no rebuild writes.
The fixtures give each edition its own colours: `[MinimapGeneration]` turns the filters off so a test reads the
colours themselves; `tools/wc3fixturegen.py pathtex` makes ground textures whose base cells differ from their right
half (`Lords_Grass-X`, The Frozen Throne's `Terrain.slk` grass, its own colour), cliff textures whose upper-left
quarter differs and the team colours; `Water.slk` has its own `mmAlpha` and colour per edition, `Doodads.slk` shows
`XTst` in its own colour, `UnitUI.slk` gives `nmrl` a neutral building's icon (retail gives it none) and
`UnitAbilities.slk` gives `ngol` `Avul,Agld`.

## M3: placement (begun)

Placement so far: World Editor's Doodad palette and placing doodads and destructables, its Unit palette and placing
units, buildings, heroes, items and start locations ([below](#units-and-items)), its Region and Camera palettes
([below](#regions-and-cameras)), and the properties dialogs of what is placed ([object properties](#object-properties)).
The menu bar gained
World Editor's Layer menu (`WESTRING_MENU_LAYER`): Terrain (`WESTRING_MENU_TERRAIN`, T) shows the terrain palette,
Doodads (`WESTRING_MENU_DOODADS`, D) the Doodad palette in its place, titled `WESTRING_PALETTE_DOODADS`, Units
(`WESTRING_MENU_UNITS`, U) the Unit palette, Regions (R) and Cameras (C) theirs. **TODO:** T, D, U, R and C are the
letters the strings underline; World
Editor's own keys are in its accelerator table, not in its data.

![The Doodad palette over Twisted Meadows in a German install: the Trees/Destructibles category with its icon in the drop-down, the objects of the map's tileset by name, a destructable's suffix after its name; twelve trees just placed show as markers in rows on the left](images/editor-m3-doodads.jpg)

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
| `games/warcraft-3/common/w3_units.c`, `w3_units.h` | [Units and items](#units-and-items): the unit and item tables' palette columns (`W3_LoadUnitTables`: `UnitData.slk`, `UnitUI.slk`, `UnitBalance.slk`, `ItemData.slk`, `MiscData.txt`'s `BuildingAngle`, the start location's texture), an object's kind and footprint (`W3_UnitSiteOf`), a new placement with World Editor's defaults (`W3_NewUnit`), the rules it keeps (`W3_UnitCheck`), the neutrals' player numbers (`W3_NeutralSlot`) |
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
  ([pathing](#pathing)). Selecting, dragging and deleting a placed object are M1's.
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
  [below](#units-and-items).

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
  `defScale` 1.3; 180 and 1.4 in TFT, so its 2 by 6 `XOdd.tga` turns a quarter), `XRoc` (another tileset only),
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
  (`test_editor_tileset.c`) checks the list follows the tileset: Northrend lists only `XNon` and `XBrg`, undo all five
  of Lordaeron Summer's again.

### Units and items

The Layer menu's Units (`WESTRING_MENU_UNITS`, U) shows World Editor's Unit palette (`WESTRING_PALETTE_UNITS`) in the
palette window's place. It carries the units, buildings, heroes, items and the start location of the edition's tables,
and a click on the map places the chosen one for the chosen player with World Editor 1.29.2's defaults.

![The Unit palette over Twisted Meadows in a German install: Player 1 (Red), Human and Melee, the human units and buildings under their headings as icons; ten units, buildings and a hero just placed show as orange markers in the middle](images/editor-m3-units.jpg)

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
  missing `Name` shows the id and both gaps are logged. `version` 1 rows (The Frozen Throne's) are listed only where
  `war3mapUnits.doo` is subversion 11. The list is sorted by name ignoring ASCII case. **TODO:** World Editor's
  order is its list control's, and the player and race it opens on are not compared. The start location
  (`sloc`, `WESTRING_STARTLOCATION`, `[WorldEditArt] StartLocationIcon`) is under Special for every player race while
  a player of the map is chosen.
- **Placing.** A click on an icon chooses it (again, or Escape, puts it down); while one is chosen a left press on the
  map places it and an outline shows where. A placement is one edit (`WESTRING_UNDO_ADD_UNIT`) at the end of
  `war3mapUnits.doo`, with the creation number after the highest the file holds; a placed object shows as its
  model ([models in the viewport](#models-in-the-viewport)) and selects, drags and deletes as M1's. An item always belongs to Neutral Passive. A start location belongs to a player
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
  World Editor 1.29.2 does not either. The 81 maps whose pathing [rebuilds](#pathing) identical from the terrain and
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

### Models in the viewport

The viewport draws every placement as its model, as World Editor 1.29.2 does: a doodad or destructable of
`war3map.doo` with its variation, facing and scale, a unit or item of `war3mapUnits.doo` at its table's scale in its
owner's or its own team colour and tint. The renderer is the game's (`re.LoadModel`, `re.SetEntityAnimFrame` in
the stand sequence, `re.RenderFrame` with the view's entities), so a placement looks as the game spawns it.

| Code | What it holds |
|---|---|
| `games/warcraft-3/common/w3_models.c`, `w3_models.h` | The data-only half of the game's model rules, shared by the game (`g_spawn.c`, `g_monster.c`, `g_teamcolor.c`, `g_model.c`), the editor and `maptool`: the four tables' model columns (DDX schemas), a row's file for a variation (`W3_RowModel`, `W3_ObjectModel`, `W3_UnitModel`), a map's custom object (`W3_MapModelRow`), the selection radius (`W3_SelectionRadius`), a unit's colour (`W3_UnitColor`) and owner (`W3_SlotPlayer`) |
| `games/warcraft-3/editor/ed_models.c`, `ed_models.h` | Each placed type's model, loaded the first time the open map shows it and released when it closes; World Editor's own models (`[WorldEditArt]`); the frame's entities; picking by the models |
| `ed_view.c` | The entities before `re.RenderFrame`; a marker only for a placement without a model; picking tries the models first |
| `ed_doodad.c`, `ed_unit.c` | `Ed_Placing`, `Ed_UnitPlacing`: the chosen object where a click would place it, drawn as its model |
| `ed_path.c` | `Ed_ShadeRedraw`: the baked shadows to the renderer after each edit ([shadows](#shadows)) |
| `games/warcraft-3/renderer/w3m/r_war3map.c` | `war3map.shd` through `re.UpdateMapFile` (`R_W3UpdateShadows`) |
| `tools/maptool_models.inc` | `maptool -models`: what a map's placements resolve to |

- **A placement's model.** Its row in `Doodads\Doodads.slk` or `Units\DestructableData.slk` (a doodad's id is looked
  up in both, as the game does), or `Units\UnitUI.slk` or `Units\ItemData.slk` for `war3mapUnits.doo`. A doodad's or
  destructable's model is `dir\file\file` or the whole path in `file`, followed by the variation when `numVar` is over
  1; a doodad whose variation file is missing takes the model without the number, as the game spawns it. A unit's or
  item's is `file` with `.mdx`. A map's own object data (`war3map.w3d`, `w3b`, `w3u`, `w3t`) is read for the model:
  a custom object takes its base id's row, and the first level's `dfil`, `bfil`, `umdl` or `ifil` replaces the file.
- **Scale, radius and colour.** A doodad or destructable at `war3map.doo`'s x scale; a unit at `UnitUI.slk`'s
  `modelScale`, an item at `ItemData.slk`'s `scale`. The selection circle, which the selected placement shows, is the
  game's: a unit's `scale` times 72 halved, an item's `selSize`, a destructable's `selcircsize` halved, else its
  `radius`, else 50 (`W3_SEL_DEFAULT`, also for a doodad). A destructable's `texFile` (`_`: none) replaces its
  model's replaceable texture. A unit's team colour is the placement's colour when its row has `customTeamColor`, else
  the row's `teamColor` when set, else its owner's; its owner is `war3mapUnits.doo`'s slot, a neutral one counted from
  `W3_NeutralSlot`'s 12 or 24 ([units and items](#units-and-items)). `red`, `green` and `blue` tint it. Doodads are neutral passive's.
- **World Editor's own models.** `UI\WorldEditData.txt` `[WorldEditArt]` names what World Editor shows where a
  placement has no model of its own: `StartLocation` for a start location (`sloc`), `RandomUnitModel` for a random
  unit (`uDNR`) or building (`bDNR`) at `[WorldEditMisc]` `RandomUnitScale` or `RandomBuildingScale`,
  `InvalidObject` for an id no table lists, `InvalidModel` for a row whose model does not load. Each is logged once for
  its type. Where even that model does not load, the placement's marker stands in, logged.
- **Once per type.** A type (layer, id, variation; a unit's variation is 0) resolves the first time a frame shows it,
  into `ED_MODEL_SLOTS` (2048) slots kept at most half full; the renderer's models are counted, so a type shared with
  the terrain's cliffs costs nothing more. Closing the map releases every one. A type past the half is a marker,
  logged once.
- **Picking.** Each entity's number is its placement's index plus one; a click asks the renderer which model is under
  it (`re.TraceEntity`), nearest the camera, then falls back to the markers. Dragging, deleting and the selected
  placement's circle (`RF_SELECTED`) work on models as on markers. Hidden layers draw no models.
- **Placing.** With an object of either palette chosen, its model stands where a click would place it, with the
  variation, facing, scale and owner the click would give it; it has no number, so picking passes it by.
- **How close.** `maptool -models` over the 187 maps below the install's `Maps` folder (`.w3m` with `War3.mpq`'s
  tables, `.w3x` with `War3x.mpq`'s over them):

  | Layer | Own model | Custom object's | Missing | Start locations | Random | No table row |
  |---|---:|---:|---:|---:|---:|---:|
  | `war3map.doo` | 739,377 | 5,060 | 0 | | | 0 |
  | `war3mapUnits.doo` | 27,871 | 792 | 274 | 1,065 | 514 | 0 |

  The 274 missing models are those a map's object data names and its archive lacks (`_V1.mdl`, a blank `.mdl`,
  `war3mapImported\EggBuilding1.mdl`); World Editor shows its `InvalidModel` there too. A map places at most 262 types;
  `(4)TwistedMeadows` places 88 (3,536 doodads, 155 units, 4 start locations).
- **Frame time.** Measured with a local timer around the editor's frame (not committed), a release build at the
  opening camera, 2560 by 1440 on an AMD Radeon RX 7900 XTX, the median of five runs of 600 frames, before and after
  the models: `(4)TwistedMeadows` (3,536 doodads, 159 units) 2.7 to 3.8 ms to build a frame and 3.8 to 5.8 ms with the
  buffer swap; a 256 by 256 map (`Troll And Elves VN V3.0.w3x`, 4,259 doodads of 11 types) 2.6 to 3.7 ms and 6.5 to
  6.3 ms. The editor paces its frames at about 16 ms, so neither shows. Single runs spread from 1.2 to 13 ms on either
  build, so a lone run tells little.
- **TODO**, not settled:
  - the object data's other fields (a custom doodad's scale, a custom unit's `usca`, `uclr`, `uclg`, `uclb`) are not
    applied; only the model is;
  - units' shadows (`UnitUI.slk` `unitShadow`, the destructables' `shadow` texture) are not drawn;
  - the preview's look (World Editor may tint or fade it) is not compared; it is drawn as the placement would be;
  - a doodad's selection circle: `Doodads.slk` `selSize` against World Editor's is not compared, so it is 50;
  - a unit owned by a slot no player holds is shown in neutral passive's colour; the game does not spawn it;
  - a row naming `X1.mdl` where only `X1.mdx` exists loads through the renderer's retry (drop the extension and a
    trailing digit, then `.mdx`), which may pick the model without the number;
  - the variation check (`Ed_FileExists`) asks the game data, so a map's imported variation that the data lacks is
    found only through the map's archive when the editor's filesystem holds it;
  - every entity plays its stand sequence from the same time, so all of one type move in step.

```bash
build/bin/maptool -models "Maps/FrozenThrone/(4)TwistedMeadows.w3x" -data War3.mpq -data War3x.mpq -v
```

- **Checks.** `editor.draws_placements_as_their_models`, `editor.previews_the_chosen_object_as_its_model`,
  `editor.redraws_the_shadows_after_each_edit`, `editor.model_rules_follow_the_game` and
  `editor.custom_objects_take_their_base_model` in `make test-commands` (`test_editor_models.c`), with
  `test_editor.c`'s stand-in renderer recording the models it loads and releases, the entities each frame hands it,
  their transforms, team colours and tints, and the `war3map.shd` buffers it receives, on the pathing maps in both
  editions. The fixture tables differ from retail and per edition: `UnitUI.slk` (`Hpal` at 1.25 with a custom colour
  and tint 255, 200, 150, 1.4 and team colour 7 in TFT; `hfoo` 0.9 and team colour 4, 1.05 and tint 120, 255, 255;
  `ngol` 0.75 and 0.85; `nfod` with no model in the data; `nmrl` with none at all), `ItemData.slk` (`iXpm` at 1.75
  with `selSize` 40), `DestructableData.slk` (`XBrg`'s
  `texFile` `Plank`, `PlankX`, its `selcircsize` 180, 220), `[WorldEditArt]` (`Objects\Test`'s models; The Frozen
  Throne's `InvalidObject` names one the data lacks, so the unlisted `Zzzz` is a marker there) and `[WorldEditMisc]`
  (`RandomUnitScale` 2.25 and 3.0, `RandomBuildingScale` 4.5 and 6.0); `tools/wc3fixturegen.py pathtex` generates the
  models. Covered: every placement's model, z, facing, scale, radius, team colour and tint, each type loaded once and
  released at close, a click selecting `Hpal` by its model, the preview drawn after the placements, unnumbered, and
  gone when nothing is chosen, the shadows sent after a doodad's move, its undo and redo and a height stroke (none
  after a unit's move), the shared rules (`W3_ObjectModel`, `W3_UnitModel`, `W3_UnitColor`, `W3_SlotPlayer`,
  `W3_SelectionRadius`), a custom unit's `umdl` over its base's row, and the item `iXpm`'s file, scale and radius.
  `renderer_terrain.map_editor_shadow_update_redraws_the_baked_shadows` (`make test-renderer-model`) checks the
  renderer rewrites its shadow texture from new cells and refuses a buffer of the wrong size.

### Regions and cameras

The Layer menu's Regions (`WESTRING_MENU_REGIONS`, R) and Cameras (`WESTRING_MENU_CAMERAS`, C) show World Editor's
Region palette (`WESTRING_PALETTE_REGIONS`) and Camera palette (`WESTRING_PALETTE_CAMERAS`) in the terrain palette's
place. Each lists the map's regions or cameras by name. Every change is one undoable edit on `war3map.w3r` or
`war3map.w3c`, named by the Edit menu after World Editor (`WESTRING_UNDO_ADD_REGION`, `_DELETE_`, `_MODIFY_`, and
the same for cameras).

![The Region palette and RegionPropsDialog over Azeroth Grand Prix in a German install: StartPoint3 selected in white among the start regions in their colour, its dialog with the edges, Edit Color and the colour, weather and ambient sound, OK and Cancel; the palette's Add button and the map's regions by name at the right](images/editor-m3-regions.jpg)

The picture is a hidden-window run on `FrozenThrone\Scenario\(8)AzerothGrandPrix.w3x` at 1920 by 1080 (shown at 1280), with a local
patch (not committed) that opens the palette and the dialog on region 21 at frame 30. GameEndCamera's line is the
cyan one at the top.

| Code | What it holds |
|---|---|
| `games/warcraft-3/common/w3_regions.c`, `w3_regions.h` | What World Editor 1.29.2 gives a new region and camera, measured on the retail maps (below): the 32-unit grid (`W3_RegionSnap`, `W3_RegionRect`), a new region (`W3_NewRegion`) and camera (`W3_NewCamera`), names "word NNN" (`W3_NameNumber`), the rules a map's keep (`W3_RegionCheck`, `W3_CameraCheck`), and the horizontal field of view the game's `api_camera.h` shares (`W3_CameraVerticalFov`, `W3_CameraHorizontalFov`) |
| `games/warcraft-3/editor/ed_region.c`, `ed_region.h` | The Region palette, the mouse on the map while it is shown (`Ed_ObjectEvent`, `Ed_ObjectEnd`), `RegionPropsDialog`, `ColorDialog`; the lists, their context menu and the rename dialog both palettes share (`Ed_ObjectList`); the strings, parts and numbers both read (`Ed_LoadRegions`: DDX tables over `WorldEditStrings.txt` and `WorldEditLayout.txt`) |
| `games/warcraft-3/editor/ed_camera.c` | The Camera palette (Create Camera, View Selected Camera, Set Camera to Current View), a camera's target dragged, the cameras' lines, `CameraPropsDialog` with its preview |
| `ed_doc.c` | `Ed_Modify` (`CMD_MODIFY`): a record of the list replaced, self-inverse, as one edit (the properties dialogs use it too); `ed_places` gains the two files |
| `ed_view.c` | `Ed_ViewCamera`, `Ed_SetView`: a camera from the view and back; the selected region white; the cameras' markers; `Ed_PickMarker` by layer |
| `ed_ui.c`, `ed_we.c` | The Layer menu's two items, the palettes as a table (`ed_palettes`), the undo names; `[RegionBrushes]` and `RegionIcon` read with the other palettes |
| `games/warcraft-3/common/w3_mapfiles.c` | `W3_ReleaseRecord` for regions and cameras, as the history frees them |
| `tools/maptool_regions.inc` | `maptool -regions`, `-cameras`: a map's against the rules; `-add` adds one of each as the palettes do |

- **World Editor's data.** `[RegionBrushes]` (retail: `0=WESTRING_ADD,ReplaceableTextures\WorldEditUI\LocationBrush00`)
  makes the Region palette's one button; `[WorldEditArt]`'s `RegionIcon` is the dialog's icon. `WorldEditLayout.txt`'s
  `[RegionPropsDialog]` (retail 214 by 275), `[CameraPropsDialog]` (244 by 325: a row per value, `CamValRowStart`,
  `CamValRowHeight` 22 apart, the preview checkbox `SnapCheck_Pos` below them) and `[ColorDialog]` place every
  label, field and button; a field the layout gives only a width (`MinXEditWidth`, `CamValEdit_Size`, `ColorEditWidth`)
  takes `[StandardEditBox]`'s height. A key the layout lacks is logged and stays 0. The weather effects are
  `TerrainArt\Weather.slk`'s, named as Map Properties names them; the ambient sounds are the map's `war3map.w3s`.
- **Regions.** With Add chosen, a drag draws a region over the 32-unit grid cells it touched, at least one cell, and
  places it; Add stays chosen until it is clicked again or Escape. Without it, a press inside a region selects it and
  drags it by grid steps; a press within `ED_EDGE_GRAB` (5) pixels of the selected region's side resizes it by that
  side (or two at a corner), its edges kept on the grid and at least a step apart. Delete removes it. A double click
  on a list row, or the context menu's Edit Region Properties (`WESTRING_REGION_CM_EDITPROPS`), opens
  `RegionPropsDialog`: the name, the four edges (a typed edge goes to the nearest grid line, left kept left of right),
  Edit Color (`ColorDialog`: red, green and blue fields over the colour), the weather checkbox with its effect and the
  ambient sound checkbox with its sound. OK is one edit, none when nothing changed; a name of spaces only or one
  another region has keeps the dialog up with World Editor's warning on the status bar.
- **The list's context menu**: Edit, View (`_CM_VIEW`: the view centred on the region, or turned to the camera),
  Rename (a name dialog with the same two warnings, `WESTRING_REGIONSPACES` and `WESTRING_REGIONEXISTS`) and Delete,
  for cameras their `WESTRING_CAMERA_CM_*` texts. It opens leftward when it would run off the window, as Windows does.
- **Cameras.** Create Camera makes a camera of the view: its target, rotation (90 minus the view's yaw), angle of
  attack (270 minus its pitch), distance, roll and horizontal field of view; far clipping the editor's 5000. A press
  on a camera's target marker selects it and drags its target. View Selected Camera turns the view to it; Set Camera
  to Current View gives it the view's values, its name and near clipping kept. `CameraPropsDialog` edits the name and
  the nine values; with the preview checked the view is the camera the fields make. Each camera shows as a marker on
  its target and a line towards its eye.
- **A new one's name and values** (`W3_NewRegion`, `W3_NewCamera`). A region takes the index one past the highest the
  file holds, the name `WESTRING_REGION` and that index in three digits ("Region 006"; "Gebiet 006" in German), red
  128, green 128, blue 255 with end byte 255, no weather and no sound. A camera takes `WESTRING_CAMERA` and one past
  the highest number its word already has, from 001, near clipping 100, no roll and no z offset.
- **The game's script.** World Editor writes a `gg_rct_<name>` global for each region and a `gg_cam_<name>` for each
  camera into `war3map.j` when it saves. The editor does not write the script: a region or camera added or renamed
  here has no global until the script is generated, which is [M6](#milestones)'s. The game plays such a map as it
  played it before (`process_map_launch.regions_map_plays_like_the_direct_launch`).
- **How close.** `maptool -regions` and `-cameras` over the 284 maps the 1.29.2 install plays: the 187 below its
  `Maps` folder, the 44 Reign of Chaos and 53 Frozen Throne campaign maps of `War3Local.mpq` and `War3x.mpq`
  (`War3xLocal.mpq`'s 53, which replace those of `War3x.mpq`, hold the same regions and cameras and are counted once).
  - 13,712 regions in 126 maps, and every one keeps every rule: edges on the 32-unit grid from world zero, at least
    32 wide and high, end byte 255, an index of its own, a weather effect `Weather.slk` lists or none, a sound the
    map's `war3map.w3s` holds or none. 108 are still named "Region NNN", all with NNN their index; 92 have World
    Editor's colour (the other 16, all of `(6)UpperKingdom.w3x`, are white); 20 are one cell.
  - 2,360 cameras in 107 maps, all with near clipping 100. 197 in 49 maps carry a z offset and 6 in 4 maps a roll,
    which the maker set in the dialog. 92 hold the game's default view (rotation 90, angle of attack 304, distance
    1650, field of view 70, far clipping 5000).
- **TODO**, not settled by the maps or not in World Editor's data:
  - whether a drag takes the cells it touched or the nearest grid lines (the maps' edges are all on the grid);
  - whether new indices count on from the highest or from a counter of World Editor's own: 51 of the 126 maps leave
    indices unused;
  - whether new camera numbers count on from the highest, from the count, or fill the lowest free one: the 62
    cameras in 21 maps still named "Camera NNN" do not tell;
  - that a German World Editor names a new region "Gebiet 000" after `WESTRING_REGION`: the maps were all saved by an
    English one;
  - a typed edge off the grid; whether names compare ignoring case;
  - the palettes are World Editor's own dialog resources, not in its data, so their arrangement is not compared; nor
    are how near an edge grabs a region, the look of the camera markers, or the Layer menu's keys (R and C are the
    letters the strings underline);
  - `ColorDialog`'s menu of named colours, the lists' Sort by Name and the cameras' Duplicate are not made; whether
    World Editor's Edit Color opens this dialog or Windows' colour chooser is not compared;
  - a camera from the view has z offset 0 and far clipping 5000 whatever World Editor's view would give.

```bash
build/bin/maptool -regions "Maps/Scenario/(4)WarChasers.w3m" -data War3.mpq -v     # counts per rule, first break
build/bin/maptool -cameras "Maps/FrozenThrone/Scenario/(6)BlizzardTD.w3x" -v
build/bin/maptool -add Maps/Launch-direct.w3m -region -64,-64,64,64 -camera 0,0 -save Maps/Launch-regions.w3m
```

- **Checks.** `editor.new_regions_and_cameras_follow_world_editor`, `editor.regions_and_cameras_read_their_data_and_save`,
  `editor.draws_moves_and_resizes_regions_by_mouse`, `editor.region_properties_and_rename_by_mouse` and
  `editor.creates_moves_and_edits_cameras_by_mouse` in `make test-commands` (`test_editor_regions.c`, 393 assertions),
  each in both editions on the pathing maps, whose `war3map.w3r`, `war3map.w3c` and `war3map.w3s` hold two regions
  (one with a sound, one with weather), two cameras and a sound. The fixture data differs from retail and per
  edition: the strings end in `-R` or `-X`, `[RegionBrushes]` and `RegionIcon` name icons of their own, and the four
  layout sections' numbers are moved off retail's (by 3 more in The Frozen Throne, whose `CameraPropsDialog` is 30
  taller again to hold its rows). Covered by mouse and keyboard through the real event path: R and the Layer menu;
  a drag drawing a region on the grid with its name, index and colour; Escape; select, move by grid steps, resize by
  a side; the Edit menu's undo, Ctrl+Y, Delete; the context menu on a row; `RegionPropsDialog` with a new name, a
  weather effect, the sound unchecked and red from `ColorDialog` as one edit; the rename dialog refusing spaces;
  Create Camera, a camera's target dragged, View Selected Camera, Set Camera to Current View after a pan,
  `CameraPropsDialog` by double click with its rows `CamValRowHeight` apart, a new distance and the preview, OK, undo
  and Delete. After every undo the map saves byte-identical to the archive it was read from; with the edits it saves
  and reads back through the codecs. `process_map_launch.regions_map_plays_like_the_direct_launch`
  (`make test-wc3-map-launch`) plays `Maps\Launch-regions.w3m`, the direct launch map with a region and a camera
  added by `maptool -add`.

### Object properties

World Editor's properties dialogs for a placed object: Unit Properties (`WESTRING_UNITPROPS`) for a unit, building,
hero, item or start location of `war3mapUnits.doo`, Doodad Properties (`WESTRING_DOODPROPS`) for a doodad or
destructable of `war3map.doo`. A double-click on a placed object, or Edit > Edit Properties
(`WESTRING_MENU_EDITPROPS`) with one selected, opens the one for the selection. **TODO:** World Editor's accelerator
for it is in its code, not its data; the menu item has no key.

![Unit Properties of a gold mine on Twisted Meadows in a German install: its icon and name, owner Neutral Passive, facing 270, hit points 100 of 150000, Normal acquisition, 10000 gold and no custom colour, with an Items Dropped page beside General](images/editor-m3-objprops.jpg)

The picture is a hidden-window run on `(4)TwistedMeadows.w3x` with a local patch (not committed) that selects its
gold mine (`war3mapUnits.doo` record 3) and opens the dialog.

- **Its parts.** `UI\WorldEditLayout.txt`'s `[UnitPropertiesDialog]` and `[DoodadPropsDialog]` (the same in both
  editions): `Dlg_Size`, `Tabs_Pos`/`_Size`, `Pane_Pos`/`_Size`, and per area its controls' `_Pos` and `_Size`
  relative to the area and its height (`NameAreaH`, `OwnerAreaH`, `RotationAreaH`, `HPAreaH`, `ManaAreaH`,
  `LevelAreaH`, `AcqAreaH`, `ResourceAreaH`, `WaygateAreaH`, `ColorAreaH`, `InvSlotH`; the doodad's `NameAreaH`,
  `VariationAreaH`, `RotationAreaH`, `ScaleAreaH`, `HPAreaH`). The attributes sit at `AttArea_Pos` from the page, to
  the right of hit points and mana. The waygate menu's size key is spelled `WayGateRegionMenu_Size` in retail. A key
  the file lacks is logged (`ed_objprops_data.c`). The General page shows the areas the object has, top to bottom;
  the retail areas can sum to more than `Pane_Size` (a unit's name, owner, facing, hit points, acquisition and colour:
  181 of 170 pixels), so the dialog, its tab frame and its buttons grow by the difference. **TODO:** World Editor's
  growing is its code's; not compared. Labels are at least their text wide, as in Map Properties, so a German
  `WESTRING_DP_SCALE` ("Skalierung (%)") runs under the X label that its 50-pixel `ScaleLabel_Size` leaves room for.
- **Its texts.** `UI\WorldEditStrings.txt`: the tabs `WESTRING_UPTAB_GENERAL`, `_INVENTORY`, `_DROPTABLE` and
  `WESTRING_DPTAB_*`; `WESTRING_OWNER`, `WESTRING_UPROPS_ROTATION`, `_HITPOINTS`, `_HPINFO` ("of %d"), `_MANA`,
  `_MPINFO`, `_LEVEL`, `_LEVELINFO`, `_DEFATTS`, `_STR`, `_AGI`, `_INT`, `_ACQUIRERADIUS`, `_AR_NORMAL`, `_AR_CAMP`,
  `WESTRING_GOLDAMOUNT`, `_WAYGATEACTIVE`, `_WAYGATEDEST`, `_NOREGIONS`, `_CUSTOMCOLOR`, `WESTRING_UNITCOLOR_00` to
  `_11`, `WESTRING_NONE`, `_DROPTABLE*`, `_INVENTORY`, `_INVSLOT`; `WESTRING_VARIATION`, `WESTRING_ROTATION`,
  `WESTRING_DP_SCALE`, `_X`, `_Y`, `_Z`, `WESTRING_DP_LIFE`, `WESTRING_DPROPS_HPINFO`. A `%d` is replaced by the
  number, not used as a format. The undo names are `WESTRING_UNDO_MODIFY_UNIT` and `_DOODAD`. **TODO:** the doodad
  dialog's rotation label is read as `WESTRING_ROTATION`; World Editor's choice is in its code.
- **Which areas.** Owner for all but items: the Unit palette's owners (the map's players, Neutral Hostile, Neutral
  Passive), and the record's own number after them when it is none of theirs (the TFT fixture's gold mine at 15, in a map
  whose neutrals are 24 to 27, shows "15"); a start location's owner is greyed. **TODO:** whether World Editor 1.29.2 lets a
  start location change player is not compared. Facing in whole degrees for all. Hit points (life percent of
  `UnitBalance.slk` `HP`), acquisition range (Normal `-1`, Camp `-2`) and custom colour for units, buildings and
  heroes. Mana (points of `manaN`) when `manaN` is not 0. Level "of `MaxHeroLevel`" (`Units\MiscGame.txt [Misc]`,
  retail 10) for a hero, and Use Default Attributes with strength, agility and intelligence (`STR`, `AGI`, `INT`) for a
  hero of a subversion 11 file. Gold when `UnitAbilities.slk`'s `abilList` has `Agld`, the waygate (active, and a
  region of the Regions layer, `war3map.w3r` as loaded or drawn) when it has `Awrp`. The Inventory page for a hero or
  `AInv`; Items Dropped for every unit, and for a destructable of a version 8 `war3map.doo`. Doodad Properties:
  variation (`numVar`, numbered from 1), facing, scale X, Y and Z in percent, and for a destructable life percent "of
  `HP`" (`DestructableData.slk`).
- **How a field is kept.** Each number shows the record as opened; only a field whose text was edited is written
  back, so a facing or scale the dialog would round keeps its stored float. `W3_SetUnitField` (`w3_units.c`, shared
  with `maptool -units -set`) writes a unit's fields in the forms the 1.29.2 maps keep: life 100% and mana equal to
  `manaN` as `-1` (the unit's own), else life at least 1 and mana at least 0; a facing taken modulo 360 and stored in
  radians; a level from 1 to `MaxHeroLevel`; gold at least 0. Attributes are written from the fields when Use Default
  Attributes is off, 0 when on. A doodad's life is 0 to 100, its scale the percentage over 100.
- **OK and Cancel.** The dialog edits a copy of the record (`W3_CopyRecord`, through the codec: encode the one record,
  decode it again). OK, or Enter in a field, compares the copy's bytes with the record's (`W3_SameRecord`): the same
  is no edit; else the copy replaces the record as one edit (`CMD_MODIFY`, `Ed_Modify`, which the Region and Camera palettes also use), its pathing and shadows
  rebuilt under the doodad as it was and as it is (`Ed_PathPlace`). Undo and redo swap the records. Cancel drops the
  copy. The press that opened the dialog is not taken as a click on it until its button is let go.
- **Not yet.** Its fields that retail maps hold but this dialog does not settle keep their values: the inventory's
  item chooser and the item sets of Items Dropped (World Editor's own dialogs; the buttons are greyed, the lists
  read-only), changed abilities and their levels (no Abilities page; `AbilLabel_*` is read by none), random units and
  items (`random`, `randGroup`, `randTable`), and a unit's or destructable's own item table edits. Variation numbering,
  the bounds of each field and the dialog's growth are World Editor's code's and not compared.

The game creates a World Editor map's units through its script: `war3map.j`'s `CreateAllUnits` and the functions after
it, which World Editor writes from `war3mapUnits.doo` on save. `games/warcraft-3/game/g_spawn.c` skips every
`war3mapUnits.doo` placement with a model (`G_MapObjectCreatedByMapScript`) unless the cvar
`wc3_load_units_from_map_data` is 1. So a unit placed ([units and items](#units-and-items)) or changed in a properties
dialog in a World Editor map plays in the game only once the editor generates those functions, a task of its own after
the Scenario script generator. A map whose script creates no units plays its placements with
`wc3_load_units_from_map_data 1`: `Maps/Launch-placed.w3m` (`tools/wc3fixturegen.py placed`: a footman of player 0
and a gold mine of Neutral Passive, 27, with 12500 gold, as World Editor places them) and `Maps/Launch-units.w3m`, the
same after `maptool -units -set 0:owner=1 -set 1:gold=7777 -save` at test-assets, spawn the footman for player 0 and 1
and the mine with 12500 and 7777 gold (`process_map_launch.placed_*`, `.units_*` in `make test-wc3-map-launch`).

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_objprops.c`, `ed_objprops.h` | The dialogs: the copy, the fields as shown and edited, the areas by kind, the pages, OK's edit and Cancel |
| `games/warcraft-3/editor/ed_objprops_data.c` | The parts, area heights and texts from World Editor's files (`Ed_LoadObjProps`), `MaxHeroLevel` |
| `ed_doc.c` | `Ed_Modify`: a record replaced as one edit (`CMD_MODIFY`), undo and redo swap it back |
| `ed_path.c` | `Ed_PathPlace`: a properties edit rebuilds under the doodad's old and new record |
| `ed_ui.c`, `ed_view.c` | Edit > Edit Properties; the double-click |
| `games/warcraft-3/common/w3_mapfiles.c` | `W3_CopyRecord`, `W3_SameRecord`: one record through its codec |
| `games/warcraft-3/common/w3_units.c` | `W3_SetUnitField`, `W3_UnitFieldByName`, `W3_UnitHas`; `HP`, `manaN`, `STR`, `AGI`, `INT` and `abilList` read |
| `tools/maptool.c` | `-units -set N:FIELD=VALUE -save` |

```bash
build/bin/maptool -units "Maps/(4)LostTemple.w3m" -data War3.mpq -set 3:gold=7777 -set 0:owner=1 -save out.w3m
```

- **Checks.** `editor.object_properties_data_follows_the_edition`, `editor.object_properties_gold_is_one_edit`,
  `editor.object_properties_owner_redraws_and_cancel_makes_no_edit`, `editor.object_properties_doodad_scale_and_life`,
  `editor.object_properties_hero_level_and_attributes` and `editor.unit_fields_are_written_as_world_editor_keeps_them`
  in `make test-commands` (`test_editor_objprops.c`), on `Pathing.w3m` and `Pathing.w3x`. The fixture sections are
  retail's with every number moved by 2 (Reign of Chaos) or 4 (The Frozen Throne), the strings tagged `-R`/`-X`;
  `UnitBalance.slk` gives `HXhe` 611 hit points, 222 mana and attributes 21, 12, 17 (TFT 722, 333, 23, 14, 19),
  `DestructableData.slk` `XBar` 55 hit points (TFT 65), `MiscGame.txt` `MaxHeroLevel` 12 (TFT 14), and `hXca` has
  `Awrp,AInv`. Covered by mouse and keyboard in both editions: a click then a double-click on the gold mine opening its
  dialog with owner and gold; 7777 typed and Enter, one edit named Modify Units; undo by the Edit menu restoring the
  map byte for byte on save, redo bringing it back; Edit > Edit Properties on the footman, its owner menu giving it to
  player 2 and the viewport drawing it in that colour, undo giving it back; Cancel dropping a typed facing and an
  unchanged OK making no edit; Doodad Properties of `XBar` with "of 55 Life", life 40% and scale X 150% one edit named
  Modify Doodads (a destructable that is no bridge stamps no pathing) and its undo; `XTst`'s facing changed with its
  16 cells rebuilt and undone; a hero from the palette with its hit points, mana, "of 12 Levels" or "of 14 Levels", a
  typed level 20 kept to `MaxHeroLevel`, in TFT its attributes written, and still keeping every rule but the level
  (`W3_UnitCheck`); `W3_SetUnitField`'s forms and names.

## M4: map properties and object data (begun)

### Map Properties

The Scenario menu (`WESTRING_MENU_SCENARIO`, between Layer and Advanced) opens World Editor 1.29.2's Map Properties
dialog (`WESTRING_MAPPROPS`) on one of its pages: Map Description, Map Options, Map Size and Camera Bounds, Map Loading
Screen and Map Prologue Screen (`WESTRING_MENU_MAPDESCRIPTION` ... `WESTRING_MENU_PROLOGUE`). The dialog works on
copies of `war3map.w3i` and `war3map.wts`; Cancel drops them. OK writes the changed fields into the copies, sets the
flag `0x400` (map properties opened), and makes one undoable edit (`CMD_PROPS`) of both files' bytes before and after,
which the Edit menu names `WESTRING_MAPPROPS`. **TODO:** World Editor's strings have no undo name for it. When nothing
differs, OK makes no edit. Undo and redo decode those bytes into the document's structs in place.

| Part | Where it comes from |
|---|---|
| Geometry | `UI\WorldEditLayout.txt`: `[MapPropsDialog]` (`Dlg`, `Tabs`, `Reset`, `Pane`), `[MP_Description]`, `[MP_Options]` (`Checks_Pos`, `CheckH`, `ChecksTotalH`; the keys after them count from the bottom of the flag checkboxes), `[FogControls]` (from `FogBase_Pos`), `[MP_Size]` (`ImageSize`, `ArrowSize`, `ArrowSpace`, `Center_Pos`), `[MP_LoadScreen]`, `[MP_Prologue]`. A page's positions count from `Pane_Pos`. Values may carry `//` comments |
| Texts | `UI\WorldEditStrings.txt`: the tabs (`WESTRING_MAPTAB_*`) and their Reset buttons (`*_RESET`), every label and choice (`WESTRING_MAPFLAG_*`, `WESTRING_MAPOPTIONS_*`, `WESTRING_FOGSTYLE_*`, `WESTRING_GAMEDATASET_*`, `WESTRING_LOADSCREEN_*`, `WESTRING_PROLOGUE_*`, `WESTRING_MODIFYCAMERABOUNDS`, `WESTRING_CAMERABOUNDSADJUST_ADD`/`SUB`) |
| Choices | `UI\WorldEditData.txt`: `[LoadingScreens]` (98 rows `NN=expansion,WESTRING_KEY,sequence,model`; the rows after `//#LINENOBETA` have expansion 1), `[PrologueScreens]` (1 row), `[MapSizes]` (`SizeNN=area,WESTRING_MAPSIZE_*`, 9 rows), `[SoundEnvironment]` (each tileset letter's environment, all `Default`), `[TileSets]` (the light environments), `[WorldEditColors]` `MapSizeDlg_BorderOverlay` and `MapSizeDlg_CameraBounds` (A,R,G,B); `TerrainArt\Weather.slk` (`effectID`, `name`: 21 effects) and `UI\SoundInfo\EnvironmentSounds.slk` (`EnvironmentType`, `DisplayText`), the same in both editions |

The pages:

- **Description**: name, suggested players, description, author (fields), whether The Frozen Throne is required
  (`0x4000`), the map's save count and the editor version that saved it. **TODO:** World Editor's `ExpansionText`
  (why a map needs the expansion) comes from its code.
- **Options**: the five map flags in `WorldEditStrings.txt`'s order: hide the minimap in previews (`0x1`), masked
  areas partially visible (`0x10`), waves on cliff shores (`0x800`) and on rolling shores (`0x1000`), the item
  classification system (`0x8000`). From format 25: terrain fog (`0x2000`) with its style, Z start, Z end, density and
  colour; global weather (a `Weather.slk` effect, `0` none); a custom sound environment (an `EnvironmentType`, empty
  none); a custom light environment (a tileset letter, `0` none); the water tint (`0x10000`) and its colour; the game
  data set (`0` default, `1` custom, `2` melee; `-1` shows the default). Turning weather on takes the first effect,
  the sound environment `[SoundEnvironment]`'s for the map's tileset, the light environment the map's tileset.
  **TODO:** World Editor's first choices, its data set menu (which also has `*_V0` strings), and the colour buttons
  (Windows' colour dialog; greyed, the colours kept) are not compared.
- **Size and camera bounds**: the terrain scaled into `ImageSize`, the border overlay over the camera margins, the
  camera bounds' outline, and two arrows a side (out, in) that move a margin by one tile while Modify Camera Bounds is
  checked and the camera bounds stay in order; the size name (the first `[MapSizes]` row whose area holds the playable
  area), the playable and full sizes. **TODO:** the minimap under the image, where World Editor puts the margin labels
  (`BorderLabel_Size` only), how it counts the size name; Modify Map Bounds resizes the terrain and is greyed.
- **Loading screen**: the default screen (`background` -1, no model), a campaign screen (`background` is the
  `[LoadingScreens]` row; the game reads it so in both formats, `hud_loading.c`) or, from format 25, an imported model
  (`war3map.imp`'s `.mdx` and `.mdl` files, under `war3mapImported\` for flags 5 and 8); then title, subtitle and text.
  A format-18 map lists only the rows without the expansion. **TODO:** whether World Editor lists models only.
- **Prologue screen**: from format 25 the default or a `[PrologueScreens]` model; then title, subtitle and text.
  **TODO:** no 1.29.2 map has a campaign prologue screen.
- The Preferences page (`[MP_Prefs]`) keeps nothing in `war3map.w3i` and is left out (**TODO**). Reset is greyed
  (**TODO:** World Editor's per-page defaults are its code's).

A text field shows its `war3map.wts` entry when it holds a `TRIGSTR_` reference, with the file's CR LF as one line
break. OK writes a changed text into that entry in place; an empty field given text takes a new entry, numbered one
past the highest, as `TRIGSTR_%03u`, in the file's line ends. A reference the file lacks, or a text longer than the
field's 2,048 bytes, shows read-only and is logged. A map without a `war3map.wts` keeps its texts in `war3map.w3i`.

Read off the 187 maps of the 1.29.2 install (`maptool -props`):

- every map's playable area is its terrain's tiles less the four margins, and its camera bounds lie 512 inside the
  playable area's left and right edges and 256 inside its bottom and top, in the order lower left, upper right, upper
  left, lower right (`W3_CameraBounds`); 80 maps keep World Editor's default margins 6 6 4 8;
- 830 of the ten text fields are `TRIGSTR_` references, none literal, every one resolving; 824 have three digits;
- terrain fog `0x2000` (the 20 maps with it have fog fields off the defaults: 3000, 5000, 0.5 and black otherwise in
  95, 1000, 8000 and 0 in 20), The Frozen Throne required `0x4000` (all 142 of format 25) and the water tint `0x10000`
  (the 7 with tinted water); the item classification bit `0x8000` follows by elimination (**TODO**);
- the longest text is 426 bytes (Blizzard TD's loading screen text);
- 76 of the German install's maps start `war3map.wts` with UTF-8's byte order mark re-encoded through CP1252
  (`C3 AF C2 BB C2 BF`), the Polish ones through CP1250; the `STRING` line after it is an entry the maps refer to, so
  the codec takes either as a byte order mark (`w3_mapfiles.c`).

| File | What it does |
|---|---|
| `games/warcraft-3/common/w3_props.c`, `w3_props.h` | `W3_CameraBounds` and `W3_CameraFits` (the playable area and camera bounds from the margins), `W3_TrigStr`, `W3_TextOf`, `W3_SetText` (a text into its `war3map.wts` entry or a new one), `w3_prop_texts` (the ten text fields), the flags `common/mapinfo.h` does not name (`W3I_*`) |
| `games/warcraft-3/editor/ed_props.c`, `ed_props.h` | The dialog: its pages, the copies, OK's edit (`CMD_PROPS`, `Ed_PropsApply`, `Ed_PropsFree`) |
| `games/warcraft-3/editor/ed_props_data.c` | What World Editor's data gives it (`edp`): the parts with their origins, the strings, screens, sizes, weather, sound environments, colours |
| `ed_ui.c`, `ed_doc.c`, `ed_we.c` | The Scenario menu; the edit's undo and redo; the data read with the strings. `Ed_Grey` also greys checkboxes, radio buttons and drop-downs |
| `tools/maptool_props.inc` | `-props`: the bounds against the margins and the texts' count; `-set FIELD=TEXT` and `-margins L,R,B,T` change them as the dialog does, `-save` writes the map |

```bash
build/bin/maptool -props "Maps/(4)LostTemple.w3m"   # bounds fit, texts: 4 references ...
build/bin/maptool -props Launch-direct.w3m -set "name=Launch props" -margins 3,5,2,4 -save Launch-props.w3m
```

- **TODO**, the editor's font: the layout's widths are for World Editor's MS Sans Serif. A label, checkbox or radio
  button at least fits its text; tabs wider together than `Tabs_Size` share it evenly, their texts cut.
- **TODO**, word wrap: Nuklear's edit box breaks lines only at the text's own line ends, so a long description or
  loading screen text runs on past the box's right edge, where World Editor's edit control wraps it.
- **Checks.** `editor.map_properties_data_follows_the_edition`, `editor.map_properties_edit_the_map_as_one_edit`,
  `editor.map_properties_cancel_and_unchanged_ok_make_no_edit`, `editor.map_properties_arrows_move_the_camera_bounds`
  and `editor.map_properties_texts_and_bounds_follow_world_editor` in `make test-commands` (`test_editor_props.c`).
  The fixture layouts move every number of the dialog's sections off retail's (by 2 in Reign of Chaos, 4 in The Frozen
  Throne, with heights, image and arrows of their own); strings carry `-R` and `-X`; `[LoadingScreens]`,
  `[MapSizes]` (20, 600, 999999), `[SoundEnvironment]`, the two colours, `Weather.slk` and `EnvironmentSounds.slk`
  have rows of their own. By mouse and keyboard in both editions on the pathing maps: the author's `TRIGSTR_002`
  edited in place, a flag, the default loading screen, a new entry 13 for the empty prologue title; OK as one edit,
  Undo back to a save identical to the map, Redo and a save holding it; Cancel and an unchanged OK make no edit; on
  `Launch-direct.w3m` the arrows grey until Modify Camera Bounds, then move the margins with the playable area, the
  size name and the camera bounds after them. `process_map_launch.props_map_plays_like_the_direct_launch` (`make
  test-wc3-map-launch`) plays `Launch-props.w3m`, made by `maptool -props -set -margins -save` at fixture time.
- **Not yet.** Resizing the map (Modify Map Bounds), the colour choosers, Reset, the Preferences page; the Scenario
  menu's Player Properties, Force Properties, Tech Tree, Ability and Upgrade settings (`ScenarioDialog`).

### Object Editor

The Module menu (`WESTRING_MENU_MODULE`, after Advanced) opens World Editor 1.29.2's Object Editor
(`WESTRING_MENU_OBJECTEDITOR`, F6; **TODO:** World Editor's accelerator is its own) as a window of `[ObjectEditor]`'s
`Dlg_Size` titled `WESTRING_OBJECTEDITOR`, which moves, sizes and closes. It has an Edit menu of its own, a tab per
kind (Units, Items, Destructables, Doodads: `WESTRING_OE_TYPECAT_*`) along `Tabs_Pos`, and from `Pane_Pos` down the
tab's objects as a tree on the left and the chosen object's fields on the right. Every field comes from the kind's
`*MetaData.slk`, every text from `WorldEditStrings.txt`; nothing about a field is in C.

| Part | Where it comes from |
|---|---|
| Fields | `Units\UnitMetaData.slk` (units and items, picked by `useUnit`, `useBuilding`, `useHero`, `useItem`), `Units\DestructableMetaData.slk`, `Doodads\DoodadMetaData.slk`, read through one schema (`w3_meta_schema`): `ID` (the modification's id), `field` and `slk` (the column and table a standard object's value comes from: `UnitData`, `UnitBalance`, `UnitUI`, `UnitWeapons`, `UnitAbilities`, `ItemData`, `DestructableData`, `DoodadData`, or `Profile`, the race and item `*Func.txt` and `*Strings.txt` files), `index` (the element of a comma list when another field reads the same cell, as `ubpx` and `ubpy` share `Buttonpos`), `category`, `displayName`, `type`, `minVal`, `maxVal`, `stringExt`, `repeat` (a doodad's numbered columns `vertR01` ...) |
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
  clamped to `minVal` and `maxVal`). A `stringExt` field (names, tooltips) goes into its `war3map.wts` entry, a new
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
| `tools/maptool_objects.inc` | `maptool -objects`: every object file of a map against the metadata; `-new BASE`, `-obj ID.FIELD=VALUE` and `-place ID,X,Y,PLAYER` edit it as the editor does, `-save` writes the map |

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
  tables' value. The second sets a Footman's hit points through Enter and the value dialog (one edit named Object
  Editor, the value purple), undoes it to a save identical to the map, redoes it, resets the field from the window's
  Edit menu, copies and pastes (`h002`), deletes, makes a new unit named in the dialog (its name a new `war3map.wts`
  entry, listed in the Unit palette), undoes all to a save identical to the map, redoes all and saves a map whose
  `war3map.w3u` holds it. `process_map_launch.objects_map_plays_its_custom_units` (`make test-wc3-map-launch`) plays
  `Launch-objects.w3m`, made by `maptool -objects` at fixture time: with `wc3_load_units_from_map_data` the Footman
  has 777 hit points and the custom `h000` 555.
- **Not yet.** The Abilities, Buffs/Effects and Upgrades tabs (`w3a`, `w3h`, `w3q`, with levels); the Reset button
  (`Reset_Pos`), Rename, Reset All, the raw data toggle (`WESTRING_MENU_OE_TOGGLERAWDATA`), the toolbar's New buttons
  (`ToolBarIcon_OE_New*`), icons in the tree; the bases in the new object dialog as palettes rather than a list; a
  custom object's changed race, model or icon in the Unit palette (its base's are used).

## M5: the map script (built)

### Script

The Module menu (`WESTRING_MENU_MODULE`, after Advanced) shows the map's `war3map.j` (or `scripts\war3map.j`) in the
Trigger Editor's window: Trigger Editor (`WESTRING_MENU_MODULE_SCRIPTS`, F4) opens it between the toolbar and the
status bar, titled `WESTRING_MODULE_SCRIPTS`, with the label `WESTRING_CUSTOMSCRIPT_TEXT` over the text and the line
numbers beside it; Close Module (`WESTRING_MENU_CLOSEMODULE`) or its close box shut it, and closing the map does too.
A map without a script, as [New Map](#new-map) makes it, gets an empty `war3map.j` when the window opens; the map
stays unchanged until something is typed or pasted in.
While the caret is in the text, plain keys (Delete, the layers' letters, F4) are the text's; Ctrl shortcuts stay the
editor's, so Ctrl+Z is the editor's Undo, never Nuklear's.

**TODO, what this window stands in for:** World Editor 1.29.2 never shows `war3map.j`. Its Trigger Editor lists the GUI
triggers of `war3map.wtg` and the custom script code of `war3map.wct`, and writes `war3map.j` from them at every save.
Until M6 reads and writes those files, this window edits the script itself; the label is the one World Editor puts
over the map's custom script code.

- **The bytes as they are.** The text is `war3map.j`'s bytes, unchanged. World Editor ends many lines with CR LF
  (the section banners, `function ... returns nothing`), so the editor's font bakes U+000D, NotoSans' empty glyph
  (`ed_glyphs`, `ed_main.c`): left out, the font's fallback drew a `?` at each of those line ends. The gutter counts
  `\n` as `jass_check` counts lines, so an error's line is the gutter's.
- **One edit per run of typing.** The window's text is the document's script: a change goes into `war3map.j` on the
  frame it is typed. The first change of a run makes an edit (`CMD_SCRIPT`, `edScriptCmd_t`: the bytes it replaced
  and their replacement, after the common start and end), which grows while the caret moves only with the typing. A
  caret moved by mouse or arrow key, Undo or Redo, a save, test-play, Validate, closing the window or the map ends it.
  The Edit menu names it `WESTRING_UNDO_MODIFY_TRIGGER` (**TODO:** not compared with World Editor's Undo). Whatever
  else changes `war3map.j` (as the Scenario dialogs will, for World Editor's generated functions) calls `Ed_ScriptReload` after its edit and its
  Undo and Redo, so the window and the document never hold two copies.
- **The check** is `jass_check` (`games/warcraft-3/jass/jcheck.c`): the VM's own parser over `Scripts\common.j`, then
  `Scripts\Blizzard.j`, then the map's script, each against the declarations of those before it, without running it.
  The bases are the map's own when it imports them, else the edition's archives' (The Frozen Throne finds
  `War3x.mpq`'s first). A base the data lacks is one `UNKNOWN` error, so a script never passes unchecked. The errors
  are World Editor's compile errors, named as `WESTRING_SCRIPTERR_<name>` in `UI\WorldEditGameStrings.txt`:

  | Code | When |
  |---|---|
  | `SYNTAX` | a line no other code fits, such as a statement outside a function |
  | `EXP_THEN`, `EXP_ENDIF`, `EXP_ENDLOOP`, `EXP_EXTENDS`, `EXP_FUNCTION`, `EXP_STATEMENT`, `EXP_VAR_NAME`, `EXP_FUNC_NAME` | the parser's first error in a script: it stops there |
  | `EXP_TYPE` | a type no declaration names |
  | `UNDECLARED_IDENTIFIER` | a name used before or without its declaration |
  | `REDEFINITION` | a type, global, native or function declared twice |
  | `ARG_COUNT` | a call with more or fewer arguments than the function takes |
  | `UNKNOWN` | the check could not run |

  It runs on File > Validate Map Triggers (`WESTRING_MENU_VALIDATE_MAP_TRIGGERS`; **TODO:** where World Editor puts it
  is its code's), before Save and Save As when `war3map.j` changed, and before Test Map (Ctrl+F9); once per change of
  the script. **TODO:** World Editor's answer to a script that passes is its code's (its data has no such string); the
  editor shows nothing.
- **Nothing is saved while it fails.** A save shows the errors and leaves the file as it was, with
  `WESTRING_ERROR_CANTSAVE` in the status bar; Test Map shows them and starts nothing, with
  `WESTRING_ERROR_TESTABORTED_SCRIPTERRS`. An unchanged script is not checked: a map opened and saved stays
  byte-identical, whatever its script.
- **ScriptErrorDialog** as `UI\WorldEditLayout.txt`'s `[ScriptErrorDialog]` places it, titled `WESTRING_SCRIPTERRORS`:
  the map's name (`NameLabel`), the count (`InfoLabel`: `WESTRING_COMPILE_ERROR_SING` or `_MULT`, `%d` the number), the
  list of messages (`List_Pos`, `ListH`; an error in `common.j` or `Blizzard.j` names its file first), the chosen
  error's script with its line marked, and from the bottom left `WESTRING_SCRIPTERRORS_LINE` (`LineLabel`) and the line
  (`LineText`); OK at `[OKCancelButtons]`' right place. OK shows the window at the error's line, the caret at its start,
  the text taking the keyboard. **TODO:** the script view between the list and `BottomH` is the editor's reading of the
  gap the layout leaves there; World Editor 1.29.2's dialog is not compared.
- **GUI triggers.** A map with `war3map.wtg` and `war3map.wct` keeps both byte for byte. Its first change in the
  window shows, once per map, that World Editor would write `war3map.j` again from them:
  `OWWSTRING_WARNING_GUITRIGGERS` from the editor's own `UI\OpenWorkWorkEditStrings.txt`
  (`games/warcraft-3/share/UI/`, World Editor's data has no such message), in a box as wide as `[StringDialog]`.

Found in 1.29.2's data and maps:

- `[ScriptErrorDialog]` is the same in all four archives: `Dlg_Size=400,375`, `Border=5`, `BottomH=28`,
  `NameLabel_Pos=5,5` and `_Size=390,16`, `InfoLabel_Pos=5,22` and `_Size=390,16`, `List_Pos=5,40`, `ListH=120`, and
  "relative to bottom left" `LineLabel_Pos=5,20`, `_Size=30,16`, `LineText_Pos=35,21`, `_Size=50,16`.
- `War3.mpq` and `War3x.mpq` hold the same `Scripts\common.j` (178,677 bytes) and `Scripts\Blizzard.j` (452,936);
  `War3Local.mpq` and `War3xLocal.mpq` hold neither.
- The menu, window, count and line strings are in `UI\WorldEditStrings.txt`; `WESTRING_SCRIPTERRORS` and the 52
  `WESTRING_SCRIPTERR_*` messages in `UI\WorldEditGameStrings.txt`. The German `War3xLocal.mpq` lacks
  `WESTRING_SCRIPTERR_UNDECLARED_IDENTIFIER`, `_REDEFINITION` and `_RETURN_TYPE` (the editor shows the key, logged).
- `maptool -script` checks all 374 maps of the install with no error: the 187 under `Maps` outside `Maps\Download`
  (`.w3m` against `War3.mpq`, `.w3x` against both), the 150 campaign maps in `War3Local.mpq` (44), `War3x.mpq` (53)
  and `War3xLocal.mpq` (53), and the 37 downloaded maps, about half a second each.

| File | What it does |
|---|---|
| `games/warcraft-3/editor/ed_script.c`, `ed_script.h` | The window, a run of typing as one edit (`CMD_SCRIPT`, `Ed_ScriptApply`, `Ed_ScriptReload`), the check (`Ed_ScriptCheck`, `Ed_ScriptReady` before a save or test), ScriptErrorDialog and the GUI-trigger warning; `[ScriptErrorDialog]` through a DDX schema |
| `games/warcraft-3/jass/jcheck.c`, `jass_api.h` | `jass_check`: sources in order, the first `max` errors with their source and line; `jass_checkname`: a code's `WESTRING_SCRIPTERR_` name |
| `ed_ui.c`, `ed_doc.c`, `ed_we.c` | The Module menu, Validate in the File menu, F4; the edit's undo and redo, the check before `Ed_Write`, the window closed with the map; the strings and the layout |
| `games/warcraft-3/share/UI/OpenWorkWorkEditStrings.txt` | The editor's own strings, for what World Editor's data has no text for |
| `tools/maptool_script.inc` | `maptool -script`: the check over a map; `-j FILE` puts another script in its place, `-save` writes the map only when it passes |

```bash
build/bin/maptool -script "Maps/(4)LostTemple.w3m" -data War3.mpq                    # script ...: 0 errors
build/bin/maptool -script "Maps\Campaign\Human01.w3m" -mpq War3Local.mpq -data War3.mpq
build/bin/maptool -script Launch-direct.w3m -data War3.mpq -j edited.j -save Launch-script.w3m
```

- **Checks.** In `make test-commands` (`test_editor_script.c`), by keyboard and mouse in both editions:
  `editor.script_is_typed_undone_and_saved_as_maptool_saves_it` (Module > Trigger Editor or F4, a click and Home, a
  timer trigger typed as one edit, a click ending the run and a second edit, Undo by the menu item named Modify
  Trigger and Redo, Validate passing, Save As writing exactly the bytes of `Maps\Launch-script.w3m`);
  `editor.script_errors_show_at_their_line_and_block_saving` (a broken function: ScriptErrorDialog's count, message,
  line and gaps per edition, a second row chosen in Reign of Chaos, OK going to the line, Test Map and Save As
  refused with World Editor's messages, Undo back to a save identical to the map);
  `editor.script_of_a_map_with_gui_triggers_warns_once` (the Codec maps: the warning once, `war3map.wtg` and
  `war3map.wct` kept); `editor.script_strings_and_layout_follow_the_edition`;
  `editor.jass_check_finds_world_editors_errors_at_their_lines`. The editor's fixture archives hold their own
  `Scripts\common.j` and `Blizzard.j` (`resources-src/EditorData/War3/Scripts`), cut to what the fixture maps call;
  The Frozen Throne's `common.j` adds `FrozenThroneFixtureNative`, so a script calling it passes there only.
  `process_map_launch.script_edited_map_runs_its_trigger` (`make test-wc3-map-launch`) plays
  `Launch-script.w3m`, which `maptool -script -j -save` makes at fixture time from the same edit
  (`tools/wc3fixturegen.py script`): half a second in, its timer trigger gives player 1 3,217 gold.
- **Not yet.** The GUI Trigger Editor (M6), which this window stands in for. The check covers the declarations and the
  parser's errors; World Editor also checks types (`ARG_TYPE`, `TYPE_MISMATCH`, `RETURN_TYPE`, `NEED_RETURN`,
  `SET_CONST`, `NOT_ARRAY` and more of its 52 codes), so a script it refuses for a type error passes here (**TODO**).
  The script view in the dialog shows one error's lines; find and replace, word wrap and syntax colouring are not
  there.

## Scripted control

An agent or a test drives the editor's real GUI from a command file, also with a hidden window. `com_cmdfile` names
the file; the editor reads it once a frame, runs it and deletes it ([runtime](architecture/runtime.md)). The host's
commands queue SDL events, which the editor gets after the frame's commands and before it draws, as it gets a hand's;
the module's commands turn world units into those pixels and print the state. Each command logs one line on stderr
(`editor: ...`); one that cannot run logs `editor: error: ...`, queues nothing and does not wait.

```bash
# a copy of the install's map in the user's maps (~/.local/share/warcraft-3/Maps on Linux): never edit the install's
mkdir -p /tmp/oww-editor "$APPDATA/warcraft-3/Maps/Scripted"
cp "D:/Warcraft III (Legacy)/Maps/FrozenThrone/(4)TwistedMeadows.w3x" "$APPDATA/warcraft-3/Maps/Scripted/Meadows.w3x"
build/bin/openwarcraft3 -data "D:/Warcraft III (Legacy)" -tft -editor 'Maps\Scripted\Meadows.w3x' \
  +set vid_hidden 1 +set com_cmdfile /tmp/oww-editor/cmd +com_frame_limit 6000 2> /tmp/oww-editor/log
printf 'ed_state\n' > /tmp/oww-editor/cmd.tmp && mv /tmp/oww-editor/cmd.tmp /tmp/oww-editor/cmd
```

Write each script under another name and rename it into place, so a half-written file is never read. The pixels of
menus, buttons and list rows come from a screenshot (`screenshot` in the script writes `screenshots/shotNNNN.jpg`);
points on the map are given in world units.

| Command | Arguments | What it does |
|---|---|---|
| `ed_move x y` | window pixels | The pointer there; with a button held, a drag |
| `ed_press [button] [clicks]` | `left` (when left out), `middle` or `right`; clicks 1 when left out | A button down where the pointer is |
| `ed_release [button] [clicks]` | as `ed_press` | The button up |
| `ed_click [x y] [button] [clicks]` | as above; without `x y` where the pointer is | The pointer there and the button down, up a frame later |
| `ed_dblclick [x y] [button]` | as above | Two clicks, the second press and release with SDL's count of 2 (Nuklear's double click) |
| `ed_wheel n` | notches, positive away from the user | The wheel: the view zooms in, a list scrolls up |
| `ed_key combo` | `ctrl+z`, `ctrl+shift+s`, `Return`, `Escape`, `F5`, `Page Up`: `ctrl`, `shift`, `alt` (the left keys), then a key by SDL's name for it (`SDL_GetKeyName`) | The keys down, modifiers first, then up a frame later; each event carries the modifiers held, and SDL's modifier state follows them |
| `ed_keydown combo`, `ed_keyup combo` | as `ed_key`, or a modifier alone (`shift`) | Keys held across later commands (Shift reverses Smooth through a stroke), then let go |
| `ed_type text` | quoted to keep a `;` or spaces at its ends; inside quotes `\"` is a quote and `\\` a backslash | Typed into the field with the keyboard, as SDL's text events of at most 31 bytes cut at a character; no key events |
| `ed_paste file` | a disk path | The file's text on the system clipboard, then Ctrl+V into the field with the keyboard: a whole `war3map.j` in one step |
| `ed_camera x y [distance]` | world units; 400 to 4000 (the wheel's zoom), the camera's own when left out | The camera's target on that point of the map |
| `ed_point x y` | world units | The pointer on the ground over that point (an `ed_move`) |
| `ed_stroke x0 y0 [x1 y1 ...]` | world units, 31 points at most | The left button pressed over the first point, the pointer along the path at most 64 units (half a tile) a frame, let go over the last: a brush paints along it, a placement under the press is dragged. The whole path is checked first |
| `ed_state` | | One line: `editor: state map= changed= dialog= focus= palette= brush= tile= cliff= shape= size= object= owner= selected= view= window=WxH pointer=x,y ground=x,y doodads= units= regions= cameras= history=done/count status="..."` |

`ed_camera`, `ed_point`, `ed_stroke` and `ed_state` are the editor module's and exist while it runs; a point off the
map, off the window or under a window part (menu, toolbar, palette, dialog, status bar) is an error, and nothing
moves. `ed_state`'s names are identifiers, not World Editor's texts, which follow the install's language: `changed`
0 or 1; `palette` `terrain`, `doodads` or `units`; `brush` `raise` ... `ramp` in `edBrush_t`'s order, or `none`; `tile`, `cliff` and
`object` four-letter ids; `owner` the chosen unit's player number; `selected` `layer:index`; `view` the View layers
shown; `dialog` and `focus` Nuklear's window names (a dialog's is its title); `pointer` window pixels; `ground` the
world point the editor picks under the pointer, `none` off the map or over a window part; `history` edits applied and
kept; `status` the status bar's error.

**Pacing.** Each input command takes its events in one frame and inserts a `wait`, so the next line runs after that
frame has drawn: `ed_state` after a click sees what the click did. A click and a key take two frames (Nuklear needs
the press and the release in frames of their own), a stroke one frame a pointer move. `wait N` holds the rest of the
script for N more frames, as ioquake3's. A file joins the command buffer whole (128 KB, ioquake3's; a larger file is
refused and logged, and deleted all the same); a line holds 1024 bytes (a longer one is refused and logged). `exec
file` adds a file after everything already in the buffer (Quake 2 put it first), so in a script it goes last. Height
brushes act every 100 ms of the editor's clock while the button is down: raise more by holding it, `ed_point x y`,
`ed_press`, `wait 60`, `ed_release`.

An example that places two flags beside the town hall of that copy of Twisted Meadows and saves it under another
name with Save As. It ran on a German 1.29.2 install in a 2560x1440 window; the pixels were read off a screenshot of
that window, so read your own the same way:

```text
wait 30
ed_camera 0 -200 2000
ed_click 187 12              // Layer
ed_click 195 62              // Doodads
ed_click 2390 230            // the Props list's human flag
ed_point 450 -450
ed_click
ed_point -450 -450
ed_click
ed_state                     // ... changed=1 ... history=2/2
ed_key ctrl+z
ed_key ctrl+y
ed_click 22 12               // File
ed_click 64 88               // Save Map As
ed_key ctrl+a
ed_type Maps\Scripted\Meadows-flags.w3x
ed_key Return
ed_state                     // map=Maps\Scripted\Meadows-flags.w3x changed=0 ...
screenshot
```

**Ctrl+S overwrites a map on disk, the install's stock maps included.** A 1.29.2 install keeps its melee maps as loose
files under `Maps\`, and Ctrl+S saves a map that came from a file back into that file, as World Editor does (owner
decision, 2026-12-06: the editor keeps doing so). A script once overwrote the install's Twisted Meadows that way. A
script that edits an install map works on a copy (copied out to a scratch folder or `%APPDATA%\warcraft-3\Maps`) and
saves with Save As to a path outside the install, as above: Save As puts a relative name under the user's maps
(`FS_UserMapPath`). Only a map inside the MPQs gets a Save As dialog from Ctrl+S.

| Code | What it holds |
|---|---|
| `client/cl_editor_input.c` | The host's commands (`ed_move` to `ed_paste`), their queue (`CL_EDIN_QUEUE`, 256 events a frame) and the pointer, buttons and modifiers they hold; `CL_EditorInputFrame` hands the queue to the module's `Event` and mirrors a key event's modifiers into `SDL_SetModState`. Text goes to `Event` like the rest, never through `SDL_PushEvent` (sdl2-compat crashed on a queued `SDL_TEXTINPUT`). Game-neutral: pixels and key names only |
| `client/cl_editor.c` | A frame: window events, then the command file or the buffer once (`if (!Com_RunCommandFile()) Cbuf_Execute()`), then the scripted events, then the frame |
| `client/editor.h` | `EDITOR_API_VERSION` 3: `editorImport_t` gained `AddCommand`, `RemoveCommand`, `Argc`, `Argv` and `InsertText`, last, so the module adds its own commands and hands steps to the host ahead of the script's next line |
| `games/warcraft-3/editor/ed_control.c`, `ed_control.h` | `ed_camera`, `ed_point`, `ed_stroke`, `ed_state` (`Ed_StateLine`), added at `Init` and removed at `Shutdown`; a world point's pixel through the last frame's view, checked against the map, the window and the window parts, and traced back to the ground point the editor would pick |
| `games/warcraft-3/editor/ed_view.c` | `Ed_MapRect`, `Ed_SetCamera` (logged outside the wheel's zoom) |
| `games/warcraft-3/editor/ed_main.c`, `ed_nuklear.h` | The module's own clipboard hooks, so the test device has them too; typed text past `NK_INPUT_MAX` (1024 bytes a frame, Nuklear's 16 before) logged |
| `common/cmd.c` | `wait N`; `Cbuf_InsertText`; the 128 KB buffer; a line past 1024 bytes refused; `Com_RunCommandFile`, moved from `common/main.c`, reads the whole file into the buffer |

- **Checks.** `editor.scripts_drive_the_editor_through_com_cmdfile` (`games/warcraft-3/tests/test_editor_control.c`)
  drives the pathing map of each edition through `com_cmdfile` and the host's real loop alone, a file a stage: three
  commands that miss, the grass chosen by a click and painted by `ed_stroke`, the Layer menu clicked to the Doodad
  palette, an object placed by `ed_point` and `ed_click` and taken back by `ed_key ctrl+z`, Save As by `ed_key
  ctrl+s`, `ctrl+a`, `ed_type` and `Return`, and Map Properties' description replaced by `ed_paste` with two-byte
  characters, the caret moved and a character typed after it, OK; F4, a click in the Trigger Editor's text, Ctrl+A and
  one `ed_paste` of a 150 KB war3map.j that the document then holds byte for byte, the GUI-trigger warning's OK,
  Ctrl+S (the script checked) and Ctrl+Q; it checks the document and `Ed_StateLine` after each stage. The clipboard
  needs the video subsystem: the test starts SDL's `dummy` driver.
  `editor.scripted_input_queues_events_as_sdl_sends_them` checks every host command's events, frame by frame, the
  ones that miss and a full queue; `commands.wait_insert_and_long_lines_keep_a_script_in_order` and
  `commands.command_files_run_whole_past_4096_bytes` the buffer, a 9 KB file, `exec` by absolute path, a file past
  128 KB.
- **Found on the way.** The editor ran a command file's buffer twice in the frame the file came (`Com_RunCommandFile`
  runs it, then the loop did), so the file's first `wait` held nothing; Quake 2's 8 KB buffer dropped a longer script
  whole, and a line past 1024 bytes overran `Cbuf_Execute`'s copy on the stack. Nuklear 4.13.4's `nk_textedit_paste`
  hands its byte count to a function that counts glyphs and moves the caret by bytes: a paste with an "ü" took bytes
  from past its end. The module's hook hands it the glyphs (a `HACK` comment says why; `vendor/nuklear` stays
  verbatim) and turns the CR LF of Windows' clipboard into the LF the fields keep. Nuklear kept 16 bytes of typed text
  a frame and dropped the rest without a word. The Trigger Editor kept its scroll from one map to the next
  (`Ed_ScriptReset` reset the caret, not the text's scrollbar), so after the end of a long script a short one's window
  drew nothing; it now starts at the first line.
- **Found on the way, not changed here.** The renderer leaves a brush stroke's ground undrawn where the stroke
  changes how many cells a ground tile has in a segment: `R_UpdateGroundSegment`
  (`games/warcraft-3/renderer/w3m/r_war3map_ground.c`) re-bakes a segment's slice of each whole-map ground buffer in
  place, refuses a slice whose vertex count changed and logs "re-baked N vertices, expected M" on every frame after
  (16,905 lines in one run). An Apply Texture stroke on Twisted Meadows changes the document and leaves the old tile
  half gone on screen; height strokes there hit it too. [Terrain deformation](games/warcraft-3/terrain-deformation.md)
  relies on counts that height never changes; the editor's tile edits change them.
- **Not yet.** A command that finds a text's pixel (an agent reads them off a screenshot, a test off the frame's
  texts); the right-hand modifier keys; typing a `"` outside quotes.

## Testing

- Codecs: round trips on the generated fixture maps in CI (`tools/wc3fixturegen.py`,
  `games/warcraft-3/game/tests/t_mapcodec.c`), and a local round trip over the owner's own maps (`tools/oww.py
  roundtrip`); retail maps never enter the repository.
- Edits: tests on the document (a brush, a placement, an object field), then save and load the result through the
  game's own readers.
- The GUI end to end: `editor.*` steps drive the host's real loop, and `editor.scripts_drive_*` does it through
  `com_cmdfile` alone ([scripted control](#scripted-control)), as an agent drives a run with the player's own data.
- World Editor's data: the fixture archives get small `WorldEditStrings.txt`, `WorldEditLayout.txt`,
  `WorldEditData.txt` and metadata files for ROC and TFT, from `games/warcraft-3/tests/resources-src/`, with values no
  retail file has, so a test cannot pass on a constant copied into C; a missing key or section is tested to be
  logged. Dialogs and the main window are compared with World Editor 1.29.2 on the owner's install by shot.
- Maps that matter end to end: load in `make test-wc3-map-launch`, a shot with `tools/oww.py shot`, and opening the
  saved map in Blizzard's World Editor (a manual check by the owner).

## Decisions

Decided by the owner on 2026-12-02:

1. **UI toolkit:** Nuklear, so the build stays C.
2. **The launcher shows at every start**, with "start the game directly" in its settings and `-play` to skip it.
3. **Updates live in the launcher only:** the main menu's update box goes away when the launcher has it.
4. **The editor ships from version 1:** `libeditor` goes into the installer and the AppImage, and the Editor button
   appears for everyone once version 1 is done.

Decided by the owner on 2026-12-03:

5. **World Editor, from its own data.** The editor reimplements World Editor 1.29.2 the way the engine reimplements
   the game: its windows, texts, palettes, brushes, Object Editor fields, trigger functions and icons come from World
   Editor's data in the player's archives ([World Editor's own data](#world-editors-own-data)), so it looks and works
   like World Editor and adds features on top. Nuklear stays as the drawing layer. Recompiling `World Editor.exe` was
   ruled out (licence, Windows API, Wine already runs it).

Still open: the **scope of version 1**, as above or a smaller first cut (for example terrain and placement only).

## Risks

- **The main window is code.** World Editor's menus, toolbar, tool palette, minimap and status bar are not in its
  data; they are rebuilt from World Editor 1.29.2 as it runs (on Windows or under Wine), entry by entry, with their
  texts and icons from the data. `WorldEditLayout.txt` gives pixels as World Editor drew them at 100% display scaling;
  on high-density screens the editor scales them.

- **The Trigger Editor** is the largest part: `TriggerData.txt` defines hundreds of functions, and World Editor's script
  generation has many special cases. It comes last and should start with a round-trip over every retail map.
- **Pathing and shadow maps:** a saved map's pathing must match what World Editor would compute, or units behave
  differently than in the original. `wpm` follows the edits ([pathing](#pathing)) and so does `shd`
  ([shadows](#shadows)), each with the gaps its TODOs list.
- **Formats past 1.29.2:** the codecs read and write Reforged maps (`w3i` 28 to 33, skins, local camera rotations) in
  their own formats, but no retail Reforged map has been round-tripped yet (the owner's install is 1.29.2), and
  Reforged-only versions (`doo` 13, `w3s` 2 and 3) stay raw. A new map is written in the 1.29.2 formats.

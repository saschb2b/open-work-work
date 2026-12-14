# World editor (plan)

**Status: M0 is built ([the map-file codecs](editor/codecs.md)), and so is M1: the launcher
([Starting it](#starting-it-one-launcher)) and the editor shell ([M1](editor/shell.md)), built from
[World Editor's own data](#world-editors-own-data) since 2026-12-03; M2 has begun with the terrain palette
([M2](editor/terrain.md)), M3 with the Doodad and Unit palettes and the properties dialogs ([M3](editor/placement.md))
and M4 with Map Properties and the Object Editor ([M4](editor/map-properties.md)); M5, the map script, is built
([M5](editor/script.md)); M6 has begun with the script World Editor generates
([M6](editor/map-script.md)) and the Trigger Editor's tree ([M6](editor/triggers.md)).** This page is the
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
AI Editor, Campaign Editor and Object Manager, the Module menu's entries not built yet. The
[Import Manager](editor/import-manager.md) and the [Sound Editor](editor/sound-editor.md) are built.

## What exists to build on

| Need | Already there |
|---|---|
| Reading and writing a map | the map-file codecs and the map document (M0, [its page](editor/codecs.md)): every file the editor needs, byte for byte, and a saved archive |
| Writing map archives | `SFileCreateArchive`, `SFileCreateArchiveWithPrefix`, `SFileAddFile`, `SFileAddFileFromBuffer` in `common/mpq.c`; `mpqtool create`/`pack` (`tools/mpqtool.c`) |
| How the game reads a map | `common/world.c` and `games/warcraft-3/common/world_w3.c` (`cm_w3_readers[]`): `w3i` (formats 18, 25, 28 to 33), `w3e`, `doo`, `war3mapUnits.doo`, `wpm`, `shd`, `wts`, `j`, `w3u`, `w3t`, `w3b`, `w3d`, `w3a`, `w3h`, skins and misc text, minimap and preview images |
| Formats, field by field | [Map (W3M/W3X)](games/warcraft-3/file-formats/map.md), [SLK](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/file-formats/slk.md), [MDX](games/warcraft-3/file-formats/mdx.md) |
| Drawing the map | `renderer/` and `games/warcraft-3/renderer/` (terrain, cliffs, water, MDX, weather); `tools/maptool.c` already opens a map in its own window with a draggable camera (244 lines) |
| Unit, item, ability and doodad data | `games/warcraft-3/sheet/` and `g_metadata.c` schema tables (the Object Editor's fields); `g_metadata.c` already loads `Units\AbilityMetaData.slk` |
| World Editor's texts and data | `FindConfigValue("WorldEditStrings", key)` (`g_main.c`, tested in `t_slk.c`) and the menu's `UI_LoadWorldEditStrings` (`menu_map_data.c`); `UI\WorldEditData.txt` is read for loading screens (`hud_loading.c`), map sizes (`menu_map_data.c`) and blight (`r_game.c`) |
| Checking a script | the JASS parser and VM (`games/warcraft-3/jass/`) |
| Pathing and doodad footprints | `PathTextures\*.tga` loading (`M_LoadPathTex`) and the pathing grid the game builds from `wpm` |
| Writing BLP images | `tools/blpgen.c` |
| Writing map files in tests | `tools/wc3fixturegen.py` (launch maps, and a codec map of every file per `w3i` format), `tools/wc3terrainfixturegen.py` |

The game itself reads no `w3c` (cameras), `w3s` (sounds), `war3map.imp` (imports), `.mmp` (minimap
icons) or `wtg`/`wct` (GUI triggers). The codecs read and write all of these; `wtg`/`wct` are read with `UI\TriggerData.txt` ([M6](editor/triggers.md)).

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
| `Units\UnitMetaData.slk`, `AbilityMetaData.slk`, `AbilityBuffMetaData.slk`, `UpgradeMetaData.slk`, `DestructableMetaData.slk`, `MiscMetaData.slk`, `Doodads\DoodadMetaData.slk` | `War3`, `War3x` | one row per Object Editor field: `ID`, `field`, `slk`, `index`, `category`, `displayName` (a `WESTRING` key), `sort`, `type`, `minVal`, `maxVal`, `canBeEmpty`, `useHero`/`useUnit`/`useBuilding`/`useItem`, `version` (in `War3.mpq` too: [no edition mark](editor/object-editor.md)) and more | the Object Editor's fields, their order, editors and limits (M4) |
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

**Rules,** as [the UI rules](https://github.com/saschb2b/open-work-work/blob/dev/.claude/rules/ui.md) give them for the game's FDF: no dialog geometry in C, it comes from `WorldEditLayout.txt`
through a DDX schema table; no UI text in C, it comes from `WorldEditStrings.txt`, so a German install gets a German
editor; a missing file, section or key is logged to `stderr` once and never replaced by a guess. A feature World Editor
lacks (an enhancement) uses the same controls and keeps its own texts and positions in a shipped data file under
`games/warcraft-3/share/`, never mixed into World Editor's keys.

## Design

- **One codec per map file, shared with the game.** Each file gets a reader and a writer over one file-shaped struct,
  defined by a DDX schema table as [the C rules](https://github.com/saschb2b/open-work-work/blob/dev/.claude/rules/c-style.md) ask, in `games/warcraft-3/common/` next to `world_w3.c`. The game keeps
  using the readers; the editor adds the writers. A file the editor does not understand is kept byte for byte and
  saved back unchanged, so nothing is lost.
- **A map document.** The editor holds the decoded files in one document struct. Every edit is a command on that
  document, which gives undo and redo. Saving writes each changed file and repacks the archive with its listfile.
- **Versions stay.** A map keeps its own format versions (`w3i` 18 or 25, `w3e` 11, `doo` 8). A new map is a Frozen
  Throne `.w3x` in the 1.29.2 formats.
- **Code and module.** `games/warcraft-3/editor/` (its row is in AGENTS.md's Rules by path table) builds `libeditor`, a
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
studios' launchers: the structure (a game page, one large Play button, a small button for the tool, an edition picker,
settings, news), never Blizzard's app or its branding.

| Launcher part | Does | State |
|---|---|---|
| The install | The Warcraft III folder in use, with Change (the install list, folder picker, drop, in-game browser) | Built |
| Edition | Reign of Chaos or The Frozen Throne, remembered (`cl_launcher_expansion`) | Built |
| **Play** | Starts the game (`-play -data <install>` and `-tft` or `-roc`) as a process and window of its own; the launcher stays open | Built |
| **Editor** | A pill left of Change Folder that starts the editor (`-editor -data <install>` and `-tft` or `-roc`) as a process and window of its own; shown only when the module is present | Built: a `libeditor.dll`/`.so`/`.dylib` beside the program that exports `GetEditorAPI` shows it (`CL_EditorPresent`, `client/cl_editor_lib.c`); the started program's `CL_Launcher` returns `LAUNCH_EDITOR`, and `common/main.c` mounts the data and runs the editor (`CL_Editor`). Releases carry the module as a preview (decision 4) |
| Update | The updater's state (`CL_UpdateStatus`) with Update, the download's progress, Restart | Built; the main menu's box is gone |
| What's new | The latest release's title and entries, with Release Notes | Built, from `update.json`'s `title` and `entries` ([updates.md](updates.md#whats-new)) |
| Settings | Video mode, fullscreen, "start the game directly" | Built. The notes come in English only; a language setting waits for translated notes |
| Quit | | Built |

- **Starting without it.** `-play` (and any `+map`, `+menu_*`, `+load`, `-connect` or `-data` start, as before)
  skips the launcher; **Start the game directly** in its settings does too, and `-launcher` brings it back.
  `-editor [map]` opens the editor directly, with the map when a game path follows (`-editor Maps\MyMap.w3x`); a copy
  without the module opens the launcher, which says this copy has no editor. The installer's Start menu gets "Open
  Work Work" (the launcher); an "Open Work Work Editor" entry (`-editor`) waits for version 1; a Steam Deck
  non-Steam-game entry can use `-play`.
- **Steam Deck Game Mode** keeps the controller path (A, B, X, Y, Start, D-pad). The Editor button stays hidden
  there: the editor wants a mouse and keyboard, which Desktop Mode has.
- **Separate programs.** The launcher starts the game and the editor as processes and windows of their own
  (`openwarcraft3 -play` or `-editor` with `-data` and the edition, owner decision 2026-12-06) and stays open. The
  editor maximises its window first (`re.SetWindowState(WINDOW_MAXIMIZED)`), since the window comes up at the game's
  video mode (1280x720 by default).
- **Boundary.** The launcher is engine code and names no game rule; it shows what the editor module and the updater
  report through their function tables.

## Milestones

Each milestone ends with its tests in `make test` and a working editor build; later ones build on earlier ones.

| | Work | Done when |
|---|---|---|
| M0 | **Built**, [its page](editor/codecs.md): codecs for `w3i`, `w3e`, `doo`, `war3mapUnits.doo`, `w3r`, `w3c`, `w3s`, `wts`, `j`, `wpm`, `shd`, `imp`, `mmp` and the object files (`w3u`, `w3t`, `w3b`, `w3d`, `w3a`, `w3h`, `w3q`); the map document; save a map as a new archive | Every file of every generated fixture map reads and writes back byte-identical (`wc3_mapcodec.*`); `maptool -roundtrip` over the 337 maps of the 1.29.2 install does the same; a saved copy plays in `make test-wc3-map-launch` |
| M1 | **Built**: the launcher (above): the setup screen became the page every start shows, with Play, Editor, Update, What's new and Settings; `-play` and `-editor`. The editor shell behind its Editor button ([its page](editor/shell.md)), its menus, toolbar, dialogs and messages from `WorldEditStrings.txt`, `WorldEditLayout.txt` and `WorldEditUI`: new map ([its page](editor/new-map.md)), open, save, save as; the viewport with `maptool`'s camera; layer toggles (doodads, units, pathing, regions); undo and redo; test-play; [scripted control](editor/scripted-control.md) for agents and tests through `com_cmdfile` | Play starts the game and Editor the editor as programs of their own, through the real event path (`launcher.*`, `editor.*` in `make test-commands`; the launcher also by controller, the editor by mouse and keyboard, and by a command file alone); a map opened and saved without edits is identical to the original (the codec maps, ROC and TFT); test-play starts it in the game with the right command line; every text and dialog place comes from each edition's World Editor files (fixture archives, ROC and TFT); a map File > New Map makes reads back byte for byte and, with a script pasted in, plays (`process_map_launch.newmap_*`) |
| M2 | **Begun** ([its page](editor/terrain.md)): the terrain palette's height brushes (raise, lower, plateau, noise, smooth) with its shapes and sizes, and Apply Texture (the map's ground tiles and blight, each painted vertex drawing its cell from `TerrainCellRarity`), Apply Cliff (cliff layers, deep and shallow water, ramps) with the map's cliff types, a stroke as one undoable edit that lifts what stands on the ground, the renderer redrawing changed segments, the map's blight and the baked shadows; `wpm` rebuilt where an edit touches it, as World Editor builds it ([pathing](editor/pathing.md)); `shd` baked where an edit changes it, from the cliff and doodad models and the sun ([shadows](editor/shadows.md)); the Advanced menu's Modify Tileset, Replace Tiles and Replace Cliff Type ([Modify Tileset](editor/tileset.md)) and Apply Texture's Boundary and Remove Boundary; the minimap (`war3mapMap.blp`, `MinimapGeneration`) and its icons (`mmp`) rebuilt when a changed map is saved ([minimap](editor/minimap.md)). Brushes, shapes and sizes from `WorldEditData.txt` (`HeightBrushes`, `CliffBrushes`, `BrushShapes`, `BrushSizes00`/`01`), tiles from `TileSets`, icons from `WorldEditUI` | Edited terrain plays in the game with matching pathing and shadows; brush operations have tests on the document |
| M3 | **Begun** ([its page](editor/placement.md)): the Doodad palette (Layer menu, `DoodadCategories` and `DestructibleCategories` over `Doodads.slk` and `DestructableData.slk`, the map's tileset and edition) and placing doodads and destructables with World Editor's defaults, one undoable edit each with its pathing and shadows, checked against every retail map by `maptool -doodads`; placed doodads, destructables, units and items drawn as their models ([models in the viewport](editor/models.md)), checked by `maptool -models`; the Unit palette ([units and items](editor/units-and-items.md): the map's players and the neutrals, races and Melee or Campaign from `UnitData.slk`, `UnitUI.slk`, `UnitBalance.slk` and the profile files, items by level and class from `ItemData.slk`, the start location) and placing them with World Editor's defaults, one undoable edit each, a start location one per player with its `war3map.w3i` start, checked against every retail map by `maptool -units`; the Region and Camera palettes ([regions and cameras](editor/regions-and-cameras.md): drawing, moving, resizing and deleting regions, cameras made from the view and dragged, `RegionPropsDialog`, `ColorDialog` and `CameraPropsDialog`, each change one undoable edit), checked against every retail map by `maptool -regions` and `-cameras`; the properties dialogs of placed objects ([object properties](editor/object-properties.md): `UnitPropertiesDialog` and `DoodadPropsDialog`, owner, facing, life, mana, level and attributes, gold, waygate, colour, variation, scale, item drops ([creep drops](editor/creep-drops.md): a creep's own sets, random items, the map's item tables), each OK one undoable edit; a changed owner and gold proven in the game by `make test-wc3-map-launch`). To come: the unit-creation functions of `war3map.j`, without which a World Editor map's placed or changed units do not play ([its page](editor/object-properties.md)) | Placed objects appear in the game where they were put; footprints block pathing as in the game (units' and buildings' footprints are the game's: World Editor stamps none into `war3map.wpm`) |
| M4 | **Begun** ([its page](editor/map-properties.md)): the Map Properties dialog from the Scenario menu, its pages from `MapPropsDialog`, `MP_*` and `FogControls` with the choices of `MapSizes`, `LoadingScreens`, `PrologueScreens`, `SoundEnvironment`, `Weather.slk` and `EnvironmentSounds.slk`, its texts edited in `war3map.wts`, one undoable edit; the Scenario dialog ([its page](editor/scenario.md)): players, forces, techtree, abilities, upgrades and ally priorities from `ScenarioDialog` and `SD_*`, players and forces added and removed with their start locations and force masks; on OK of either dialog, `war3map.j`'s World Editor parts rewritten in the same edit ([the map script](editor/map-script.md)); the [Object Editor](editor/object-editor.md) from the Module menu with its Units, Items, Destructables, Doodads, [Abilities, Buffs/Effects](editor/abilities.md) and [Upgrades](editor/upgrades.md) tabs: every field of the `*MetaData.slk` tables by its World Editor label (`ObjectEditorCategories`, `displayName`) with the choices of `UnitEditorData.txt`, standard and custom objects in a tree, a field changed or reset, custom objects made, copied and deleted with World Editor's ids, an upgrade's and an ability's fields that have a value per level once for each of its levels, an ability's own Data fields, each one undoable edit of `w3u`, `w3t`, `w3b`, `w3d`, `w3a`, `w3h` or `w3q` and `war3map.wts`, checked against every retail map by `maptool -objects`. Map Size and Camera Bounds with Modify Map Bounds resizes the map ([its page](editor/map-size.md)): every file of the terrain's size follows, the world keeps its coordinates, one undoable edit | A map saved with changed properties plays in the game (`process_map_launch.props*`), and one given a new player, forces and an unavailable unit plays them (`process_map_launch.scenario*`); a custom unit made in the editor plays in the game with its changed fields; every field the metadata lists for ROC and TFT shows with its World Editor name |
| M5 | **Built** ([its page](editor/script.md)): the map's `war3map.j` in the Trigger Editor's window (Module menu, F4) with line numbers, a run of typing as one undoable edit; the check (`jass_check`, the VM's parser against the edition's `common.j` and `Blizzard.j`) on Validate Map Triggers, before a save and before test-play; errors at their line in `ScriptErrorDialog`, nothing saved or tested while they stand; `war3map.wtg` and `war3map.wct` kept, with a warning once. **TODO:** it stands in for M6's GUI Trigger Editor; World Editor's type checks | A map whose script was edited plays its triggers in the game (`process_map_launch.script*`); `maptool -script` passes all 374 maps of the 1.29.2 install |
| M6 | **Begun** ([its page](editor/map-script.md)): `war3map.j` written from the map's own files as World Editor writes it: the globals, sounds, regions, cameras, placed units, items and destructables, random groups and item tables beside M4's players and `main`, rewritten in a script of World Editor's form on a dialog's OK and at every save; a map without a script (New Map's) gets the whole one, with the default triggers of `TriggerData.txt` in `war3map.wtg` and `war3map.wct`; measured against every map of the install by `maptool -jassgen`. The Trigger Editor ([its page](editor/triggers.md)): `wtg` and `wct` read and written whole, its window with the tree of categories and triggers, a trigger's events, conditions and actions in `TriggerStrings.txt`'s words with `WorldEditUI`'s icons, the variables, the custom script code and custom-text triggers, and the edits of the tree as commands; `war3map.j`'s variables, custom script code and custom-text triggers written from them. To come: editing events, conditions and actions with their parameter dialogs, and their JASS | Every retail map's triggers round-trip and generate a script that plays like the original |

A map whose `war3map.j` World Editor wrote opens in the Trigger Editor; one with a script of another form keeps M5's
script window, where World Editor would write the script again from the GUI triggers the next time it saves that
map; the editor says so when such a map's script is changed. Until GUI functions get their JASS, changing the
triggers of a map that holds them leaves its script as it is, logged ([M6](editor/triggers.md)).

## Pages

Each part of the editor has a page of its own in `docs/editor/`. A new feature adds a page and a row here; it
does not add a section to this page or to another feature's. This table is also the site's editor menu
(`tools/mkdocs_editor_nav.py` reads it), so the page gets no line in `mkdocs.yml` and none in
[the reading map](reading-map.md). Put the row under its milestone, not at the end: two pull requests adding rows
at the same place conflict.

| Page | What it covers |
|---|---|
| [M0: map-file codecs (built)](editor/codecs.md) | Readers and writers for every map file over file-shaped structs, the map document, saving, `maptool -roundtrip` |
| [The map's HM3W header at a save](editor/map-header.md) | The 512 bytes before the archive written fresh from `war3map.w3i` at every save: name, flags, user slots; what a bare archive keeps |
| [M1: the editor shell (built)](editor/shell.md) | The editor's window from World Editor's own data: menus, toolbar, viewport, status bar, dialogs, undo |
| [The generalized editor platform](editor/platform.md) | Game-neutral `editor/` platform: Obsidian Dark / Light themes, dockable workspace & presets, Command Palette (`Ctrl+K`), Scene Outliner, Live Inspector, Console drawer, multi-tab maps, polymorphic undo stack, 32-bit AA GL backend |
| [Search everywhere (Ctrl+K)](editor/search.md) | The Command Palette finds object types, placed things, triggers, variables and commands by name, each row with its kind; word starts rank first, no cap |
| [The workspace chrome](editor/chrome.md) | Flush docks with hairlines, tabs that join their panel, segmented workspace switcher, search field, toolbar groups with Test Map at the centre, reflowing palette, Outliner badges, status bar's saved dot |
| [The Scene Outliner](editor/outliner.md) | Every placed record listed by its palette name, owner badges cut from World Editor's player names in the player's colour, click, Ctrl and Shift selection that brings the Inspector forward |
| [The Inspector of a placed object](editor/inspector.md) | The type's icon and name with Edit opening the Object Editor on it, the owner as a drop-down of player names and colours, Default in place of `-1`, only the fields Unit Properties shows for the kind, Items Dropped by name |
| [Creep camps](editor/creep-camps.md) | Neutral Hostile units grouped by the game's own camp rule: a camp row over its creeps in the Outliner, a label on the map, level and drop level in World Editor's words, the minimap's difficulty colour |
| [Return and Tab in the dialogs](editor/dialog-keys.md) | Return presses a dialog's OK, Tab and Shift+Tab walk its fields with the text selected |
| [Texts that fit](editor/fit.md) | Tooltips kept inside the window, Map Properties' tabs as wide as their texts, what folds and what ends in "..." in a small window; what is still cut |
| [The toolbar's Selection Brush and module buttons](editor/toolbar.md) | The buttons between Redo and Test Map from `[WorldEditArt]`, the marked one, P for the pathing view |
| [UI scale](editor/ui-scale.md) | The shell on a high-density screen: editor pixels at the desktop's scale (`Xft.dpi`, `ed_scale`), sharp text, pointer and picking |
| [Panning by dragging](editor/viewport-pan.md) | A drag keeps the grabbed ground under the pointer at any zoom, window size and view angle |
| [Escape, pop-ups and the overwrite question](editor/escape.md) | Escape closes a menu and cancels a dialog, a press outside a drop-down, Save As asking before it replaces a file |
| [Moving a dialog](editor/dialogs.md) | Every dialog dragged by its title bar and kept within the window |
| [Open Map by keyboard](editor/open-list.md) | The Open dialog's list: one row is chosen, Up and Down move it, Return and OK open it |
| [A backup on every save](editor/backup.md) | Save and Save As keep the file they replace as `<name>.bak`; `ed_backup` |
| [The original map, kept once](editor/original-map.md) | The first save over a map the editor did not write keeps it as `<name>.orig.w3x`, never overwritten |
| [Recent maps](editor/recent-maps.md) | The last eight maps below the File menu's items and first in Open's list, then the user's own folder; `ed_recent_0` to `_7` |
| [The Start panel](editor/start-page.md) | With no map open: recent maps, New, Open, Open Map File (the system's picker), a map file dropped onto the window |
| [New Map](editor/new-map.md) | File > New Map: World Editor's Create New Map dialog, the map it builds, `maptool -newmap` |
| [Open and Save As remember the last folder](editor/last-folder.md) | Open's field starts in the folder last opened from, Save As in the one last saved to; `ed_open_folder`, `ed_save_folder` |
| [Panning with the arrow keys](editor/viewport-keys.md) | The arrows move the view at a speed that follows the zoom, Shift faster; who has the keyboard |
| [M2: terrain (begun)](editor/terrain.md) | The terrain palette: height brushes, Apply Texture, Apply Cliff and cliff types |
| [Modify Tileset](editor/tileset.md) | The Advanced menu: Modify Tileset, Replace Tiles, Replace Cliff Type |
| [Pathing](editor/pathing.md) | `war3map.wpm` rebuilt after edits as World Editor writes it; the pathing view; `maptool -pathing` |
| [The pathing view](editor/pathing-view.md) | View > Pathing tinting every cell of the map, with a legend chip in World Editor's words |
| [Draw distance](editor/draw-distance.md) | The view's far plane behind the whole map; the view in a wide window |
| [Shadows](editor/shadows.md) | `war3map.shd` baked after edits as World Editor bakes it; `maptool -shadows` |
| [Minimap](editor/minimap.md) | The map's preview, `war3mapMap.blp` and `war3map.mmp`, drawn again on save; `maptool -minimap` |
| [View Selection](editor/view-selection.md) | The Edit menu's command: the view goes to the selected object, a region shown whole |
| [M3: placement (begun)](editor/placement.md) | The Doodad palette and placing doodads and destructables; selection, move, delete |
| [Selection](editor/selection.md) | Selecting one object or several (Shift, the rectangle, Select All), moving and deleting a selection as one edit, the box over a selected doodad or unit |
| [Variation and scale in the Doodad palette](editor/palette-variation.md) | Place Random Variation with the list of variations, Random Scale |
| [The Doodad palette's first category and its tileset list](editor/doodad-palette.md) | The palette opens on `DefaultDoodadCategory`; a drop-down of `[TileSets]` lists another tileset's doodads |
| [Doodad Paint mode](editor/doodad-paint.md) | The Doodad palette's Paint Mode: holding the left button strews the chosen doodad inside Brush Size, Density at each step, where the ground takes it; one stroke is one edit |
| [Cut, copy and paste](editor/clipboard.md) | Edit > Cut, Copy and Paste of placed doodads and units, the toolbar's three buttons, a paste put down at the pointer as one edit; what of it is World Editor's data |
| [Symmetry and brush size keys](editor/symmetry.md) | The Symmetry tool: a half or a quarter mirrored or turned over the rest of a melee map, terrain, doodads and units, owners by start location, one edit; `[` and `]` for the brush size; `ed_symmetry` |
| [Map Check](editor/map-check.md) | Advanced > Map Check: a melee map's missing start locations, starts a town hall cannot be built on, unequal gold mine distances, starts cut off from each other and gold mines without a mirrored counterpart, as Console rows that go to their object; `ed_mapcheck` |
| [Units and items](editor/units-and-items.md) | The Unit palette: units, buildings, heroes, items and start locations for a player |
| [Creep levels](editor/creep-levels.md) | Each creep's level on its Unit palette icon, and a level menu for Neutral Hostile and the Naga |
| [Click helpers](editor/click-helpers.md) | World Editor's helper model on the types too small or too high to click; the View menu's switch |
| [Exact positions](editor/exact-placement.md) | Where a placement lands, what World Editor 1.29.2 offers for an exact position (no snapping for units, no position field), a script's `ed_place x y` |
| [Nudge Selection](editor/nudge.md) | Edit > Nudge Selection: the number pad moves, turns and scales the selected doodad or unit a step, each one edit |
| [The placement ghost](editor/placement-ghost.md) | The chosen object red where the pathing refuses it, its footprint on the ground, Shift to place all the same |
| [Choosing by id and placing with a facing](editor/choose-by-id.md) | A script's `ed_choose id [owner]`, which leaves the Unit or Doodad palette as the clicks on that object would, and `ed_place x y facing` |
| [Models in the viewport](editor/models.md) | Every placement drawn as its model through the game's renderer |
| [A doodad's height](editor/doodad-height.md) | The z a doodad or unit takes when it moves; Ctrl+Page Up and Ctrl+Page Down raise and lower a doodad, which keeps that height |
| [Regions and cameras](editor/regions-and-cameras.md) | The Region and Camera palettes over `war3map.w3r` and `war3map.w3c` |
| [The minimap window](editor/minimap-window.md) | The minimap in a corner window with the view's outline; a press or a drag on it moves the camera |
| [Snap to Game Camera](editor/game-camera.md) | The View menu's command: the game's camera from `Blizzard.j` on the spot the view looks at |
| [Mapmaker ergonomics](editor/ergonomics.md) | Instant Doodad/Unit palette search by name or raw ID, `Alt+Click` viewport eyedropper (tiles, cliffs, doodads, units), and View > View Entire Map |
| [Grid, camera bounds and the border](editor/grid.md) | The View menu's Grid and Camera Bounds; the tiles outside the playable area shaded |
| [Object properties](editor/object-properties.md) | The Unit Properties and Doodad Properties dialogs of a placed object |
| [Creep drops](editor/creep-drops.md) | Items Dropped edited: a creep's own item sets, random items by level and class, Edit Map Item Tables over the dialog |
| [M4: Map Properties](editor/map-properties.md) | The Scenario menu's Map Properties dialog over `war3map.w3i` |
| [Map size](editor/map-size.md) | Modify Map Bounds: the map resized with every file after it, what World Editor's data and the retail maps say about it; `maptool -props -resize` |
| [Random Groups and Item Tables](editor/random-groups.md) | The Advanced menu's two dialogs over `war3map.w3i`'s random unit tables and item tables: groups, positions, sets, the object chooser, what is not built |
| [Start locations nobody placed](editor/start-locations.md) | A new map's player 1 and each player the Scenario dialog turns on get a start location on a spot of its own |
| [Gameplay Constants and Game Interface](editor/gameplay-constants.md) | The Advanced menu's two dialogs over `war3mapMisc.txt` and `war3mapSkin.txt`: the metadata's fields, standard values, what retail maps hold; `maptool -misc` |
| [M4: Scenario](editor/scenario.md) | The Scenario dialog's players, forces, techtree, abilities, upgrades and ally priorities; `war3map.j`'s World Editor parts rewritten on OK |
| [Dragging a player into a force](editor/force-drag.md) | The Scenario dialog's Forces page: a player's row dragged onto a force, beside the two clicks |
| [Object Editor](editor/object-editor.md) | The Module menu's Object Editor: units, items, destructables and doodads over `w3u`, `w3t`, `w3b`, `w3d`; `maptool -objects` |
| [Object Editor: a typed value](editor/object-value.md) | The value dialog for a number or a text: the old value selected, a number's limits shown, a number past them corrected before OK |
| [Object Editor: what a changed field costs](editor/object-edit-cost.md) | The pause after a value changed, measured, and what an edit builds again: models, the tree, the Unit palette |
| [Object Editor: raw data and Find](editor/object-find.md) | View > Display Values As Raw Data, Edit > Find, the Object Editor's keys in `ed_state`, a custom unit's name and icon in the Unit palette |
| [Object Editor: the field filter, changed values and edit names](editor/object-filter.md) | The filter over the field list and Ctrl+F, the changed bar and reset button, Show only modified and Modified objects, Undo's names, id lists as names |
| [Object Editor: limits and the edit without them](editor/object-limits.md) | A number field's `minVal` and `maxVal` named in the value dialog; Shift+Enter and Modify Field Without Limits; the editor's own strings file |
| [Upgrades](editor/upgrades.md) | The Object Editor's Upgrades tab over `w3q`: a value per level, effects, what a retail `w3q` holds |
| [Object Editor: a new object's id](editor/object-new-id.md) | The new object dialog shows the id World Editor's rule gives and takes a typed one |
| [Abilities and Buffs/Effects](editor/abilities.md) | The Object Editor's Abilities and Buffs/Effects tabs over `w3a` and `w3h`: each ability's own Data fields, levels and data pointers, what the retail files hold |
| [Object Editor: colour codes previewed](editor/object-tooltip-preview.md) | A text with the game's colour and line codes drawn under the value dialog as the game draws it |
| [Object Editor: the asset picker](editor/asset-picker.md) | An icon, model, model list or sound label field chosen from the map's imports or the game data: tabs, filter, icon grid, Play for a label, the path field |
| [Melee maps](editor/melee.md) | `war3map.w3i`'s melee flag kept by World Editor's rule with every edit: the reasons, the default triggers, the status bar; `maptool -melee` over the install |
| [When an edit ends the melee map](editor/melee-toast.md) | A toast with What changes? and Undo, World Editor's list of reasons with what the game does differently, the Inspector's "Melee Map: No, because ..." |
| [M5: Script](editor/script.md) | The map's `war3map.j` in the Trigger Editor's window, the syntax check, test-play |
| [Preferences](editor/preferences.md) | File > Preferences... with its Test Map page: difficulty, player profile, fixed random seed and the copy's name for a test run |
| [Test Map options and the Play tab](editor/test-map-options.md) | The slots, speed, fog and victory options of a test run, as the AI Editor's Test Configuration has them, and the test game's log in the bottom dock |
| [M6: The generated script](editor/map-script.md) | `war3map.j` written from the map's files and default triggers as World Editor writes it; `maptool -jassgen` |
| [M6: The Trigger Editor](editor/triggers.md) | `war3map.wtg` and `war3map.wct`, the Trigger Editor's window and tree, its edits, the script written from the triggers |
| [Trigger Editor: Variables](editor/trigger-variables.md) | Creating, editing and deleting global `udg_*` variables in `[VariablesDialog]` and `[VariableDialog]` with undo/redo |
| [Trigger Editor: GUI functions](editor/trigger-functions.md) | Adding, editing, toggling, and deleting GUI Events, Conditions, and Actions and generating their `war3map.j` script |
| [Trigger Editor: nested functions](editor/trigger-callbacks.md) | The functions World Editor writes out of filters, operands, code parameters and blocks: their names, forms and order; `maptool -jassgen`'s GUI sections |
| [Trigger Editor: triggers the script cannot be written from](editor/trigger-check.md) | The tree's mark, Console rows that open the function, the question before Save and Test Map, Validate's answer, a script error's trigger and line |
| [Trigger Editor: Find References](editor/trigger-references.md) | Every use of a variable, generated global, object id or function in the triggers; the References tab; a variable's uses counted, renamed and asked about on delete |
| [Trigger Editor: search and trigger text](editor/trigger-search.md) | The tree's filter, the function picker's ranked search, a new function after the chosen row, strings and `<gen>` names in the trigger text |
| [Triggers as text](editor/trigger-text.md) | `maptool -trigtext`: a map's GUI triggers one Trigger Editor row a line, in World Editor's words, for readable diffs |
| [Import Manager](editor/import-manager.md) | The Module menu's Import Manager over `war3map.imp`: import a file or a folder, export one or all, replace, the path and its custom flag, delete, as undoable edits; `maptool -imports` |
| [Import Manager: Find Uses](editor/import-uses.md) | What names an imported file (sounds, loading screen, object data, script) as Console rows that open the object; the Used count as a link |
| [Import Manager: preview](editor/import-preview.md) | The chosen file under the list: an image's thumbnail and size, a sound's Play, format and length, a model turning (also in the model picker); icons imported over a data path draw at once |
| [Broken asset paths and Check Map Assets](editor/asset-check.md) | A model or icon path nobody has drawn red with "(not found)"; Check Map Assets lists them; InvalidModel stand-ins as Console rows that open the object |
| [Disabled icons for imported command buttons](editor/disabled-icons.md) | An imported BTN icon without its DISBTN is offered one, made as retail's are (black bevel, half the brightness, quality 80) at war3skins.txt's path |
| [Dropping files onto the editor](editor/drop-import.md) | Files dragged onto the window imported into the open map as one undoable edit; a dropped map opens |
| [Imported assets](editor/imported-assets.md) | The open map's files read before the game data: an imported model, texture or sound draws and plays at once after an import, a move, a delete, an undo |
| [Sound Editor](editor/sound-editor.md) | The Module menu's Sound Editor over `war3map.w3s`: the game's sound and music files, the map's sounds, the properties dialog, playing through the mixer |
| [A map's atmosphere for the AI bridge](editor/ai-atmosphere.md) | `ed_atmosphere`: terrain fog, global weather, light and sound environments, water tint |
| [Ponds and seas for the AI bridge](editor/ai-ponds.md) | `ed_terrain ... pond` and `sea`: water in smooth basins under one surface, without cliffs, on a bed tile |
| [A map's camera bounds for the AI bridge](editor/ai-bounds.md) | `ed_bounds`: the camera margins, playable area and camera bounds, the margins set as the Size page sets them with the map edge following |
| [A map's tile list for the AI bridge](editor/ai-tileset.md) | `ed_tileset`: a ground tile of any tileset added or removed as Modify Tileset does, so `ed_terrain` can paint it |
| [Players and map texts for the AI bridge](editor/ai-players.md) | `ed_player` and `ed_mapinfo`: player slots, controllers, races, names and Map Properties' texts |
| [Scripted control](editor/scripted-control.md) | Driving the editor's real GUI from a command file, for agents and tests: the `ed_*` commands, `ed_state`, pacing |
| [Scattering doodads for the AI bridge](editor/ai-scatter.md) | `ed_scatter`: forests, flowers and lily pads strewn where the ground takes them, as one edit |
| [Turning triggers off and deleting them for the AI bridge](editor/ai-triggers.md) | `ed_trig_set` and `ed_trig_delete`: a trigger's Enabled and Initially On, and its deletion, as the Trigger Editor's context menu makes them |
| [Global variables and the map's script header for the AI bridge](editor/ai-trigger-vars.md) | `ed_trig_var` and `ed_trig_header`: a global made as the Variable editor makes it, and the map's custom script code every trigger can call |
| [Deleting custom objects for the AI bridge](editor/ai-obj-delete.md) | `ed_obj_delete`: a custom unit, item, ability or upgrade taken out as the Object Editor's Delete takes it, one undoable edit |
| [Live AI bridge](editor/ai-bridge.md) | Live request/reply mailbox (`ed_bridge`), high-level undoable map-building commands (`ed_info`, `ed_terrain`, `ed_spawn`, `ed_obj_*`, `ed_trig_*`) and the CLI co-building tool |
| [One undo step per AI request](editor/ai-batch.md) | `ed_begin` and `ed_end`: the edits of a bridge request are one entry of the undo history |
| [Working beside the user](editor/ai-changes.md) | `ed_changes`, `ed_expect` and `#N`: the map's revision, what the user and the AI changed since one, and placed records named by creation number |
| [The Agent panel](editor/agent-panel.md) | Watching, reviewing and steering AI requests: a card per request with chips, Show, Revert, Restore and Keep; the "AI working..." pill; named undo steps; `ed_undo` sparing the user's edits; `ed_context` and Pin selection |
| [Ask before applying](editor/agent-review.md) | Ask first in the Agent panel: an AI request's edits wait, outlined on the map, until Accept or Reject; the host answers pending meanwhile |
| [The History panel](editor/history-panel.md) | Every undo step newest first with an AI or You badge, the undone ones marked; a click undoes or redoes to a step |

## Testing

- Codecs: round trips on the generated fixture maps in CI (`tools/wc3fixturegen.py`,
  `games/warcraft-3/game/tests/t_mapcodec.c`), and a local round trip over the owner's own maps (`tools/oww.py
  roundtrip`); retail maps never enter the repository.
- Edits: tests on the document (a brush, a placement, an object field), then save and load the result through the
  game's own readers.
- The GUI end to end: `editor.*` steps drive the host's real loop, and `editor.scripts_drive_*` does it through
  `com_cmdfile` alone ([scripted control](editor/scripted-control.md)), as an agent drives a run with the player's own data.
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
4. **The editor ships as a preview** (changed by the owner on 2026-12-06; first decided as "ships from version 1"):
   `libeditor` goes into the Windows installer and zip, the Linux AppImage and archive and the Flatpak
   (`dist-scripts/*/package.sh`, whose check fails a release without it, and the Flatpak manifest), and the launcher
   shows it as an Editor pill beside Change Folder. Play stays the page's one large button.

Decided by the owner on 2026-12-03:

5. **World Editor, from its own data.** The editor reimplements World Editor 1.29.2 the way the engine reimplements
   the game: its windows, texts, palettes, brushes, Object Editor fields, trigger functions and icons come from World
   Editor's data in the player's archives ([World Editor's own data](#world-editors-own-data)), so it looks and works
   like World Editor and adds features on top. Nuklear stays as the drawing layer. Recompiling `World Editor.exe` was
   ruled out (licence, Windows API, Wine already runs it).

Decided by the owner on 2026-12-11:

6. **Generalized, modern editor platform (`editor/`).** The editor evolves beyond fixed-pixel 2002 World Editor
   dialogs into a game-neutral pure-C platform (`editor/`) with Obsidian Dark and Studio Light themes, dockable
   split-pane workspaces and presets, a Command Registry & fuzzy Command Palette (`Ctrl+K`), a Live Selection
   Inspector, a searchable Scene Outliner, a Console drawer, multi-tab documents, a polymorphic undo/redo stack, and
   an anti-aliased 32-bit-index OpenGL backend. World Editor's retail files (`WorldEditStrings.txt`,
   `WorldEditData.txt`, `*MetaData.slk`, `TriggerData.txt`, `WorldEditUI`) stay as the localization, schema and asset
   source, while layout and UX belong to the modern platform ([its page](editor/platform.md)).

Still open: the **scope of version 1**, as above or a smaller first cut (for example terrain and placement only).

## Risks

- **The main window is code.** World Editor's menus, toolbar, tool palette, minimap and status bar are not in its
  data; they are rebuilt from World Editor 1.29.2 as it runs (on Windows or under Wine), entry by entry, with their
  texts and icons from the data. `WorldEditLayout.txt` gives pixels as World Editor drew them at 100% display scaling;
  on high-density screens the editor scales them by the desktop's UI scale ([UI scale](editor/ui-scale.md)).

- **The Trigger Editor** is the largest part: `TriggerData.txt` defines hundreds of functions, and World Editor's script
  generation has many special cases. It comes last and should start with a round-trip over every retail map.
- **Pathing and shadow maps:** a saved map's pathing must match what World Editor would compute, or units behave
  differently than in the original. `wpm` follows the edits ([pathing](editor/pathing.md)) and so does `shd`
  ([shadows](editor/shadows.md)), each with the gaps its TODOs list.
- **Formats past 1.29.2:** the codecs read and write Reforged maps (`w3i` 28 to 33, skins, local camera rotations) in
  their own formats, but no retail Reforged map has been round-tripped yet (the owner's install is 1.29.2), and
  Reforged-only versions (`doo` 13, `w3s` 2 and 3) stay raw. A new map is written in the 1.29.2 formats.

# World editor (plan)

**Status: planned, nothing built yet.** This page is the target model and the order of work for Open Work Work's own
map editor. It becomes the editor's subsystem doc as the code lands: each milestone replaces its plan text with what
was built, and the page loses "(plan)" when version 1 ships.

## Goal

A map editor that runs natively on Linux, Windows and the Steam Deck, saves maps that play in Open Work Work and open
in Blizzard's World Editor, and starts the map in the game in one step. It is not a second program to install: the
game's launcher offers Play and Editor side by side. Like the game, it reads the player's own
Warcraft III data at run time (`War3.mpq`, `War3x.mpq`: SLK tables, `TriggerData.txt`, `WorldEditStrings.txt`, models,
textures); no Blizzard code or data is in the repository. It is not a recompilation of `World Editor.exe`, which already
runs on Windows and under Wine.

**Version 1:** open and save `.w3m`/`.w3x`, terrain, placing doodads, destructables, units and items, regions,
cameras, map properties, the Object Editor, the map script as JASS, test-play. **Later:** the GUI Trigger Editor,
Sound Editor, Import Manager, AI Editor and Campaign Editor.

## What exists to build on

| Need | Already there |
|---|---|
| Writing map archives | `SFileCreateArchive`, `SFileAddFile`, `SFileAddFileFromBuffer` in `common/mpq.c`; `mpqtool create`/`pack` (`tools/mpqtool.c`) |
| Reading a map's files | `games/warcraft-3/common/world_w3.c` (`cm_w3_readers[]`): `w3i` (formats 18, 25, 28 to 33), `w3e`, `doo`, `war3mapUnits.doo`, `w3r`, `wpm`, `shd`, `wts`, `j`, `w3u`, `w3t`, `w3b`, `w3d`, `w3a`, `w3h`, skins and misc text, minimap and preview images |
| Formats, field by field | [Map (W3M/W3X)](games/warcraft-3/file-formats/map.md), [SLK](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/file-formats/slk.md), [MDX](games/warcraft-3/file-formats/mdx.md) |
| Drawing the map | `renderer/` and `games/warcraft-3/renderer/` (terrain, cliffs, water, MDX, weather); `tools/maptool.c` already opens a map in its own window with a draggable camera (244 lines) |
| Unit, item, ability and doodad data | `games/warcraft-3/sheet/` and `g_metadata.c` schema tables (the Object Editor's fields) |
| Checking a script | the JASS parser and VM (`games/warcraft-3/jass/`) |
| Pathing and doodad footprints | `PathTextures\*.tga` loading (`M_LoadPathTex`) and the pathing grid the game builds from `wpm` |
| Writing BLP images | `tools/blpgen.c` |
| Writing map files in tests | `tools/wc3fixturegen.py`, `tools/wc3terrainfixturegen.py` (minimal `w3i`, `w3e`, `doo`, `wpm`, `j`) |

The engine reads no `w3c` (cameras), `w3s` (sounds), `w3q` (upgrades), `war3map.imp` (imports), `.mmp` (minimap icons)
or `wtg`/`wct` (GUI triggers); the editor needs readers for those too.

## Design

- **One codec per map file, shared with the game.** Each file gets a reader and a writer over one file-shaped struct,
  defined by a DDX schema table as AGENTS.md asks, in `games/warcraft-3/common/` next to `world_w3.c`. The game keeps
  using the readers; the editor adds the writers. A file the editor does not understand is kept byte for byte and
  saved back unchanged, so nothing is lost.
- **A map document.** The editor holds the decoded files in one document struct. Every edit is a command on that
  document, which gives undo and redo. Saving writes each changed file and repacks the archive with its listfile.
- **Versions stay.** A map keeps its own format versions (`w3i` 18 or 25, `w3e` 11, `doo` 8). A new map is a Frozen
  Throne `.w3x` in the 1.29.2 formats.
- **Code and module.** A new editor folder in `games/warcraft-3/` (and its row in AGENTS.md's layout table) builds
  `libeditor`, a module like `libgame` and `libmenu`: `openwarcraft3` loads it and talks to it through one function
  table (`editorExport_t`), as Quake 2 talks to `game.dll`. It uses `librenderer`, `libsheet`, `libjass` and `libshared`
  the way `tools/maptool.c` does, and never the server or the game module: test-play starts
  `openwarcraft3 -data <data> +map <saved map>` as a new process, so a crash in the game cannot cost unsaved edits.
  There is no second executable and no second setup ([Starting it](#starting-it-one-launcher)).
- **UI toolkit.** The game's UI draws Warcraft III's own FDF frames and has no tree views, property tables or text
  editors. The editor uses [Nuklear](https://github.com/Immediate-Mode-UI/Nuklear): a single-header ANSI C
  immediate-mode toolkit with an SDL2 and OpenGL 3 backend, vendored under `vendor/nuklear/` like the other vendored
  code. Dear ImGui would do the same but brings C++ into a C-only build.
- **The viewport** is the game's renderer, as in `maptool`. Editing overlays (brush circle, selection boxes, region
  rectangles, the pathing view) are drawn by the editor on top, never by changing what the renderer reads from the game.

## Starting it: one launcher

Players and map makers start the same program the same way. The [first-run setup](first-run-setup.md)
(`client/cl_setup.c`, run from `common/main.c` before any data is mounted) already finds the Warcraft III install,
draws with that install's own menu art, works with mouse, keyboard and controller, and hands its renderer to the game.
It grows into the launcher every start shows, laid out like the big studios' launchers: the structure (a game page, one
large Play button, the tool's button beside it, an edition picker, a settings gear, news), never Blizzard's app or its
branding.

| Launcher part | Does | Built from |
|---|---|---|
| The install | The Warcraft III folder in use, with Change (today's install list, folder picker, drop, in-game browser) | the setup screen, as is |
| Edition | Reign of Chaos or The Frozen Throne, remembered (today `-roc`/`-tft`) | `WC3Data_Probe`'s `tft` |
| **Play** | Mounts the data and continues into the main menu in the same window | today's `CL_FirstRunSetup` hand-over |
| **Editor** | Loads `libeditor` and continues into the editor in the same window; shown only when the module is present | new |
| Update | "0.3.0 is ready" with Update, or the download's progress; Restart puts it in place | the updater's state (`CL_UpdateStatus`) moves here from the main menu's box |
| What's new | The latest release's title and entries, with a link to the full notes | the release's `update.json` (`notes`) and `docs/releases/<tag>.md` |
| Settings | Video mode, fullscreen, language of the notes, "start the game directly" | existing cvars |
| Quit | | the setup screen, as is |

- **Starting without it.** `-play` (and any `+map`, `+menu_*` or `-data` start, as today) skips the launcher;
  `-editor [map]` opens the editor directly. The installer's Start menu gets "Open Work Work" (the launcher) and,
  when the editor ships, "Open Work Work Editor" (`-editor`); a Steam Deck non-Steam-game entry can use `-play`.
- **Steam Deck Game Mode** keeps the controller path the setup screen has. The Editor button stays hidden there: the
  editor wants a mouse and keyboard, which Desktop Mode has.
- **One window, one renderer.** As the setup screen does today, the launcher brings up the renderer once; Play and
  Editor keep it, so neither starts a second window or loads the art twice.
- **Size.** `cl_setup.c` is 925 lines against the 1000-line limit: the launcher page goes into its own `cl_launcher.c`,
  and `cl_setup.c` keeps finding and choosing the install.
- **Boundary.** The launcher is engine code and names no game rule; it shows what the editor module and the updater
  report through their function tables.

## Milestones

Each milestone ends with its tests in `make test` and a working editor build; later ones build on earlier ones.

| | Work | Done when |
|---|---|---|
| M0 | Codecs: writers for `w3i`, `w3e`, `doo`, `war3mapUnits.doo`, `w3r`, `wts`, `j`, `wpm`, `shd`, the object files (`w3u`, `w3t`, `w3b`, `w3d`, `w3a`, `w3h`, `w3q`); readers and writers for `w3c`, `w3s`, `imp`, `mmp`; save a map as a new archive | Every file of every generated fixture map reads and writes back byte-identical. Locally, `maptool -roundtrip <map>` (a new mode of `tools/maptool.c`) run over all retail and downloaded maps does the same, and a saved copy loads in `make test-wc3-map-launch` |
| M1 | The launcher (above): the setup screen becomes the page every start shows, with Play, Editor, Update, What's new and Settings; `-play` and `-editor`. Then the editor shell behind its Editor button: open, save, save as; the viewport with `maptool`'s camera; layer toggles (doodads, units, pathing, regions); undo and redo; test-play | Play reaches the main menu and Editor the editor in the same window, with mouse, keyboard and controller (tests through the real event path, as the setup screen's have); a map opened and saved without edits is identical to the original; test-play starts it in the game |
| M2 | Terrain: raise, lower, smooth, plateau, noise; tile painting with the tileset's limit of 16 ground tiles; cliffs and ramps; water. Regenerates `wpm`, `shd`, the minimap (`war3mapMap.blp`) and its icons (`mmp`) | Edited terrain plays in the game with matching pathing; brush operations have tests on the document |
| M3 | Placement: palettes of doodads, destructables, units and items from the SLK tables; owner, facing, scale, variation; start locations; regions and cameras | Placed objects appear in the game where they were put; footprints block pathing as in the game |
| M4 | Map properties (`w3i`: players, forces, size, tileset, loading screen, flags) and the Object Editor (every field of the SLK and profile tables, custom objects in `w3u` and friends) | A custom unit made in the editor plays in the game with its changed fields |
| M5 | Script: edit the JASS, check it with the JASS parser before saving, show errors at their line | A map whose script was edited plays its triggers in the game |
| M6 | The GUI Trigger Editor: read and write `wtg` and `wct`, the categories, events, conditions and actions from `TriggerData.txt`, and generate `war3map.j` the way World Editor does | Every retail map's triggers round-trip and generate a script that plays like the original |

Until M6, a map whose triggers were made in World Editor's GUI keeps `wtg` and `wct` unchanged. Editing its JASS
directly in M5 is possible, but World Editor would write the script again from the GUI triggers the next time it saves
that map; the editor says so when such a map's script is changed.

## Testing

- Codecs: round trips on the generated fixture maps in CI (`games/warcraft-3/tests/resources-src/`), and a local round
  trip over the owner's own maps; retail maps never enter the repository.
- Edits: tests on the document (a brush, a placement, an object field), then save and load the result through the
  game's own readers.
- Maps that matter end to end: load in `make test-wc3-map-launch`, a shot with `tools/oww.py shot`, and opening the
  saved map in Blizzard's World Editor (a manual check by the owner).

## Decisions for the owner

1. **UI toolkit:** Nuklear (C, recommended) or Dear ImGui (C++).
2. **The launcher at every start:** shown at every start (recommended, as the studios' launchers do, with "start the
   game directly" in its settings), or only when the game cannot start by itself, as the setup screen is today.
3. **Where the main menu's update box goes:** into the launcher only (recommended: one place for updates), or both.
4. **Shipping:** whether `libeditor` goes into the releases' installer and AppImage from version 1 (the Editor button
   then appears for everyone), or stays in developer builds until the Trigger Editor exists.
5. **Scope of version 1:** as above, or a smaller first cut (for example terrain and placement only).

## Risks

- **The Trigger Editor** is the largest part: `TriggerData.txt` defines hundreds of functions, and World Editor's script
  generation has many special cases. It comes last and should start with a round-trip over every retail map.
- **Pathing and shadow maps:** the game reads `wpm` and `shd` but has never had to produce them. A saved map's pathing
  must match what World Editor would compute, or units behave differently than in the original.
- **Formats past 1.29.2:** Reforged maps (`w3i` 28 to 33, skins) are read by the game, but the editor writes the 1.29.2
  formats and keeps newer files unchanged.

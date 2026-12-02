# World editor (plan)

**Status: M0 is built ([the map-file codecs](#m0-map-file-codecs-built)), and so is M1's launcher
([Starting it](#starting-it-one-launcher)); M1's editor shell and M2 to M6 are planned.** This page is the
target model and the order of work for Open Work Work's own map editor. It becomes the editor's subsystem doc as the
code lands: each milestone replaces its plan text with what was built, and the page loses "(plan)" when version 1
ships.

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
| Reading and writing a map | the map-file codecs and the map document (M0, [below](#m0-map-file-codecs-built)): every file the editor needs, byte for byte, and a saved archive |
| Writing map archives | `SFileCreateArchive`, `SFileCreateArchiveWithPrefix`, `SFileAddFile`, `SFileAddFileFromBuffer` in `common/mpq.c`; `mpqtool create`/`pack` (`tools/mpqtool.c`) |
| How the game reads a map | `common/world.c` and `games/warcraft-3/common/world_w3.c` (`cm_w3_readers[]`): `w3i` (formats 18, 25, 28 to 33), `w3e`, `doo`, `war3mapUnits.doo`, `w3r`, `wpm`, `shd`, `wts`, `j`, `w3u`, `w3t`, `w3b`, `w3d`, `w3a`, `w3h`, skins and misc text, minimap and preview images |
| Formats, field by field | [Map (W3M/W3X)](games/warcraft-3/file-formats/map.md), [SLK](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/file-formats/slk.md), [MDX](games/warcraft-3/file-formats/mdx.md) |
| Drawing the map | `renderer/` and `games/warcraft-3/renderer/` (terrain, cliffs, water, MDX, weather); `tools/maptool.c` already opens a map in its own window with a draggable camera (244 lines) |
| Unit, item, ability and doodad data | `games/warcraft-3/sheet/` and `g_metadata.c` schema tables (the Object Editor's fields) |
| Checking a script | the JASS parser and VM (`games/warcraft-3/jass/`) |
| Pathing and doodad footprints | `PathTextures\*.tga` loading (`M_LoadPathTex`) and the pathing grid the game builds from `wpm` |
| Writing BLP images | `tools/blpgen.c` |
| Writing map files in tests | `tools/wc3fixturegen.py` (launch maps, and a codec map of every file per `w3i` format), `tools/wc3terrainfixturegen.py` |

The game itself reads no `w3c` (cameras), `w3s` (sounds), `w3q` (upgrades), `war3map.imp` (imports), `.mmp` (minimap
icons) or `wtg`/`wct` (GUI triggers). The codecs read and write all of these but `wtg`/`wct`, which stay raw until M6.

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
  immediate-mode toolkit with an SDL2 and OpenGL 3 backend, vendored as checked-in sources in its own `vendor/` folder
  like the other vendored code. Dear ImGui would do the same but brings C++ into a C-only build.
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
| **Editor** | Loads `libeditor` and continues into the editor in the same window; shown only when the module is present | The button and the probe are built: `libeditor.dll`/`.so`/`.dylib` that exports `GetEditorAPI` shows it, and `CL_Launcher` returns `LAUNCH_EDITOR`. `common/main.c` has no editor to hand over to yet and quits |
| Update | The updater's state (`CL_UpdateStatus`) with Update, the download's progress, Restart | Built; the main menu's box is gone |
| What's new | The latest release's title and entries, with Release Notes | Built, from `update.json`'s `title` and `entries` ([updates.md](updates.md#whats-new)) |
| Settings | Video mode, fullscreen, "start the game directly" | Built. The notes come in English only; a language setting waits for translated notes |
| Quit | | Built |

- **Starting without it.** `-play` (and any `+map`, `+menu_*`, `+load`, `-connect` or `-data` start, as before)
  skips the launcher; **Start the game directly** in its settings does too, and `-launcher` brings it back.
  `-editor [map]` will open the editor directly: until the module exists, the launcher opens and says there is no
  editor yet. The installer's Start menu gets "Open Work Work" (the launcher) and, when the editor ships, "Open Work
  Work Editor" (`-editor`); a Steam Deck non-Steam-game entry can use `-play`.
- **Steam Deck Game Mode** keeps the controller path (A, B, X, Y, Start, D-pad). The Editor button stays hidden
  there: the editor wants a mouse and keyboard, which Desktop Mode has.
- **One window, one renderer.** The launcher brings up the renderer once; Play keeps it (and reloads its start-up
  assets once the data is mounted, `CL_LauncherMounted`), so the game starts no second window and loads no art twice.
  Editor will do the same.
- **Boundary.** The launcher is engine code and names no game rule; it shows what the editor module and the updater
  report through their function tables.

## Milestones

Each milestone ends with its tests in `make test` and a working editor build; later ones build on earlier ones.

| | Work | Done when |
|---|---|---|
| M0 | **Built**, [below](#m0-map-file-codecs-built): codecs for `w3i`, `w3e`, `doo`, `war3mapUnits.doo`, `w3r`, `w3c`, `w3s`, `wts`, `j`, `wpm`, `shd`, `imp`, `mmp` and the object files (`w3u`, `w3t`, `w3b`, `w3d`, `w3a`, `w3h`, `w3q`); the map document; save a map as a new archive | Every file of every generated fixture map reads and writes back byte-identical (`wc3_mapcodec.*`); `maptool -roundtrip` over the 337 maps of the 1.29.2 install does the same; a saved copy plays in `make test-wc3-map-launch` |
| M1 | The launcher (above, done): the setup screen became the page every start shows, with Play, Editor, Update, What's new and Settings; `-play` and `-editor`. Then the editor shell behind its Editor button: open, save, save as; the viewport with `maptool`'s camera; layer toggles (doodads, units, pathing, regions); undo and redo; test-play | Play reaches the main menu (done, `launcher.*` in `make test-commands` through the real event path) and Editor the editor in the same window, with mouse, keyboard and controller; a map opened and saved without edits is identical to the original; test-play starts it in the game |
| M2 | Terrain: raise, lower, smooth, plateau, noise; tile painting with the tileset's limit of 16 ground tiles; cliffs and ramps; water. Regenerates `wpm`, `shd`, the minimap (`war3mapMap.blp`) and its icons (`mmp`) | Edited terrain plays in the game with matching pathing; brush operations have tests on the document |
| M3 | Placement: palettes of doodads, destructables, units and items from the SLK tables; owner, facing, scale, variation; start locations; regions and cameras | Placed objects appear in the game where they were put; footprints block pathing as in the game |
| M4 | Map properties (`w3i`: players, forces, size, tileset, loading screen, flags) and the Object Editor (every field of the SLK and profile tables, custom objects in `w3u` and friends) | A custom unit made in the editor plays in the game with its changed fields |
| M5 | Script: edit the JASS, check it with the JASS parser before saving, show errors at their line | A map whose script was edited plays its triggers in the game |
| M6 | The GUI Trigger Editor: read and write `wtg` and `wct`, the categories, events, conditions and actions from `TriggerData.txt`, and generate `war3map.j` the way World Editor does | Every retail map's triggers round-trip and generate a script that plays like the original |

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
| `games/warcraft-3/common/w3_mapdoc.c`, `.h` | The map document: `W3Map_Open` reads every file of an archive held in memory, `W3Map_Decode` decodes what a codec knows (`war3map.w3i` first), `W3Map_Save` writes a new archive behind the map's own HM3W header with a fresh `(listfile)`, `W3Map_RoundTrips` compares one file |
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
| `war3map.wts` | text | entries kept as exact text: lead (`STRING n`, comments, `{`), text, close; byte order mark, newlines and blank lines survive |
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

## Testing

- Codecs: round trips on the generated fixture maps in CI (`tools/wc3fixturegen.py`,
  `games/warcraft-3/game/tests/t_mapcodec.c`), and a local round trip over the owner's own maps (`tools/oww.py
  roundtrip`); retail maps never enter the repository.
- Edits: tests on the document (a brush, a placement, an object field), then save and load the result through the
  game's own readers.
- Maps that matter end to end: load in `make test-wc3-map-launch`, a shot with `tools/oww.py shot`, and opening the
  saved map in Blizzard's World Editor (a manual check by the owner).

## Decisions

Decided by the owner on 2026-12-02:

1. **UI toolkit:** Nuklear, so the build stays C.
2. **The launcher shows at every start**, with "start the game directly" in its settings and `-play` to skip it.
3. **Updates live in the launcher only:** the main menu's update box goes away when the launcher has it.
4. **The editor ships from version 1:** `libeditor` goes into the installer and the AppImage, and the Editor button
   appears for everyone once version 1 is done.

Still open: the **scope of version 1**, as above or a smaller first cut (for example terrain and placement only).

## Risks

- **The Trigger Editor** is the largest part: `TriggerData.txt` defines hundreds of functions, and World Editor's script
  generation has many special cases. It comes last and should start with a round-trip over every retail map.
- **Pathing and shadow maps:** the game reads `wpm` and `shd` but has never had to produce them. A saved map's pathing
  must match what World Editor would compute, or units behave differently than in the original.
- **Formats past 1.29.2:** the codecs read and write Reforged maps (`w3i` 28 to 33, skins, local camera rotations) in
  their own formats, but no retail Reforged map has been round-tripped yet (the owner's install is 1.29.2), and
  Reforged-only versions (`doo` 13, `w3s` 2 and 3) stay raw. A new map is written in the 1.29.2 formats.

# M1: the editor shell (built)

Part of the [map editor](../editor.md).

`openwarcraft3 -editor [map]`, or the launcher's Editor button, opens the editor in a window of its own (the launcher's Editor starts this program with `-editor`), maximised
(`re.SetWindowState(WINDOW_MAXIMIZED)`: out of fullscreen, then maximised on its display; a `vid_hidden` window keeps its size for
scripted shots, and `test_editor_window.c` checks it): World Editor's menu bar (File, Edit, View) and toolbar, the map through the game's renderer with overlays over it, and a
status bar. Every text, icon and dialog size comes from [World Editor's own data](../editor.md#world-editors-own-data) in the
player's archives, so a German install shows a German editor; the shell is drawn in the colours of a Windows dialog.

![The editor with Echo Isles open in a German install: World Editor's menus and toolbar, the terrain, doodad markers in green and a unit marker in orange](../images/editor-m1.jpg)

| Code | What it holds |
|---|---|
| `client/editor.h` | The module interface, `EDITOR_API_VERSION` 4 (2: `refExport_t` gained `UpdateMapFile`, [M2](terrain.md); 3: the console's commands, [scripted control](scripted-control.md); 4: `refExport_t` gained `UpdateMapFilePart`, a brush stroke's rectangle, [M2](terrain.md#stroke-cost)): `editorImport_t` (the window's `refExport_t`, file reads, the map list, loose and user map paths, cvars, `StartGame`, `AddCommand` to `InsertText`) and `editorExport_t` (`Init`, `Shutdown`, `Event`, `Frame`). The module exports only `GetEditorAPI` |
| `client/cl_editor_lib.c` | Finds the module beside the program (`SDL_GetBasePath()`, then its `../lib/`): `CL_EditorPresent` for the launcher, `CL_Editor` for `-editor` and the button. Kept apart so the launcher's tests decide whether a module is there |
| `client/cl_editor.c` | The host. `CL_EditorRun` fills the import, runs the `+` commands (`+screenshot`, `+com_frame_limit`) and the editor's frames at about 60 a second: window events, `com_cmdfile` or the command buffer once, the [scripted](scripted-control.md) events, `re.BeginFrame`, `Frame`, `re.EndFrame`. `StartGame` is `CreateProcessW` with `CL_EditorCommandLine`'s quoting on Windows and `posix_spawn` elsewhere; `CL_EditorArgs` reads `-editor [map]` |
| `games/warcraft-3/editor/ed_main.c` | `GetEditorAPI`, SDL events into Nuklear input, the frame, the font (`fonts/NotoSans-Regular.ttf` with Latin, Greek and Cyrillic glyphs), the Windows colours, `Ed_Fail` |
| `ed_we.c` | World Editor's data: `UI\WorldEditStrings.txt` by `WESTRING` key, `UI\WorldEditLayout.txt` through a DDX schema |
| `ed_doc.c` | The document (`edDoc_t`): open, save, save as, test-play's copy, the history of edits |
| `ed_view.c`, `ed_view.h` | The camera, the overlays, picking (the models first, then the markers) and dragging |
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
  `~/.local/share/warcraft-3/Maps/`), where the game finds it by that path; onto a file that exists it asks first
  ([the overwrite question](escape.md#save-as-onto-a-file-that-exists)). When every decoded file still encodes to
  the bytes it was read as (`Ed_Unchanged`), the save writes the archive exactly as read; otherwise `W3Map_Save` packs
  a new archive, which becomes the document's base for the next comparison. A map with files no name reaches saves
  only unchanged.
- **The status bar** shows on the left what went wrong last as World Editor's error and the path ("Datei kann nicht
  geöffnet werden. (Maps\X.w3x)"), with the detail in the log (`Ed_Fail`); an open or save that works clears it. On
  the right: the map's path, `*` when changed, its doodads and units (`WESTRING_DOODADS`, `WESTRING_UNITS`), and whether it is a
  [melee map](melee.md) (`WESTRING_STAT_MELEE`), that part as wide as its text. Left of the error, in a third of
  the bar (`ED_STATUS_INFO`, a fixed share so the error does not move with the pointer's numbers), `ed_status.c`
  says where the pointer is and what a click does: `WESTRING_POINT` with the ground point under the pointer in world
  units and `WESTRING_CLIFFLEVEL` with the cliff layer of the vertex nearest it (the file's number: a new map's
  ground is 2) while the pointer is over the map; `WESTRING_BRUSH` with the chosen brush, ground tile or the object
  the Doodad or Unit palette places, by its button's text; `WESTRING_SELECTION` with the selected object's name as
  its palette lists it (a region's or a camera's own). "Punkt: (300, -400)   Klippenstufe: 2   Pinsel: Flagge,
  Menschen" on a German install. **TODO:** World Editor 1.29.2's status bar is its code's: that it shows the point, the cliff level, the
  brush and the selection is from memory of it, and its order, form and words are not compared; the four strings
  are in its data without saying where it uses them. `editor.status_bar_names_the_point_the_brush_and_the_selection`
  (`test_editor_status.c`) covers each part in both editions.
- **Edits and the history.** An edit is a command (`edCmd_t`): a move with its old and new position, or a delete that
  holds the record while it is out of the file. The history keeps `ED_MAX_HISTORY` (256) of them: undo and redo walk
  it, a new edit ends the redo branch, the oldest is forgotten when it is full. The document remembers where in the
  history it was saved, so undoing back there makes it unchanged again; once that point has left the history, the map
  stays changed. M1's edits: drag a doodad's or unit's marker, Delete the selected one.
- **The viewport.** `tools/maptool.c`'s camera: 34 degrees down, 1650 units away, a 50 degree field of view. A drag on
  the map pans ([panning by dragging](viewport-pan.md)), the wheel zooms from 400 to 4000 units. The renderer draws the map's ground as the game does
  (`re.RegisterMap`, `re.RenderFrame`): terrain, cliffs, water. The view sets `RDF_NOFOG`: the renderer's fog of war
  is filled by the game's server, which the editor never runs, and the map draws black without it. It also sets
  `waterBaseColor` to white, the neutral tint the client gives a game that publishes no `CS_SCENE_WATER_COLOR`: the
  terrain shader multiplies water by it, and a view left at zero drew every water tile with alpha 0, so the editor
  showed the sea floor and its shipwrecks where the minimap showed water (`test_editor_water.c`). The view samples
  the [map's terrain and unit lights](models.md) at noon in both Classic and Enhanced lighting. The overlays are
  Nuklear shapes on a background canvas drawn after it, from the document: doodads (green) and units (orange) as
  markers, the selected one larger and white; pathing (`war3map.wpm`: unwalkable red, unbuildable blue, blight purple)
  as tinted runs on the ground; regions (`war3map.w3r`) outlined in their colour with their names, and since M3 the
  selected one white and the cameras (`war3map.w3c`) as markers with a line ([M3](regions-and-cameras.md)). View toggles each;
  pathing starts off. Placed doodads, destructables and units are entities in the game, sent by its server, so M1
  drew them as markers; M3 draws their models from the document ([models in the viewport](models.md)),
  and a marker stays only where no model loads.
- **Budgets.** The backend indexes vertices with 16 bits, so a frame draws at most `ED_MAX_MARKERS` (6000) markers and
  `ED_MAX_PATH_RUNS` (6000) pathing runs; the log says to zoom in when a frame first has more. Zoomed out, one run
  steps over several cells.
- **Test-play** (File > Test Map, Ctrl+F9) writes the document as it is to `Maps\Test\<name>` in the user's folder and
  starts `openwarcraft3 -data <data> -tft|-roc +map Maps\Test\<name>` as a process of its own: a `.w3x` always with
  `-tft`, a `.w3m` in the edition the editor runs. The document keeps its path and its unsaved state.
- **Keys.** Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+F9, Ctrl+Q (Exit), Ctrl+Z, Ctrl+Y, Delete; the arrows pan
  ([arrow keys](viewport-keys.md)); Escape closes an open menu, cancels a dialog, and with neither deselects ([Escape](escape.md)). **TODO:** World
  Editor's accelerator table is in its code, not its data; Ctrl+N is not compared.
- **UI scale.** On a high-density screen the shell is drawn at the desktop's scale: [UI scale](ui-scale.md).
- **Builds.** `make build` makes `build/lib/libeditor.dll`/`.so`, except with `GL_BACKEND=gles3`: the backend draws
  with desktop GL calls GLES lacks. Development builds and releases have the module, so their launcher shows Editor
  (decision 4; `dist-scripts/*/package.sh` fails without it, and the Flatpak builds and installs it by name).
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

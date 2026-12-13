# The Start panel

Part of the [map editor](../editor.md) and its [shell](shell.md). A map downloaded to `~/Downloads` could not be
opened: Open lists only the maps the game can start, so the file had to be moved into a Maps folder by hand first,
and an editor without a map showed an empty black centre.

**Beyond World Editor 1.29.2**, which opens on a new map and has no start page. The model is Unity Hub and Unreal's
Project Browser: the work of last time first. Decided with the game-design skill's interface pages:
`menus-and-screens.md` ("chunk by frequency": what is touched every session is one click away, so the recent maps
are rows, not a menu) and `guidance-and-feedback.md` (error prevention: the download is copied, never written).

| Part | What it does |
|---|---|
| Title | World Editor's application name (`WESTRING_APPNAME`) |
| New Map, Open Map | The File menu's items by World Editor's texts (`WESTRING_MENU_NEW`, `WESTRING_MENU_OPEN`): New Map's dialog, Open's list of the maps the game can start |
| Open Map File | The system's file picker (Windows' file dialog, `osascript` on macOS, `kdialog` or `zenity` on Linux) filtered to `.w3m` and `.w3x`; also in the Command Palette (`Ctrl+K`, `file.open_file`) |
| The drop line | A `.w3m` or `.w3x` dropped anywhere on the editor's window opens, also with a map open (the question about unsaved changes comes first, as Open asks it); a drop while a dialog is up is logged and not opened |
| Recent maps | [The recent maps](recent-maps.md), the most recent first; a click opens one |

**When it shows.** Whenever no map is open and no dialog is up: started with `ed_new_map_on_start 0` (the shipped
default `1` starts on [New Map's map](new-map.md#the-map-the-editor-starts-with), as World Editor does), after the
last map's tab is closed, or when New Map at the start failed.

**A file from outside the game's folders** (the picker's, a drop's) is copied into the user's `Maps` folder first,
as a map dropped onto the game's menu is (`FS_ImportUserMap`: the same name, ` (2)` and on when another file holds
it, the existing copy when the bytes are the same), and the copy opens. The download itself is never written. A file
already inside a folder the game reads opens at its own path; a save over it keeps
[the original once](original-map.md).

The texts the panel adds (Recent maps, Open Map File, the drop line) are English: World Editor's strings have none
for a start page. They are `ED_START_*` in `games/warcraft-3/editor/ed_start.h`.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_start.c`, `ed_start.h` | `Ed_StartFrame` (the panel, from `ed_ui.c`), `Ed_StartFile` (import and open, also for a drop from `ed_main.c`), `Ed_StartPick` |
| `client/cl_setup.c` | `CL_PickPath`: the system's picker, a folder for the launcher or a map file for the editor |
| `client/cl_editor.c`, `client/editor.h` | `editorImport_t.PickMapFile` and `ImportMap` (editor API 10); the host frees a dropped path after the editor saw it |

- **Checks.** `editor.start_panel_lists_recent_maps_and_opens_a_downloaded_map` in `make test-commands`
  (`games/warcraft-3/tests/test_editor_start.c`): no map open shows Recent maps, New Map, Open and Open Map File; a
  click on a recent map opens it and the panel goes; with the tab closed it is back; Open Map File (the picker
  answered by the test) and a dropped file each open their copy in the user's `Maps` folder, byte for byte, and the
  downloads stay as they were.
- **Capture.** `build/bin/openwarcraft3 -data <wc3> -tft -editor +set vid_hidden 1 +set ed_new_map_on_start 0
  +set ed_recent_0 'Maps\(4)LostTemple.w3m' +set com_frame_limit 60 +wait +wait +wait +wait +wait +screenshot`
  with `HOME` set to a scratch folder writes `screenshots/shot0000.jpg` in the working folder.
- **Not yet.** A map's preview picture and size beside its row, pinning a map, removing one from the list.

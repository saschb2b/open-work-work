# Scripted control

Part of the [map editor](../editor.md).

An agent or a test drives the editor's real GUI from a command file, also with a hidden window. `com_cmdfile` names
the file; the editor reads it once a frame, runs it and deletes it ([runtime](../architecture/runtime.md)). The host's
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
| `ed_choose id [owner]` | a four-letter object id; a player number, the chosen owner when left out | The Unit palette's object of that id chosen for that owner, else the Doodad palette's, with the palette and its menus as the clicks would leave them; an id the open map's palettes do not list is an error ([choosing by id](choose-by-id.md)) |
| `ed_place x y [facing]` | world units; degrees | The object chosen in the Doodad or Unit palette placed at exactly that point, one edit as a click's; a building, a start location or a doodad with a pathing texture goes on its grid, and the log says where it stands ([exact positions](exact-placement.md)). With a facing the placement faces that way instead of World Editor's own ([placing with a facing](choose-by-id.md#place-with-a-facing)) |
| `ed_state` | | One line: `editor: state map= changed= dialog= focus= palette= brush= tile= cliff= shape= size= object= owner= selected= view= window=WxH scale= pointer=x,y ground=x,y doodads= units= regions= cameras= history=done/count status="..."` (and `selection=N clipboard=N paste=0|1` after `selected=`), and while the Object Editor is open ` oe= oe_raw= oe_object= oe_field= [oe_level=] oe_value="..."` |

| `quit` | | The editor ends, as the game's `quit` ends a game: without the save-changes question, and with a changed map the log says `editor: quit: the unsaved changes to <map> are dropped`. `tools/oww.py shot editor:MAP --do` sends it after the script's last line; closing the window still asks (#1781) |

`ed_camera`, `ed_point`, `ed_stroke`, `ed_choose`, `ed_place`, `ed_state` and `quit` are the editor module's and exist while it runs; `ed_place`
takes any point of the map, in view or not. For the others a point off the
map, off the window or under a window part (menu, toolbar, palette, dialog, status bar) is an error, and nothing
moves. `ed_state`'s names are identifiers, not World Editor's texts, which follow the install's language: `changed`
0 or 1; `palette` `terrain`, `doodads`, `units`, `regions` or `cameras`; `brush` `raise` ... `ramp` in `edBrush_t`'s
order, or `none`; `tile`, `cliff` and `object` four-letter ids, `object` `region` while the Region palette's Add is
chosen (a drag then draws a region) and `none` when a click places nothing; `owner` the chosen unit's player number;
`selected` `layer:index` (`regions:1`, `cameras:0`: a click in a palette's list or on the map selects), the main
object of a selection of several, and `selection` how many doodads and units are selected ([selection](selection.md)); `clipboard` how many are on the clipboard and
`paste` whether the pointer carries them ([cut, copy and paste](clipboard.md)); `view` the
View layers shown; `dialog` and `focus` Nuklear's window names (a dialog's is its title); `pointer` window pixels; `ground` the
world point the editor picks under the pointer, `none` off the map or over a window part; `history` edits applied and
kept; `status` the status bar's error. The Object Editor's keys come last and only while its window is open: `oe`
the tab, `oe_raw` the raw data view, `oe_object` and `oe_field` the chosen object's and field's ids, `oe_value` the
field's stored value ([raw data, Find and ed_state](object-find.md)). A line holds 2304 bytes.

While the Trigger Editor is up the line ends in ` te= te_categories= te_triggers= te_variables= te_name="..."`: the
chosen row (`map`, `category` or `trigger`), the counts and the row's name
([the Trigger Editor](triggers.md#scripted-control)).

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
| `client/cl_editor_input.c` | The host's commands (`ed_move` to `ed_paste`), their queue (`CL_EDIN_QUEUE`, 256 events a frame) and the pointer, buttons and modifiers they hold; `CL_EditorInputFrame` hands the queue to the module's `Event` and mirrors a key event's modifiers into `SDL_SetModState`; while it does, `editorImport_t.EventScripted` (`EDITOR_API_VERSION` 15) says so, which is how the editor tells an AI request's input from the user's ([who made an edit](agent-panel.md#who-made-an-edit)). Text goes to `Event` like the rest, never through `SDL_PushEvent` (sdl2-compat crashed on a queued `SDL_TEXTINPUT`). Game-neutral: pixels and key names only. The game registers the same commands under `OWW_UI_TEST=1` and polls the queue before SDL's events (`CL_ScriptedInputPoll`), so `tools/oww.py shot --do` drives the game with them ([input scripts](../running-the-game.md#input-scripts)) |
| `client/cl_editor.c` | A frame: window events, then the command file or the buffer once (`if (!Com_RunCommandFile()) Cbuf_Execute()`), then the scripted events, then the frame |
| `client/editor.h` | `EDITOR_API_VERSION` 3: `editorImport_t` gained `AddCommand`, `RemoveCommand`, `Argc`, `Argv` and `InsertText`, last, so the module adds its own commands and hands steps to the host ahead of the script's next line |
| `games/warcraft-3/editor/ed_control.c`, `ed_control.h` | `ed_camera`, `ed_point`, `ed_stroke`, `ed_place`, `ed_state` (`Ed_StateLine`), `quit` (`ed.quit`, which ends the host's loop after the frame), added at `Init` and removed at `Shutdown`; a world point's pixel through the last frame's view, checked against the map, the window and the window parts, and traced back to the ground point the editor would pick |
| `games/warcraft-3/editor/ed_view.c` | `Ed_MapRect`, `Ed_SetCamera` (logged outside the wheel's zoom) |
| `games/warcraft-3/editor/ed_main.c`, `ed_nuklear.h` | The module's own clipboard hooks, so the test device has them too; typed text past `NK_INPUT_MAX` (1024 bytes a frame, Nuklear's 16 before) logged |
| `common/cmd.c` | `wait N`; `Cbuf_InsertText`; the 128 KB buffer; a line past 1024 bytes refused; `Com_RunCommandFile`, moved from `common/main.c`, reads the whole file into the buffer |

- **Checks.** `editor.quit_ends_the_editor_with_and_without_changes` (`test_editor_quit.c`) ends the editor by
  `quit` through the host's loop, before the frame limit, on the pathing map unchanged and changed; a run of
  `tools/oww.py shot editor:MAP --do` against a program without `quit` says so (`tests/test_oww_input.py`).
  `editor.scripts_drive_the_editor_through_com_cmdfile` (`games/warcraft-3/tests/test_editor_control.c`)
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
  128 KB. `editor.ed_state_names_the_region_and_camera_palettes` (`test_editor_state.c`) runs `ed_state` with the
  Region palette, its Add chosen and the Camera palette shown, each reached through the Layer menu, in both editions:
  the palette's name table had stopped at `units`, and `ed_state` with either palette shown read past it and crashed.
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
  half gone on screen; height strokes there hit it too. [Terrain deformation](../games/warcraft-3/terrain-deformation.md)
  relies on counts that height never changes; the editor's tile edits change them.
- **Not yet.** A command that finds a text's pixel (an agent reads them off a screenshot, a test off the frame's
  texts); the right-hand modifier keys; typing a `"` outside quotes.

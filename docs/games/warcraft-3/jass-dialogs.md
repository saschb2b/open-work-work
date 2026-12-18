# JASS choice dialogs

The Warcraft game module owns `DialogCreate`, `DialogDestroy`, `DialogClear`,
`DialogSetMessage`, `DialogAddButton`, `DialogAddQuitButton`, `DialogDisplay`,
`TriggerRegisterDialogEvent`, `TriggerRegisterDialogButtonEvent`,
`GetClickedButton`, and `GetClickedDialog`.

## Ownership and input

`level.dialogs` and `level.dialog_buttons` are bounded pools (64 dialogs, 256
buttons). `DialogClear` and `DialogDestroy` release slots for reuse, and each
reuse advances a generation stored in the ID's high bits
(`(generation << 16) | (slot + 1)`). A late click, a stale registration, or a
saved ID for a released occupant never matches the slot's new occupant.
Exhaustion is refused and logged to stderr. The server
retains the message, labels, hotkeys, visibility, and ownership; the universal
client receives an ordinary server-authored `svc_window` and returns
`jassdialog <dialog-id> <button-id>`. The game validates both IDs, parentage,
client identity, and player-specific visibility, then consumes that visibility
before emitting an event. Duplicated network commands are ignored.

`UI_WINDOW_CLOSE` is a generic server-to-client `svc_window` operation carrying
only the window ID. It is not a Warcraft-specific UI protocol. It lets
`DialogDisplay(false)`, `DialogClear`, and `DialogDestroy` release modal focus
without synthesizing an answer. The client's `close_window_command` handles a
selected button's local closure without changing simulation state.
When a result dialog has paused the single-player game, the selected dialog
event is drained synchronously so its JASS button action can run without
waiting for a simulation frame.

The generic interactive window uses `UI_WINDOW_MODAL | UI_WINDOW_UNIQUE |
UI_WINDOW_NO_PAUSE | UI_WINDOW_NO_ESCAPE`: the client asks for no pause, because
the game owns it. Text is resolved through `G_LevelString` and the existing FDF
UI layer.

**A shown dialog pauses a single-player game.** `DialogDisplay(true)` blocks input immediately.
A running script gets the next [script turn](jass-timers.md#script-sleeps) before the game stops.
The pause lasts until the dialog is answered, hidden or cleared. Probe `dp.w3m` (BootyBay with a
200 s timer dialog, a `TICK n` line each
second and `DialogDisplay` at tick 30) stayed at tick 30 and 2:51 in retail; BK's Gem TD v4.0 waits
at "Level 1 in... 00:00:54" under its difficulty and mode dialogs. `g_dialog.c` sets the player's
`WC3_MODAL_DIALOG` modal bit on show and on the restore after a load (modal flags are not saved),
and clears it on a click, `DialogDisplay(false)` of the shown dialog, `DialogClear` and
`DialogDestroy`. The existing modal policy (`G_RefreshQuestPause`) turns it into a pause only while
exactly one client is connected, so a LAN game with two players runs on. A close during opening cancels
the request. A dialog restored on load is already open. The button event runs before the first wakes
after release. The hold itself consumes none of a fresh child's delay, even when it lasts longer than
the requested wait. See `wc3_dialog_pause.*` and `wc3_jass_dialog_clock.*`.

**A shown dialog darkens the world behind it, as the pausing windows do.** Measured 2026-12-13 in 1.29.2 (#835,
#922; probes `tod12`, `dlg1`, `dlg2`, `qm1` and `qm2`: flat Lordaeron ground at noon with fog and the dark mask
off, single player, 800x600 PNG, each shot against one without the window):

| Shown | World pixels | HUD, minimap |
|---|---|---|
| a script dialog | 0.38 to 0.39 of their value without it, evenly across the brightness range | unchanged |
| the Game Menu (F10) and its Options and Save Game panels, Quests (F9), the Message Log (F12) | the same 0.39 | unchanged |
| the chat entry box (Enter) | unchanged | unchanged |
| `PauseGame(true)` alone, and the Game Menu opened under it | unchanged | unchanged |

Ours draws it as the player's cinefilter: `G_WriteClientCineFilter` (`g_main.c`) sends black at
`WC3_DIALOG_DIM_ALPHA` (157 of 255, 0.384 left) with `BLEND_MODE_BLEND` while the player has any modal bit
(`WC3_MODAL_DIALOG`; `WC3_MODAL_CLIENT`, which the client sends for the windows without `UI_WINDOW_NO_PAUSE`: the
Game Menu, Quests and the Log; `WC3_MODAL_QUEST`), the game is not paused by `PauseGame`, and the map shows no
filter of its own. So it covers the 3D view only, the world beside a centred console on a wide window included
([cine filter](cine-filter.md#beside-the-bars)), and stays under every HUD layer ([cinematics](cinematics.md)). The
Allies dialog has no allies to show in a single-player game, so it was not measured; ours does not dim under it
(`UI_WINDOW_NO_PAUSE`), nor under the Messaging dialog. Nor is a multiplayer game measured, where these windows do
not pause; ours dims there too. The filter is written every frame and also by `G_SetClientModal`, because a modal
can pause a single-player game before the next frame. The paused server still sends player
states. A
map's own filter wins over the dim (how 1.29.2 stacks the two is not measured), and so does a skipped cutscene's
hidden one. Whether retail fades the dim in was not measured; ours shows it at once. This was BK's Gem TD v4.0 at
its start (#835): its difficulty and mode dialogs made retail's Sunken Ruins ground 46,45,25 where ours drew
114,113,65. Its `main` runs `SetTimeOfDay(12)` and `UseTimeOfDayBJ(false)` through
`ConditionalTriggerExecute` before the first frame, and both games start at 0:00 without it
(`GetFloatGameState(GAME_STATE_TIME_OF_DAY)` read 0.000 in both), so the clock was not the cause.
Test: `wc3_dialog_dim.*`.

Under that dim 1.29.2 also **lights the world as at noon, whatever its clock says**, and the clock keeps its moon.
Probes `nltm`, `nltd`, `nltu`, `nlt0` and `nlt12` (2026-12-13; flat ground, fog and mask off, the clock held with
`UseTimeOfDayBJ(false)`): with Lordaeron's day-night models at midnight the ground read 25,59,29, with Dalaran's
21,49,24, and under `DialogDisplay` 29,41,14 in every probe, noon's 76,106,35 times 0.38. Lordaeron's, Dalaran's and
Underground's noon read alike, so whether that is the map's noon or a fixed light is not measured; ours takes noon
(`WC3_DIALOG_LIGHT_HOURS`). A dialog shown in the same tick as `SetTimeOfDay` keeps the old light in both games, as
the paused game runs no tick to relight. `G_WriteClientCineFilter` writes the light's phase into
`UI_PLAYERSTAT_LIGHT_PHASE`, the clock's otherwise; the clock stays in `UI_PLAYERSTAT_ENV_PHASE`. Ours dimmed the
night light instead (7,17,9), so Fight Of Characters 9.1a, which opens on its Kills For Win dialog at night, kept a
dark blue pool of light where retail's turned grey. Only script dialogs were measured at night; the Game Menu,
Quests and the Log share the dim and so the noon light. Test: `wc3_dialog_light.*`.

## Layout

`UI_JassDialogShow` (`games/warcraft-3/game/script/g_dialog.c`) clones the stock
`UI\FrameDef\UI\ScriptDialog.fdf` (identical in War3.mpq and War3x.mpq): a
0.288 x 0.112 `DIALOG`, its backdrop, and `ScriptDialogText` (inherits
`EscMenuTitleTextTemplate`, 0.015 font, `SetPoint TOP, "ScriptDialog", TOP, 0.0,
-0.03`, no width or height). Rows are cloned `ScriptDialogButton`s (0.035 tall), the first hung 0.010 below the
title's bottom, the next 0.003 apart. With an empty message the first row hangs from the dialog's top at −0.025,
leaving the spare space below the last choice. A title moves to the top at half the spare space, so the title and
its rows are centred. The box height is described in [Box height](#box-height). The first choice opens with
`EscMenuButtonTextTemplate`'s `FontHighlightColor` (white), the rest with `FontColor` (gold). A map's inline
colours still apply. This sets the initial appearance only.

The dialog is centred 0.055 above the screen's middle (`SetPoint CENTER` to the screen, y +0.055), and the client
grows it about that centre. Retail 1.29.2 measured (probe maps on Booty Bay, 1024x576 window, 960 px per UI unit): a
title and two or five buttons, or no title and two or five buttons, all centre the box at row 235.5 of 576, 52.5 px
(0.0547) above the middle; Element TD 3.0's host dialog does the same. Test: `wc3_dialog_centre.*`. Whether the
escape menu, the allies dialog and the log follow the same rule is not measured (they still centre on the middle).

The upper bar belongs to the viewer's cached console. `G_SetClientModal` invalidates and refreshes it immediately
when `WC3_MODAL_DIALOG` changes, since the pause can prevent another tick. `UI_WriteConsoleBackdrop` clears all
four commands while the dialog shows. This selects the FDF's disabled art and plain keys (`QUESTS`, `MENU`,
`ALLIES`, and `LOG` in single player, where the fourth button shares the Chat frame). BattleShips PRO renames
only the enabled `KEY_*` strings and shows stock names under a vote. Fight Of Characters overrides `QUESTS` too.
Test with `wc3_dialog_choices.*`.

### Box height

1.29.2 sizes the box in whole tiles of the backdrop's `BackdropCornerSize` (0.048; the width 0.288 is six). It
uses the fewest tiles that hold the content with 0.03 above and below it (`G_DialogBoxHeight`). The content is
the title (0.015 per line plus 0.010 to the first row, none without a title) and the rows (0.035 each, 0.003
apart). The FDF's 0.112 is not a minimum: one untitled row gets two tiles (0.096).

| Rows | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| One-line title | 109 | 155 | 201 | 201 | 247 | 293 | 339 | 385 |
| No title | 63 | 109 | 155 | 201 | 247 | 247 | 293 | 339 |

The figures are pixels between the gold borders at 1024×576 (960 px per UI unit), read at x = 420. That is the
box less 0.015 of border inset on each side. The title row for 8 rows is computed: that box reaches past the
console, where the scan stops. A two-line title with three rows measured 201 px, the same as one line, and its
title and rows moved down by half a line. Every value in 0.0265..0.0305 for the margin fits all 17 probes; 0.03
is the FDF's own title offset.

The game counts a title's `|n` and newline breaks for the height, and the title box stays one line: the client
adds those lines when it lays out the dialog, and they push the rows down. `frame.value` is 0.03, so the client
grows the box only for lines it wraps (`UIFLAG_SIZE_TO_CONTENT`), and such a box is not tile-rounded. Retail's
wrap rule for a long title is not measured.

Measured with `tools/parity/probes/dialog-heights.j`. A shown dialog pauses single player and stops its timers,
so each dialog's first row carries hotkey A, and `tools/parity/probes/dialog-heights-driver.py` takes a frame,
then presses A:

```sh
D=$(python3 -c "import sys; sys.path.insert(0,'tools'); import oww; print(oww.data_dir())")
build/bin/maptool -newmap -data "$D/War3.mpq" -data "$D/War3x.mpq" -data "$D/War3xLocal.mpq" -save flat.w3x
build/bin/maptool -script flat.w3x -data "$D/War3.mpq" -data "$D/War3x.mpq" -j tools/parity/probes/dialog-heights.j -save dialog.w3x
STEP_SHOTS=shots STEP_COUNT=17 python3 tools/oww.py retail dialog.w3x --result dialog-heights.txt \
    --clicks dialog-clicks.txt --fullscreen --size 1024x576 --driver "python3 tools/parity/probes/dialog-heights-driver.py"
```

Tests: `wc3_dialog_heights.*` (the 17 measurements and the written frames), `wc3_dialog.title_lines_*`.

The title is measured by the client, the only side with font metrics:

| Frame | Authored by the game | The client adds |
|---|---|---|
| Title (`FT_TEXT`) | one-line box: font size tall, the dialog width less the title's 0.03 top inset on each side (0.228), centred | one line advance per further line: each `\|n` or `\n`, and each wrap at the box width; colour codes (`\|cAARRGGBB`, `\|r`) take no width |
| Dialog (`FT_DIALOG`) | its tile-rounded height counting the title's `\|n` lines, `frame.value` = 0.03 bottom space | grows to its top-anchored content (title and rows) plus that space, centred where it was, which only a wrapped title needs; the backdrop follows its corners |

Both frames carry `UIFLAG_SIZE_TO_CONTENT` (see
[client-measured sizes](../../architecture/ui-payloads.md#client-measured-structural-widths)).
A title without wraps keeps exactly the geometry the game authored.

### Script text is shown as written

The title and button texts are the script's strings, never looked up as `GlobalStrings.fdf` keys. Hero Line Wars 9.3
adds the buttons "EASY", "NORMAL", "HARD" and "INSANE", which are all keys there ("Easy", ...), and 1.29.2 draws them in
capitals; a probe map (BootyBay with `DialogSetMessage "NORMAL"` and `DialogAddButton "EASY"`) showed both as written.
`UI_JassDialogShow` therefore points the frames at the dialog's own text (`UI_SetTextPointer`); `UI_SetText` would
look its text up. Leaderboard titles follow the same rule ([leaderboards](leaderboards.md#hud)). Test:
`wc3_script_text_literal.*`.

### Button text alignment (retail 1.29.2)

Verified against a 1920x1080 retail 1.29.2 capture of 1-, 2-, and 3-line
`ScriptDialogButton` labels (`EscMenuButtonTextTemplate`, `FrameFont` 0.013,
`FontJustificationH JUSTIFYCENTER`, `FontJustificationV JUSTIFYMIDDLE`,
`FontJustificationOffset 0.0 -0.002`):

- **Per-line horizontal alignment:** `renderer/r_font.c` aligns each line of
  `FONT_JUSTIFYCENTER` and `FONT_JUSTIFYRIGHT` text independently within the
  frame rect (`measure_line_width` / `line_start_x`) instead of left-aligning
  shorter lines to the widest line's edge.
- **Authored line advance:** `MakeLabel` (`games/warcraft-3/game/hud/hud.c`)
  sends `FrameFont.Size` in `uiLabel_t.lineheight` when `Font.LineHeight` is
  not explicitly set, matching glue `menu_render.c`'s `UI_FontLineScale` and
  retail's 23 px step at 1080p for a 0.013 font (instead of `1.33x` the
  TrueType line box, ~38 px, which pushed line 1 over the top border).
- **Vertical middle centering:** `get_position` (`renderer/r_font.c`) centers
  the actual painted glyph span `(N - 1) * lineAdvance + R_GetFontHeight(font)`
  under `FONT_JUSTIFYMIDDLE` and does not clamp overflowing multi-line buttons
  to `rect.y`, so 3-line buttons spill symmetrically across top and bottom
  borders as in retail.
- **FDF Y-up justification offset:** `SCR_LayoutDrawString` (`client/cl_scrn.c`)
  and `UI_DrawTextAligned` (`games/warcraft-3/menu/menu_render.c`) negate
  `FontJustificationOffset.y` into Y-down screen coordinates so negative FDF
  offsets such as `-0.002` nudge button text downward as authored.

Previously the game guessed the line count from `'\n'` and a character
count, and the frame writer gave any text without a `'\n'` a one-line box, so a
`|n` title (the `|n` escape is how WC3 text breaks lines; the renderer draws it)
had its second line drawn over the first button. `hud.c`'s
`UI_IsSingleLineText` now counts `|n`/`|N` too.

TODO: retail's rule for a long title without `|n` is unverified: no retail
capture of one exists yet. The title wraps at the 0.228 box; if retail lets
the line run past the dialog's edges instead, drop the width in
`DialogTitleBox`.

Check: `tests/test_net.c` `net.window_dialog_grows_with_its_measured_title_lines`
(client layout), `wc3_dialog.title_lines_are_measured_by_the_client_from_a_one_line_box`
(authored contract, ROC and TFT), and a map shot of a `|n` dialog:

```sh
build/bin/openwarcraft3.exe -data "D:/Warcraft III (Legacy)" -tft +set cl_camera_edge_scroll 0 \
  +map "Maps/<map with a |n dialog>.w3x" +vid_hidden 1 +set ui_window_debug 1 +screenshot 700 +com_frame_limit 720
```

For ROC, pass `-roc` and a `.w3m` (a melee map from the install's `Maps`
folder, its `war3map.j` given a timer that shows the dialog, packed with
`mpqtool -mpq <map> create` and `pack`). `ui_window_debug 1` logs each window
frame's rect (`control=text ... rect=`).

## Events and save/load

The event registration records a dialog ID and optional button ID. A click
queues the matching `EVENT_DIALOG_CLICK` and/or `EVENT_DIALOG_BUTTON_CLICK`
registration through the normal `GAMEEVENT` pipeline. `JASSCONTEXT` stores
both IDs and the clicking player's `playerState`, including across coroutine
suspension. The response survives game saves via the level event serializer,
JASS snapshots, and stable dialog/button handle indexes. The game save version
is **67**, and the JASS snapshot version is **7**; earlier layouts are rejected.

A choice is one-shot per `DialogDisplay` call. Re-display is allowed and does not
recreate the JASS handles. A new dialog shown to the same player replaces the
previous active choice and clears its authoritative visible bit.

**Quit buttons and hotkeys measured in 1.29.2.** On a single-player Lost Temple probe, a three-second timer called
`RemovePlayer(Player(0), PLAYER_GAME_RESULT_DEFEAT)` and `MeleeDefeatDialogBJ(Player(0), false)`.
Clicking Quit Game opened Overview with Save Replay and OK. OK returned to the main menu for this direct map
launch. A second probe displaying a single `DialogAddQuitButton(d, false, "Leave", 0)` went straight to the
menu. Run each with `python3 tools/oww.py retail probe.w3m --fullscreen --size 800x600 --driver …` and click
the only button at (402, 258). Two follow-up probes on flat TFT 1.29.2 maps (`800×600`, 2026-12-18) verified:

* `GetLocalizedHotkey` reads `UI\MiscUI.txt`'s `[Hotkeys]` section (`GAMEOVER_QUIT_GAME` = 81 `'Q'`,
  `GAMEOVER_OK` = 79 `'O'`, `GAMEOVER_CONTINUE_GAME` = 67 `'C'`, `GAMEOVER_CONTINUE_OBSERVING` = 79 `'O'`,
  `GAMEOVER_RESTART` = 82 `'R'`, `GAMEOVER_LOAD` = 76 `'L'`, `GAMEOVER_REDUCE_DIFFICULTY` = 68 `'D'`,
  `GAMEOVER_QUIT_MISSION` = 81 `'Q'`; keys outside `[Hotkeys]` such as `GAMEOVER_DEFEAT_MSG`, `KEY_QUIT`,
  or literal color-coded strings return 0).
* Pressing a dialog button's hotkey activates it directly (`Q` on `DialogAddQuitButton(..., true, ...)`
  opened Overview; `X` on `DialogAddQuitButton(..., false, ..., 'X')` returned directly to the main menu).
* Two-machine `tools/oww.py retail --lan` measurement of LAN quit screens remains blocked where unprivileged
  user namespaces (`unshare` writing `/proc/self/uid_map`) are denied by the kernel.

Blizzard.j registers the melee quit buttons (`MeleeDefeatDialogBJ`, `MeleeVictoryDialogBJ`, `GameOverDialogBJ`)
with empty triggers, so the game acts on accepted quit-button clicks itself. `G_JassDialogClick` saves both
flags before paused callbacks can recycle the button slot, then calls `G_RequestPlayerQuit` (`session/g_player_quit.c`).
In single player and when the local host is the only connected client remaining, `G_RequestPlayerQuit` delegates
to `G_RequestEndGame`. In an active multiplayer match with other connected players, `doScoreScreen == true`
presents a per-player frozen score screen only to the quitting player while others keep playing, finishes and
offers the replay once every connected client has entered scores, and on OK drops only a remote guest via
`gi.LeaveClient` (marking its rejoin slot gone and firing `PLAYER_CONNECTION_GONE`, with clean menu return on
blackout disconnect) or ends the local host session; `doScoreScreen == false` skips scores and drops only the
quitting guest (or returns the host to the menu). `UI_JassDialogShow` binds each button's `hotkey` to
`Control.ShortcutKey` so the generic `svc_window` hotkey dispatcher activates dialog choices from the keyboard.
Tests live in `t_dialog_quit.c` and `test_server_client_local_leave.c`.

## Deliberate remaining compatibility work

* Two-machine retail 1.29.2 LAN quit verification (leave notices, replay availability, and host-quit behavior
  in a 3-player LAN match) remains to be measured on a host allowing unprivileged user namespaces.
* UI emits at most 12 buttons in a window; omitted choices are reported to
  stderr. Unusually large custom-map dialogs need scrolling/pagination and
  retail scaling research.
* ScriptDialog and ScriptDialogButton use generated bindings to stock FDF.
  The retail FDF has no variable-height choice rows, so row anchors and dialog
  height are generated from the runtime button count (see [Layout](#layout)).
  Exact retail dialog layout still needs a retail capture at 640×480 and
  widescreen resolutions; the wrap width of a long title is unverified.
* Save restores dialog identities and visibility. `ClientBegin` on the
  post-load reconnect republishes the active choice once; manual
  save/reconnect testing is still required.
* Nested simultaneous dialogs, priority and per-button hotkey collision rules
  need further retail verification.

The NightElfX06 fork requires both the global dialog event and specific-button
event pathways. It must not use a map-specific event or client UI hook.

### Regression tests

`wc3_dialog.*` covers creation, distinct handles, clear/destroy lifecycle,
JASS native calls, a choice event, correct `GetClickedButton` /
`GetClickedDialog` / `GetTriggerPlayer` context, registration selection, and
duplicate click rejection. It also verifies player-number identity when a
client slot differs from its Warcraft player number, verifies clear hides the
matching client's window, and checks that repeated serialization reclaims
temporary FDF frames. Further cases cover slot reuse across 100 clear/destroy
rounds, stale-ID rejection after reuse, malformed or foreign `jassdialog`
commands, clicked-dialog context across a save taken while the action sleeps,
and a single republish after load. The disabled-label
serialization path and save-version rejection have focused regressions.
`make test` passed with 46,715 assertions after the audit fixes. Retail visual
alignment and campaign integration still require user-side game verification.

## Defeat difficulty reduction

`CustomDefeatReduceDifficultyBJ` is the authoritative stock JASS action in a
script-authored defeat choice dialog: Hard -> Normal, Normal -> Easy, no change
to default, unpause, and restart. The generic ScriptDialog implementation
continues to dispatch the authored action (including when the simulation is
paused) rather than copying it into the UI. For maps without a working authored
dialog, the native GameResultDialog fallback clones the stock Restart button
style to expose the localized `GAMEOVER_REDUCE_DIFFICULTY` action. Its command
checks single-player defeat and uses the existing deferred restart transition;
the action is hidden on Easy and Insane. See [Difficulty](game-difficulty.md).

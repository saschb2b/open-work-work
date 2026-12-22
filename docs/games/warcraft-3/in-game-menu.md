# Warcraft III In-Game Menu

## Contract

The in-game Menu is a Warcraft FDF overlay, not a front-end screen transition. The upper HUD
`UpperButtonBarMenuButton` and default F10 binding both send the server command `menu`. The game module serializes Blizzard's
`EscMenuMainPanel` plus its separately authored `EscMenuBackdrop` as one singleton `svc_window` with
`UI_WINDOW_MODAL | UI_WINDOW_UNIQUE`.

The current reachable flow is:

```text
Menu/F10 -> MainPanel
  Save Game    -> EscMenuSaveGamePanel / editable name -> menu_save_named <name>
  Load Game    -> EscMenuSaveGamePanel / selectable save list -> menu_load_named <name>
  Help         -> HelpPanel / UI\HelpStrings.txt -> OK: MainPanel
  Tips         -> TipsPanel / UI\TipStrings.txt Tip<N> -> Back, Next: menu_tips -1, 1; OK: MainPanel
  Pause/Return -> close menu / resume
  End Game     -> EndGamePanel
    Restart    -> reload current mission
    Previous   -> MainPanel
    Quit       -> campaign mission: campaign selector; otherwise front-end main menu
    Exit       -> ConfirmQuitPanel
      Cancel   -> EndGamePanel
      Confirm  -> exit application
```

Save and Load are enabled in single-player when Blizzard's authored `EscMenuSaveGamePanel` is available. The Save panel accepts a
name in `SaveGameFileEditBox`; the Load panel enumerates `.sav` files from the writable save directory and enables Load when at least
one file has a readable Open Work Work map header. The legacy `quick.sav` row is displayed as `Quick Save`. Options opens the
list of six pages ([how they are built](../../options-pages.md#in-a-game)), whose controls edit client cvars through
[server-authored cvar controls](../../architecture/client-windows.md#server-authored-cvar-controls); OK accepts, while Cancel
and Escape restore the values from before the page was opened. Help and Tips are enabled, as in 1.29.2
([Help and Tips](#help-and-tips)). Open Work Work enables the authored `RestartButton` for single-player missions, labels it `Restart Mission`, and
routes it through the existing deferred current-map reload used by `RestartGame`; multiplayer keeps the button visible but disabled.
Current Warsmash disables `PauseButton`. In single player Open Work Work hides it, the open menu already pausing, and
keeps `ReturnButton` as the menu's single resume action. In a multiplayer game it is 1.29.2's Pause Game, Resume Game
while a pause holds ([multiplayer pause](pause-and-modal-ui.md#multiplayer-pause)).

## Open Work Work Data Flow

```text
games/warcraft-3/share/config.cfg
  F10 -> cmd menu

hud/hud_console.c
  UpperButtonBarMenuButton -> menu

G_ClientCommand
  menu              -> UI_ShowMainMenu
  menu_endgame      -> UI_ShowGameMenuEndGame
  menu_restart      -> G_RequestRestartGame(false), single-player only
  menu_quit_game    -> G_RequestQuitGame -> campaign selector for campaign maps, otherwise main menu
  menu_confirm_exit -> UI_ShowGameMenuConfirmExit
  menu_help         -> UI_ShowGameMenuHelp
  menu_tips [step]  -> UI_ShowGameMenuTips, `step` tips on from the client's last (Back -1, Next 1)
  menu_save_game    -> UI_ShowGameMenuSave
  menu_load_game    -> UI_ShowGameMenuLoad
  menu_save_named <name> -> WriteGame(<save-dir>/<name>.sav)
  menu_load_named <name> -> G_RequestLoadGameNamed -> deferred MenuAction("load", name)
  menu_save_quick        -> compatibility wrapper for `Quick Save` / `quick`
  menu_load_quick        -> existing quick-load/front-end compatibility path
  (every page: Return to Game disabled + NO_ESCAPE while a single-player client is removed with a result)

hud/hud_menu.c
  EscMenuMainPanelGame_Load()
  EscMenuSaveGamePanel_Load()
  -> bind EscMenuMainPanel + EscMenuBackdrop + child panels
  -> select visible panel
  -> size controller and backdrop to active panel
  -> svc_window(BZ_WC3_WINDOW_MENU, MODAL|UNIQUE)

client/cl_window.c
  first modal window                 -> pause 1
  transient EDITBOX                  -> client-owned text/cursor state
  transient LISTBOX                  -> client-owned selected row/scroll state
  `{ControlName}` onclick placeholder -> escaped current control value
  ordinary onclick                   -> server command
  close_window[_notify]              -> close local window
  disconnect_game                    -> generic deferred main-menu transition (not used by WC3 Quit Mission)
  quit_application                   -> queue normal `quit` command
  last modal closes/disconnects      -> modal ownership released
```

Submenu changes replace the existing unique menu window. `CL_WindowOpen()` therefore preserves local window identity and the client
still sees a modal in the list, so moving MainPanel -> EndGamePanel -> ConfirmQuitPanel does not pulse pause ownership off and on.

## Layout

`EscMenuMainPanel.fdf` declares `EscMenuBackdrop` separately from `EscMenuMainPanel`. Open Work Work reparents the backdrop under the
controller and the authored panel subtrees beneath the backdrop so decoration is serialized/drawn before controls. Each panel change
copies the active panel's assigned width and height to both the controller and backdrop, matching Warsmash's
`updateEscMenuCurrentPanel()` sizing rule. The latest Open Work Work implementation centers the bounded controller/backdrop; this rebase
preserves that existing policy rather than restoring the older direct TOP/-0.05 anchor experiment.

The client resolves the symbolic `DecorateFileNames` and Esc-menu skin keys through its local `war3skins.txt` after the server sends
the generic image configstrings. The FDF template cache is global, so the server must preserve those symbolic keys rather than
materializing a recipient's race-specific image index. Keep menu serialization between `UI_SetCurrentClient(client)` and
`UI_SetCurrentClient(NULL)` for per-recipient state, but do not resolve menu artwork on the server.

## Pause And Modal Input

The menu uses the generic client-window modal lifecycle documented in [Pause And Modal UI](pause-and-modal-ui.md). Opening the first
client modal sends `pause 1`; closing the final modal sends `pause 0`. Warcraft game code maps that client modal owner to an
authoritative simulation pause only for the supported single-client policy, while server/network transport continues.

Do not stop `SV_Frame` wholesale. While the menu is open, modal input blocks world selection/orders, control groups, minimap input,
and manual camera movement; transport remains live so submenu and close commands can still arrive and the client cannot time out.

## Client-Owned Menu Actions

`UI_WINDOW_CLOSE_ACTION`, `UI_WINDOW_CLOSE_NOTIFY_ACTION`, `UI_WINDOW_CLOSE_COMMAND_PREFIX`, `UI_WINDOW_DISCONNECT_ACTION`, and
`UI_WINDOW_QUIT_ACTION` are interpreted locally by `client/cl_window.c`. Restart uses `close_window_command menu_restart`, so the
client forwards the server-owned restart request and immediately releases the menu's modal/pause ownership while the deferred map
reload is pending. Quit uses the same close-and-forward pattern with `menu_quit_game`: Warcraft game code still owns whether the
outgoing world is a campaign mission, and `G_RequestQuitGame()` selects `menu_single_player_campaign` for classic or Frozen Throne
campaign map paths and `menu_game_ended` for any other game. A single-player game's Quit Mission shows the score
screen first, as 1.29.2's does for a custom game too (#844). `menu_game_ended` goes back to the screen the game was
made on, which only the menu knows: `M_Shutdown` remembers the lobby as the map load suspends the menu (a custom
game's Start, which clears its lobby first, remembers it there), and the command returns once to Custom Game, the LAN
screen or an Internet room's list, else the main menu (`menu_after_game.*`). The generic `disconnect_game` client action remains a
main-menu-only session boundary and must not be used for WC3 Quit Mission because it has no campaign context. Neither path may call
`CL_Disconnect()` and immediately show the menu while the campaign server/game module is still alive, because game teardown owns
FDF/template state that the front-end must rebuild afterward.

Campaign Quit Mission resolves its race-specific menu command only after the frontend has rebuilt the single-player screen. In
particular, `menu_single_player_campaign_night_elf` must use `UI_RequestScreen()` with a configure callback that selects the
`NightElf` key after `SinglePlayerMenu_Init()` loads `CampaignStrings.txt`; calling `SinglePlayerMenu_LaunchCampaign()` directly
can run while no frontend screen is active and its campaign table is empty. The resulting `UI: unknown campaign 'NightElf'` leaves
the player on a blank screen. That direct route also skips `SinglePlayerMenu_ShowCampaign()`, which normally builds the visible
campaign list. When Back returns from the mission selector, it must refresh progress and rebuild the list from the campaign table
already loaded by `SinglePlayerMenu_Init()`; it should not parse `CampaignStrings.txt` again. The regression
`menu_fdf.campaign_return_shortcut_loads_campaign_data_after_gameplay` covers both transitions and asserts the strings file is read
once.

Use ordinary `onclick` strings for server-owned state transitions such as `menu_endgame` and `menu_confirm_exit`. Save/Load commit
buttons use `close_window_command ...` plus control placeholders such as `{SaveGameFileEditBox}` and the resolved inner save-list
control. The client expands those from its local edit/list state, escapes quotes/backslashes, forwards the command, and then closes
the menu. `modal_flags` and
`quest_dialog_open` are runtime-only save fields, so a save requested while the modal still owns pause cannot restore that ownership
without a live client window.

## Save/Load Scope

The in-game panel now supports persistent named saves. `FS_ListSaves()` enumerates `.sav` basenames from the same directory used by
`FS_SavePath()`, sorts them newest-first with a case-insensitive tie-break, and the game module filters out entries whose save header no longer resolves to a map.
The Save/Load presentation uses Blizzard's authored `EscMenuSaveGamePanel` and its `FileListFrame` placeholder; gameplay code does not
reparent, resize, or otherwise patch that FDF layout. Retail code creates the chooser control in this placeholder, so Open Work Work loads
the authored `MapListBox` backdrop and scrollbar and adds a native `FT_LISTBOX` state child. The transient `uiListBox_t` transport keeps rows selectable and
scrollable. Rows use `display\thidden-value`; the renderer shows only the display text while the selected hidden basename is
submitted. The list renderer uses the same whole-row count as scrolling/hit-testing (`floor(innerHeight / itemHeight)`) and clips each
row to its own rectangle, so a partial extra row or glyph overhang cannot escape the chooser. Selecting a row copies that basename
into the Save edit box so it can be overwritten or amended. `quick` is shown as `Quick Save`.

`SaveGameFileEditBox` is serialized from its authored panel as `uiEditBox_t` with its FDF name and max length. Each
new Save dialog opens with a filesystem-safe local timestamp such as `2026-09-07 01-42-30`; the player may freely edit that default
before committing. The transient-window client owns editing while
the modal lives; text is not round-tripped to the server on every keypress. The Save command submits the final value once. Menu save
names are trimmed, may optionally end in `.sav`, are limited to `CMDARG_LEN - 1`, and reject control characters plus
`\ / : * ? " < > |`. `Quick Save` normalizes to the existing `quick` basename. Saving the same name currently replaces that file
directly; the authored overwrite-confirm panel remains disabled. Delete removes the selected row and refreshes the Save panel without
closing the modal.

Named loads use `G_RequestLoadGameNamed()` -> `MenuAction("load", name)`. This keeps the same Quake-II-style session boundary as the
console `load` command: the selected save is captured while the window callback is active, then `SV_GetSaveMap` / `SV_LoadGame` run
from the following client frame after the callback has returned.

## Known Gaps

- The overwrite-confirm panel remains disabled. Saving an existing name overwrites it immediately.
- Restart Mission is enabled only in single-player and reloads the current `map` cvar through `G_RequestRestartGame(false)`.
- The single-player menu shows no Pause button: Return to Game resumes. The multiplayer menu's Pause Game and Resume
  Game follow 1.29.2 ([multiplayer pause](pause-and-modal-ui.md#multiplayer-pause)).
- F10 opens the menu through the established Open Work Work binding. Current Warsmash Java itself wires the upper menu button but not its
  keyboard F10 route.

Save Game and [Save Replay](../../architecture/replays.md#save-replay) share `UI_MakeFileList` (#952).
Copy the cloned MapListBoxBackdrop's `Backdrop` into the native list. Its separate `Texture` holds neither
the fill nor the edge. The edit's ControlBackdrop already travels in `uiEditBox_t.background`. The client
draws it white because the frame colour carries the selection highlight, which defaults to transparent.
Both panels write their edit before the list, so a resolved `editTarget` starts with selection −1.
Load Game hides SaveOnly and retains row zero for a nonempty list.

## Validation

Do not validate this from the front-end menu: `svc_window` requires an active game connection. On a campaign map, verify:

1. Mouse Menu and F10 both open MainPanel.
2. The first modal acquires pause only after the client receives the window; transport and UI remain responsive.
3. Save Game opens the authored Save dialog with the filename prefilled from local date/time, allows that value to be edited, and Save writes `<name>.sav` before closing the modal. `Quick Save` still targets `quick.sav`.
4. Save and Load both show readable saves in the authored scrolling list; row selection/scrolling stays local, and Load rebuilds from the selected save through the
   deferred named-load session action. A corrupt/unreadable save is not offered.
5. Cancel from Save/Load replaces the same unique window with MainPanel without releasing/reacquiring modal pause.
6. Pause and Return close the window and release the modal pause owner.
7. End Game opens EndGamePanel; in single-player, Restart Mission closes the menu and reloads the current mission; in multiplayer it remains disabled.
8. Quit Game leaves the world through the deferred session boundary and returns to a freshly rebuilt main menu with valid FDF bindings.
9. Previous returns to MainPanel without closing/reopening the modal lifecycle.
10. Quit leaves a campaign map and opens that race's campaign mission selector; the Night Elf return path must initialize campaign
    strings before selecting `NightElf`. Non-campaign games return to the Warcraft front-end.
11. Exit opens ConfirmQuitPanel; Cancel returns to EndGamePanel.
12. Confirm exits the application.
13. Leaving the menu open beyond the client timeout interval does not disconnect or advance paused simulation.

### Load availability

The ESC-panel **Load Game** entry is enabled in every single-player game, with or without a save: 1.29.2 enabled it in
a Wine prefix with no `Save` folder at all and opened an empty list whose Load was disabled and Cancel enabled (probe
ht1, 2026-12-13, #929). It used to be enabled only when the save directory held a safe `.sav` basename. The Load panel
still enables its inner **Load** only for a save whose header names a readable map. A multiplayer game keeps Load Game
disabled ([multiplayer save and load](multiplayer-save-load.md)).

### Help and Tips

Measured in 1.29.2 on 2026-12-13 (probes ht1 to ht3, a single-player map at 800x600, `tools/oww.py retail`):

| Page | 1.29.2 | Ours |
|---|---|---|
| Help | `HelpPanel`, title "Help"; `HelpTextArea` shows `UI\HelpStrings.txt` whole, colour codes and CRLF breaks as written ("MENU COMMANDS", F9 to F12, Alt-F4), scrolling; OK back to the main panel | the same (`UI_ShowGameMenuHelp`) |
| Tips | `TipsPanel`, title "Warcraft III Tips"; `TipsTextArea` shows `[General] Tip<N>` of `UI\TipStrings.txt` without its quotes, opening on Tip1 | the same (`UI_ShowGameMenuTips`) |
| Back, Next | step one tip; Back on Tip1 shows Tip60 (`TipCount`), Next on Tip60 Tip1 | `menu_tips -1`, `menu_tips 1`, wrapping at `TipCount` |
| Reopened Tips | shows the tip last seen, for the rest of the session | `hud.menu_tip[client]`, runtime only, cleared with the HUD |
| Escape | back to the main panel | the same ([Escape](#escape)) |

Both files are in `War3Local.mpq` and `War3xLocal.mpq` (and `War3x.mpq`) alike: 3791 and 12006 bytes in 1.29.2, the
longest tip 450 bytes. The text area is read with `UI_AddText`, not `UI_SetText`, which would cut it at 1024 bytes and
look it up in the string table.

Both text areas inherit `EscMenuTextAreaTemplate`, the only TEXTAREA template that names a `ControlBackdrop` and no
`FrameFont` (its `FrameFont` line is commented out in the FDF). The layout's `uiTextArea_t` carries that backdrop
(`background`, protocol v58) and `SCR_LayoutDrawTextArea` draws it under the text; a TEXTAREA without a font gets
MasterFont at `HUD_TEXTAREA_FONT` (0.013), which sets 1.29.2's Tip1 in the same six lines (about 5.9 px a character at
800x600; 0.011 set 5.1 px).

A TEXTAREA's lines sit `TextAreaLineHeight` + `TextAreaLineGap` apart: `uiTextArea_t.lineheight` (protocol v59, #965),
which `SCR_LayoutDrawTextArea` and the scroll range both use. Measured in 1.29.2 at 800x600 (probes ht1/ht2 for Help
and Tips, lh3 for the Log; the lh3 shot is of a 1024x768 screen, 14.7 px there):

| Text area | `TextAreaLineHeight` + gap | 1.29.2 | Before v59 |
|---|---|---|---|
| Help, Tips (`EscMenuTextAreaTemplate`) | 0.015 | 15 px; Tip1 fits without a scrollbar, Help shows down to "Alt-F4" | 21 px |
| Message Log (`LogArea`) | 0.01 + 0.0015 | 11.5 px | the font's own advance |

Without `TextAreaLineHeight` the field is 0 and the renderer's own advance for the font applies. The Log keeps
the six `DisplayTextToPlayer` lines from a one-second timer (1.29.2 probe lh3). The same six lines during map
initialization (lh2) and cheat confirmations (lh1) only appear on screen. For single player, `UI_ShowText` skips
the history write while `G_RunningMapMain()` is true. The probes do not establish an elapsed-time cutoff.

Tests: `t_menu_help_tips.c` (Help and Tips enabled, Help's text, Tips wrapping both ways and kept, Load Game with no
save), `test_client_textarea_backdrop.c` (a TEXTAREA's backdrop under its text, none without one),
`t_textarea_line_height.c` (the payload's line height plus gap) and `test_client_textarea_line_height.c` (drawn and
measured that far apart).

### Escape

Measured in 1.29.2 on 2026-12-13 (probe ht4, a single-player map at 800x600): Escape on Help, Tips, Options, Save Game,
Load Game and End Game Options goes back to the main Game Menu panel, and a second Escape closes the menu. Ours closed
the whole menu from every page (#966).

Each page's window now carries `UI_WINDOW_ESCAPE_BACK`; the client then sends `window_escape <id>` instead of closing
it ([client windows](../../architecture/client-windows.md)). `MenuSetBack` keeps, per client in `hud.menu_back`, the
command of the page's own back button, and `UI_GameMenuEscape` runs it:

| Page | Escape runs | Measured |
|---|---|---|
| Main panel | nothing: no flag, the client closes the menu | yes |
| Help, Tips | OK: `menu` | yes |
| End Game Options | Previous Menu: `menu` | yes |
| Save Game, Load Game | Cancel: `menu` | yes |
| Options categories | Previous Menu: `menu` | yes |
| Gameplay, Video, Sound | Cancel: `wc3_menu_options`, after the client cancelled its cvar transaction | yes |
| Interface, Multiplayer, Image Quality | the same | 1.29.2 has no such page |
| HDR Calibration | Cancel: `wc3_menu_options_video`, after the client took back this page's changes | 1.29.2 has no such page |
| Confirm Quit | Cancel: `menu_endgame` | yes |

While a pop-up's list is open, Escape closes only the list and its setting stays, in a game and in the main menu
(measured on 2026-12-22 on 1.29.2's Particles). Ours left the page. Tests:
`net.window_command_popup_escape_closes_the_rows_first`, `menu_options_cancel.*`.

F10 does the same on every page and closes the main panel
([what an open window changes](pause-and-modal-ui.md#what-an-open-window-changes)). OK and Cancel on an Options page
also go back to the Options list in 1.29.2, not to the main panel as ours did. Both end the client's
[edit transaction](../../architecture/client-windows.md#server-authored-cvar-controls), so each page's own button
begins one (`UI_WireGameMenuOptions`). Measured on 2026-12-19 with `input-menu-options.txt` (#2957).

A single-player client removed with a result keeps `UI_WINDOW_NO_ESCAPE`, which wins: Escape does nothing there.
Tests: `t_menu_escape_back.c` (each page's flag and where its Escape goes) and `client_windows.escape_back_*` in
`client/cl_window.c` (the forwarded command, the window kept open).

### Save/Load chooser layout

Named Save/Load uses the shared Esc-menu backdrop and the geometry, controls, and hierarchy from Blizzard's FDF files. An authored
`MapListBox` fills `FileListFrame`; its native state child retains client-local row and scroll state. Only complete authored-height
rows are drawn inside the chooser viewport. Save starts with an editable `YYYY-MM-DD_HH-MM-SS` name.

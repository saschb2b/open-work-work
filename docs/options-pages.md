# How the Options pages are built

The main menu's Options screen and the in-game Options dialog (Esc, Options) are made from the same two tables. This page
is about the code. The rules for what goes where are in the design system:
[Options pages](design/patterns/options-pages.md), with the [table of every setting](design/patterns/options-pages.md#every-setting),
and [adding a setting](design/patterns/adding-a-setting.md). What each setting does is in
[Gameplay, Interface and Sound](gameplay-and-sound-options.md) and
[Video and Image Quality](video-and-graphics-options.md).

| File under `games/warcraft-3/` | Holds |
|---|---|
| `common/options_controls.h` | `options_controls[]`: each setting's cvar, control, starting value, words and choices |
| `common/options_pages.h` | `options_pages[]`: each page's title, button and lines, and the builder both screens use |
| `menu/screens/options_pages.c` | the main menu's frames and distances, and its six buttons |
| `menu/screens/options_controls.c` | the main menu's controls and their cvars, and what Cancel puts back |
| `menu/screens/options_menu.c` | which page is up, the commands, Game Port and Display |
| `game/hud/hud_menu_options.c` | the in-game frames and distances, the list and the controls' actions |
| `game/hud/hud_menu_gameplay.c`, `hud_menu_speed.c` | the in-game Gameplay page: retail's own frames, Game Speed |
| `game/hud/hud_menu_hdr.inc` | the in-game HDR Calibration page |

## The builder

Retail has three pages. The other three, and nearly every line on all but Gameplay, are copies of its frames.
`OptionsPage_Build` goes through a page's lines and makes each one from the screen's art (`optionsArt_t`), which
`OptionsMenu_Art` and `EscArt` fill from that screen's FDF:

| Line | Copied from (main menu; in game) | Named |
|---|---|---|
| title | `GameplayOptionsTitle`; `GameplayTitleText` | `<page>Title` |
| heading, and a row's label | `MouseScrollLabel`; `GameSpeedLabel` | `<page>Line<i>`, `<cvar>Label` |
| note | `MouseScrollSlowLabel` | `<page>Line<i>` |
| checkbox and its words | `TooltipsCheckBox`, `TooltipsLabel` | `<cvar>CheckBox`, `<cvar>Label` |
| pop-up | `ModelDetailBackdrop`; `EscOptionsParticlesMenu` | `<cvar>Menu` |
| slider | `SoundVolumeSlider`; `GammaSlider` | `<cvar>Slider` |
| pair of pictures beside a checkbox (`OPTF_SAMPLE`) | none, an `FT_MODEL` frame | `<cvar>Classic`, `<cvar>Reforged` |

Each copy has a name of its own, since `UI_FindFrame` and `UI_FindChildFrame` answer with the first frame of a name. A
pop-up finds its list by name, so the list is renamed with it. `OptionsPage_Control(panel, control)` finds a setting's
control again.

No place is written in C. The column starts where retail has Resolution's pop-up in the main menu, and ends where retail
has its read-only values in the dialog. A gap is the one between two of retail's rows of the same kinds (`art.gap`). A
row is measured from its middle (`OptionsPage_Hang`), so a label of two lines leaves the rows in step.

`OptionsPage_Clear` hides what retail's Video and Sound panels hold besides the frames to keep
([why those rows are gone](video-and-graphics-options.md#removed-retail-rows)).

Data that lacks one of the frames says which on stderr. The main menu then keeps retail's three pages.

## In the main menu

The pages are made once per load of `OptionsMenu.fdf` (`OptionsMenu_BuildPages`, called at each visit).

| Command | Does |
|---|---|
| `menu_options`, `menu_options_gameplay` | opens Gameplay |
| `menu_options_interface`, `_multiplayer`, `_video`, `_quality`, `_sound` | opens that page. `menu_video` is Video too |
| `menu_options_hotkeys` | opens [Hotkeys](games/warcraft-3/hotkey-editor.md), from its button on Gameplay |
| `menu_options_reforged` | opens [Reforged Graphics](video-and-graphics-options.md#reforged-graphics), from its button on Image Quality |
| `menu_options_reforged_cancel` | its Cancel: puts back what was changed on it and leads back to Image Quality |
| `menu_options_apply` | OK: applies the port and the window, writes `config.cfg` and leaves |
| `menu_options_cancel` | Cancel and Escape: puts every setting back and leaves |

All of the first three rows are `M_ShowOptionsMenu`, which reads the page off the command's last word. The page's number
is its glue page as well, so a change of page has its own slide.

A checkbox and a slider have no command. The screen looks at them every frame it is up (`OptionsMenu_RefreshControls`)
and writes the cvar of the one that moved. A pop-up's list has the command `seta <cvar> %u`. Only Output Device, Muted
Players and Display have commands of their own (`menu_sound_device`, `menu_unmute`, `menu_video_mode`), because they set
a name, take one out of a list or set three cvars. Muted Players is listed anew when its cvar changed.

`OptionsMenu_KeepSettings` notes what every setting holds as the screen opens. Cancel and Escape write it back. Hotkeys
turns Custom Keyboard Shortcuts on with the file it writes, so it corrects that note (`OptionsMenu_SetKept`), and Cancel
leaves it on.

Android has no windows: Video starts with its own rows in Display's place.

### The taller right box

The box around the page buttons is `UI\Glues\SpriteLayers\TopRightPanel.mdx`, posed per screen, not an FDF frame. Its
`Options Stand` box holds three buttons (it ends at y 299 of 600 in a front orthographic render). `MainMenu Stand`
and `SinglePlayer Stand` go from y 101 to 419, room for five. `MultiplayerPreGameChat Stand` goes from y 28 to 424, room
for six, above the same OK and Cancel box. `Options Birth` is a slide-in, not a resize, so it has no taller frame. The
Options screen therefore asks for the right tab `UI_GLUE_OPTIONS_TALL`, which `glue_panels` maps to the
MultiplayerPreGameChat family (Stand, Birth, Death) with `motion_chatnav`'s travel. The retail column begins too low for
six buttons above OK, so `OptionsMenu_BuildTabs` begins it one button higher, as this box does: Interface takes
Gameplay's place and Gameplay hangs above it. The six buttons fill it. A seventh page needs a different way in, not
another button.

```sh
build/bin/mdxtool -mpq "$WC3DATA/War3x.mpq" -model 'UI\Glues\SpriteLayers\TopRightPanel.mdx' --info | grep SEQS -A64
build/bin/mdxtool -mpq "$WC3DATA/War3x.mpq" -model 'UI\Glues\SpriteLayers\TopRightPanel.mdx' --front-ortho \
  --anim "MultiplayerPreGameChat Stand" --once -o pose.png
```

## In a game

The game writes the dialog and sends it with `svc_window`. It never sets a cvar: a control's action names the cvar and
its values, and the client shows and sets it
([Server-authored cvar controls](architecture/client-windows.md#server-authored-cvar-controls)). So every cvar in the
table carries `CVAR_UI`. `UI_SetGameMenuOptionsControl` writes the actions:

| Control | Action |
|---|---|
| checkbox | `local_cvar_checkbox <cvar>`, with ` 1 0` where a tick stores 0 |
| volume | `local_cvar_slider <cvar>` |
| scroll speed | `local_cvar_slider <cvar> 0:200 1:2600` |
| gamma | `local_cvar_slider r_gamma 0:0.5 <notch>:1 1:2.2`, the notch's share read from the FDF |
| pop-up | `local_cvar_popup <cvar> <value of each choice>`, together within 80 bytes |

The commands are `wc3_menu_options` for the list, `wc3_menu_options_<page>` with the main menu's words for the pages, and
`wc3_menu_options_video hdr` for HDR Calibration and `wc3_menu_options_quality reforged` for Reforged Graphics. OK and Cancel end the client's edit transaction and lead back to the
list. On those two they end only the page's own step of that transaction and lead back to the page with its button
(`UI_SetGameMenuOptionsPage`). Escape is Cancel ([Escape](games/warcraft-3/in-game-menu.md#escape)).

The list and all pages share one height, retail's and `HUD_OPTIONS_GROW` (`hud_menu.c`): Gameplay has a line more than
retail's, Automatically Save Replays, and our text is larger. Before 2026-12-22 the list, Gameplay and Sound each had
their own.

### What the wire allows

A window carries only shown frames, written depth first in frame order. An anchor resolves only to a frame written before
it (`FindFrameNumber` in `hud.c`), any other falls back to the parent. So nothing may hang from a hidden frame or from
one made later:

- the builder makes each frame after the one it hangs from
- the list's Video and Sound buttons are copies, because retail's own are older than the buttons they now hang from
- Custom Keyboard Shortcuts and Difficulty are copies below Automatically Save Replays, itself a copy of Health Bars

`opt_anchors_resolve` in `t_options_dialog.c` checks it for every page.

### Grey controls

The server picks a control's art, so a control the client turns off by itself can only change what it has both arts for:
checkboxes and pop-ups. HDR Calibration's slider keeps its gold track while the display shows no HDR, though it can't be
moved. Game Speed is turned off by the server and goes grey whole (`MakeScrollBar` in `hud.c`).

## Hotkeys of the page buttons

`OptionsPage_Hotkey` (`common/options_keys.h`) gives a button the letter its words mark. If another button of the list
has it, the button takes the first free letter of its words, and none if there is none. English shows G, I, U, V, Q, S
in a game, since Previous Menu has the M of Multiplayer. German's words mark other letters. The main menu shows its
letters and does not read them yet ([#3372](https://github.com/saschb2b/open-work-work/issues/3372)).

## Verification

| Command (`python3 tools/oww.py …`) | Checks |
|---|---|
| `test wc3-engine 'wc3_options_*'`, also `--roc` | in game: every setting on one page, the column, the steps, one height, the list and its letters, each action, HDR Calibration |
| `test menu 'menu_options_*'`, also `--roc` | main menu: the pages' order and floor, the buttons above OK, each control's cvar, OK, Cancel and Escape |
| `test commands 'commands.options_cvars*'` | each cvar is kept and offered to the dialog |
| `test commands 'commands.the_shipped_config*'` | `config.cfg` gives a new player what the table says |
| `test core 'net.window_*'` | the client: pop-ups, sliders and checkboxes edit cvars, Escape closes a list first |
| `test core 'client_window.*'` | the client: OK, Cancel and Escape on a page opened from a page |
| `design` | the table in the design system, and the words in the two manual pages |

Pictures, at the smallest usual size:

```sh
python3 tools/oww.py shot menu_options --size 1280x720 --do \
  'uiclick InterfaceButton; wait 3; shot interface; uiclick VideoButton; wait 3; shot video'
python3 tools/oww.py shot 'Maps/(2)PlunderIsle.w3m' --size 1280x720 --do \
  'wait 6; cmd menu; wait 1; cmd wc3_menu_options; wait 1; shot list; cmd wc3_menu_options_quality; wait 1; shot quality'
```

`uiclick` presses a button of the main menu by its frame's name. `click X Y` on a pop-up opens its list in both.

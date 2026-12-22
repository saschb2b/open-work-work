# The launcher and first-run setup

Open Work Work plays the player's own copy of Warcraft III, and nobody should need a terminal to tell the game where
those files are. Every start opens the launcher (`client/cl_launcher.c`): one page with the install in use and its
edition, Play, the updater, the latest release's news and the start-up settings. The first launcher visit asks about
optional usage statistics. When no usable Warcraft III folder is remembered, the install chooser
(`client/cl_setup.c`) opens after that question. The launcher is a program of its own,
as a game launcher is: Play starts the game and Editor the editor, each in a process and window of their own
(`openwarcraft3 -play` or `-editor` with the install and the edition, `CL_StartSelf` in `client/cl_process.c`), and
the launcher stays open until its window is closed.

![The launcher](images/launcher.jpg)

## When it opens

| Start | What happens |
|---|---|
| Plain start (`openwarcraft3`, the Start menu, the AppImage) | The launcher |
| First start: no `data` in `config.cfg` | The launcher with the chooser open |
| The remembered folder moved, lost its MPQs or is Reforged | The chooser, saying so ("Your Warcraft III files are no longer in …"), even on a direct start below |
| `-play`, `+map …`, `+menu_<scene>`, `+load …`, `-connect`/`+connect`, `+test …` | Straight into the game, with the remembered edition unless `-tft`/`-roc` is given |
| `-data <folder>` or `-data=<folder>` | Straight into the game; Reign of Chaos unless `-tft` is given, as before the launcher |
| Plain start with **Start the game directly** on (`cl_launcher 0`) | The game, with the launcher [minimized beside it](#start-the-game-directly) |
| `-launcher` | The launcher, even with `cl_launcher 0` or a direct start; no game starts by itself |
| `-setup` | The launcher with the chooser open, to choose another folder |
| `-editor [map]` | Straight into the editor ([editor.md](editor.md)), with the map when one follows; without its module the launcher opens and says so |
| Dedicated server (`+set dedicated 1`) | Never |
| Web, iOS, Android | Not used; those ports have their own data flow |

`CL_Launcher` (called from `common/main.c` before the file system is mounted) decides this and returns
`LAUNCH_PLAY` or `LAUNCH_EDITOR` for a start past it, and `LAUNCH_QUIT` once its window closes: what its own Play and
Editor start goes on in other processes. The direct-start arguments are the `launcher_direct` table in
`cl_launcher.c`. On Windows an executable inside or next to a Warcraft III folder still finds it silently
(`Sys_DiscoverWarcraftDataDirectory`) and remembers it, so the page shows it.

## Start the game directly

With this setting a plain start runs the game at once, as Play does, and keeps the launcher minimized in the taskbar.
Until 0.19.1 the start went past the launcher, so a player who used it never heard of an update (#2893).

- **The game starts first**, then the launcher makes its window hidden, draws one frame and minimizes
  (`VID_HIDDEN` in `client/tr_public.h`, `R_SetWindowState`), so nothing covers the game. The start's other words
  (`+set`, `-config`) go to the game (`CL_LauncherGameArgs`). Where no second process can start, this one becomes the
  game, as before.
- **It stays quiet** while the game runs: no music, no window that comes up.
- **After the game** (`CL_LauncherAfterGame`) a launcher the player never opened closes too. It opens instead when
  an update failed or is downloading, the game could not start or ended with an error, or a release is out that it has
  not come up for yet. `cl_launcher_told` keeps that release's version, so each one interrupts once. A look still
  under way is waited for.
- **A launcher the player opened** (restored, or a key or click in it) is an ordinary one and stays until it is
  closed.
- **Steam Deck Game Mode** has no taskbar: the launcher is not minimized there and lies behind the game.

The launcher and the game then run side by side and both write `config.cfg`. `Config_Merge` (`common/config_merge.c`)
merges by line: a program writes the settings it changed itself and keeps what the other one wrote meanwhile.

## The page

- **The install in use**: its description ("Reign of Chaos + The Frozen Throne (1.29.2)") and path, right of the
  pills at the top of the page. **Change Folder** opens the chooser over the page; **Back** there returns without changing anything. A folder dropped on the window, or a
  file inside it such as `War3.mpq`, replaces the install at once, or is explained and refused ("There is no
  War3.mpq in …"). A folder stands only for itself: `Maps` dropped from inside an install is refused, not taken as
  the install.
- **Edition**: Reign of Chaos or The Frozen Throne, two rows of one choice in the art column (the chosen one lit, with
  a blue bar). The Frozen Throne is off for an install
  without `War3x.mpq`. The choice is the archived `cl_launcher_expansion` (1 = The Frozen Throne when the install has
  it), and the main-menu scene behind the page follows it (`MainMenu3D_exp` or `MainMenu3D`).
- **Play** (the large blue button; the lighter square attached to it opens **Settings**) starts the game:
  `openwarcraft3 -play -data <install> -tft|-roc`, in a process and window of its own. The launcher stays open. For
  8 seconds (`LN_START_SHOW`) Play reads **Starting...** and the line under it says the game is starting in its own
  window, since the game takes a moment to show; launcher music pauses immediately on Play so it never overlaps the
  game's audio; a second press within 1.5 seconds (`LN_START_HOLD`, a double click) starts nothing, a later one a
  second game (two players on one machine for LAN). Editor does the same for the editor. `client/cl_process.c` tracks
  launched children (`CL_ProcessRunning`, `CL_ProcessTakeFailure`): once started, the status line reflects live
  running instances ("Warcraft III is running.", "The editor is running."), and an early non-zero exit clears
  **Starting...** immediately and reports the exit code. Settings that changed are written at once (`writeconfig`),
  so a crash in the first game does not lose them.
- **Version & update status**: a quiet, single-line footer below Play pairs the installed build version with passive
  update status (`vX.Y.Z · Up to date`, `vX.Y.Z · Updates off`, `vX.Y.Z · Offline`, `Development build`) and a
  subtle ghost **Check** button (`F5`) when a manual check is available, without cluttering the title bar or
  competing with Play. While Warcraft III or the editor is starting or running, the footer reflects that live state
  ("Starting Warcraft III...", "Warcraft III is running"). When an update actually needs attention — available,
  downloading, ready to restart, or failed — it elevates to a full-width contextual glass banner above What's New
  (`CL_LauncherUpdateView`, [updates.md](updates.md)):

  | Updater | Where | Line | Button |
  |---|---|---|---|
  | Looking | Left-rail footer | `vX.Y.Z · Checking...` | — |
  | Newest | Left-rail footer | `vX.Y.Z · Up to date` | Check |
  | Auto-check off (`cl_update_check 0`) | Left-rail footer | `vX.Y.Z · Updates off` | Check |
  | Offline / unreadable | Left-rail footer | `vX.Y.Z · Offline` | Check |
  | Development build | Left-rail footer | `Development build` | — |
  | Newer, installable | Stage banner | `Open Work Work X.Y.Z is available` (`— required for LAN play` when the protocol differs) | Update |
  | Newer, not installable | Stage banner | `Open Work Work X.Y.Z is available (Flatpak updates it, …)` | Releases |
  | Downloading | Stage banner | `Downloading Open Work Work X.Y.Z — N%` (with integrated progress bar) | — |
  | Ready | Stage banner | `Open Work Work X.Y.Z is ready — restart to apply` | Restart |
  | Failed | Stage banner | `Update failed: …` | Try Again, or Releases when it cannot retry |

  Restart quits and starts the updated copy (`CL_UpdateRestart`). The main menu no longer shows an update box. While
  the chooser is open, the stage banner shows in it as well ([the chooser](#the-chooser)), so an update installs
  before any folder is chosen.
- **What's New** opens on the installed release's title, introduction and first highlight. Select the picture
  to enlarge it. It takes half the width beside its text, less for a longer text, and gives way only to one that
  needs the whole width (`nr_side_width`, `launcher.the_column_beside_a_highlight_narrows_before_it_goes`).
  **Previous** and **Next** step through the highlights at your pace. The LAN and save notice stays
  below them. **N more changes** opens the topic index, with a count beside each topic and pages of changes on the
  right. **Back to highlights** returns to the same highlight. The [bundled notes](updates.md#whats-new) and
  screenshots work offline and with `cl_update_check 0`. A newer release preview offers **Up Next** shortcuts in
  place of the pictures. Older feeds with only headings open as numbered pages. **Release Notes** opens
  `https://github.com/saschb2b/open-work-work/releases/tag/<tag>`; without news it reads **All Releases** and opens
  the releases page. **Buy me a coffee** is a quiet text link beside either label. Right from the release button
  focuses it, and Left returns. Only activating it opens the README's fixed
  [support URL](https://buymeacoffee.com/saschb2b) in the system browser. The release feed cannot change the URL.
- **Editor**: a pill left of Change Folder, shown only when the editor's module is there: `libeditor.dll`/`.so`/
  `.dylib` beside the program loads with `SDL_LoadObject` and exports `GetEditorAPI` ([editor.md](editor.md)). It
  opens the editor in this window once the data is mounted. Development builds and releases (as a preview) have the
  module; Steam Deck Game Mode never shows it. From the keyboard or D-pad it is right of Reign of Chaos; without it,
  right from Reign of Chaos goes on to Change Folder.
- **Audio mute toggle**: a 36 px speaker pill right of Change Folder toggles launcher audio (`cl_launcher_music`,
  shortcut `M`, synced with Settings > Music) in one click or with keyboard/gamepad focus. Unmuted shows a speaker
  with curved sound waves; muted dims the speaker and replaces the waves with a red `X` and updates the hover/focus
  tooltip ("Mute launcher audio (M)" / "Unmute launcher audio (M)"), so the state never relies on color or sound alone.
  Muting goes silent immediately; unmuting plays a subtle click and gently fades the edition's music back in.
- **The title bar** is the launcher's own: the window has no system frame (`re.SetWindowChrome`), the bar left of
  the controls moves the window (double-clicking it toggles maximise/restore), its edges resize it down to an 800 by
  450 minimum, and minimise, maximise (restore) and close sit at its right (`re.SetWindowState`), each named by a
  tooltip under the mouse. Close quits, as `Ctrl+Q` / `Cmd+Q` and the controller's B do; the game and the editor it
  started keep running. The renderer keeps the frame off after every video-mode change (`R_ApplyVideoMode`): SDL
  ignores the change while the window is fullscreen, and leaving fullscreen brought the system's frame back, two
  title bars.

![The settings dialog](images/launcher-settings.jpg)

**Settings** saves the launcher's cvars when a game starts or the launcher closes. Usage statistics saves immediately.

| Row | Storage | Values |
|---|---|---|
| Start the game directly | `cl_launcher` | On (`0`): the next start opens the main menu at once and keeps the launcher [minimized beside it](#start-the-game-directly); `-launcher` shows the page without a game. The game's own display mode is in its Options, Video |
| Music | `cl_launcher_music` | On (`1`): enables launcher audio (quiet ambient music with 1.2 s fade-in while focused, attenuated startup greeting and subtle clicks); synced with the top-bar mute button |
| Check for updates | `cl_update_check` | On (`1`): checks GitHub releases on startup (toggling On checks immediately) |
| Usage statistics | `<home>/statistics` | Off until the player selects **Allow**. Opens the explanation again. |
| Share files on my network | `cl_share` | Off (`0`). On: the player's other computers can [copy the game files](launcher-lan-share.md) from this one, each after a prompt here |

**Usage statistics** follow the same first-launch and Settings flow as CyberWorld Endless. **No thanks** has
initial focus. Escape or controller B declines the first time and cancels a settings change later. Closing the
window leaves an unanswered question for the next launcher visit. Direct starts skip the question and respect
the saved answer. Use `-launcher` to change it. Update checks and online map requests have separate controls.

Only the launcher writes the answer. The file beside `config.cfg` must contain exactly one byte, `1` for yes or
`0` for no. Missing, unreadable and malformed files give no permission. Keeping it outside the cvars prevents a
running game's configuration write from restoring stale permission. Both processes check before queuing and
the worker checks again before sending. A request already in flight may finish. No queue survives exit.

`client/cl_statistics.c` sends [Umami custom events](https://docs.umami.is/docs/api/sending-stats) to
`https://umami.saschb2b.com/api/send` over HTTPS without redirects. In Umami, filter Events by the fixed
hostname `open-work-work`. Event data contains only `version` and `platform`. The service receives the connection
IP and user agent. The client supplies no player identifier, chat, map name, path, save or replay contents.

| URL | Event | Counted when |
|---|---|---|
| `/launcher` | `launcher-open` | Launcher opens with permission or the player allows sharing at the initial prompt |
| `/launcher` | `play-start`, `editor-start` | The launcher successfully starts the corresponding process |
| `/game` | `game-open` | The game client finishes initialization, including a direct start |
| `/game` | `local-session`, `remote-session`, `replay-start` | First active snapshot. Local includes a multiplayer host. Remote counts joining a host. Replay takes precedence over connection type. |

Run `python3 tools/oww.py test commands 'launcher.statistics*'` to exercise the modal and capture requests
without sending them. `python3 tools/oww.py test core 'replay_playback.*'` checks that playing many snapshots
counts a single start.

The display is the game's, not the launcher's (owner decision, 2026-12-07): the game's own Options, Video, Display
sets a window of a fixed size or **Borderless** ([build and renderer platforms](build-and-renderer-platforms.md)).
The launcher and the editor are desktop programs and come up in a plain window whatever it says: they ask the
renderer for `VID_WINDOWED` (`CL_InitRendererSized`, `CL_InitRenderer`), which reads no display cvar of its own. The
launcher computes its window size from the display's usable bounds and the desktop UI scale (`CL_QueryDisplayBounds`,
`CL_DisplayScale`, `CL_LauncherWindowSizeScaled`) before creating the window so SDL opens directly at a readable size
with no initial 640 by 480 resize flash: 1280 by 720 logical points (scaled by `Xft.dpi / 96` on X11/XWayland, matching
the editor's [UI scale](editor/ui-scale.md), or overridden with `cl_launcher_scale`), so 2560 by 1440 physical pixels
on a 2880 by 1920 200% laptop; half the screen's height where that is more (an unscaled 4K screen); and clamped to nine
tenths of the screen's free area (less the taskbar) each way, so 1164 by 655 on a 1366 by 768 laptop; but never below
the frameless window's 800 by 450 minimum (`WINDOW_CHROME_MIN_W`/`_H` in `client/tr_public.h`, clamped to the screen),
since `R_SetWindowChrome` grows a smaller window from its top-left corner: on an 800 by 600 screen the cap opened it at
720 by 405, centred, and the minimum pushed its close button 40 pixels off the right edge (#1350,
`test_launcher_min_size.c`). It opens at 800 by 450 at (0, 75) there. Steam Deck Game
Mode gives it the whole screen, since gamescope scales the one window it shows. The maximise button still fills the
screen. The editor maximises its window. Until 2026-12-08 the launcher's resize applied the game's display, so with the
default **Borderless** the launcher took the whole screen.

Input: mouse (hover and click, the hand cursor over enabled controls only, a tooltip naming the square beside Play,
clicking the dimmed backdrop outside Settings, the folder browser or the chooser when an install is chosen dismisses
that dialog, and clicking disabled or already-selected controls stays silent); keyboard (arrows, `Tab` / `Shift+Tab`,
Enter or Space, `M` to mute or unmute launcher audio, `F5` to check for updates (in the chooser it also searches again), `Ctrl+Q` / `Cmd+Q` to close; Escape backs out of
a dialog and leaves the page as it is); controller (D-pad or Left Stick with repeat in `client/cl_launcher_pad.c`, A
select, Start plays, X Change Folder, Y Settings, B quits; in Settings A changes and B closes). Leaving the window or losing focus clears stale hover highlights and
tooltips immediately. The focus ring shows once a key or a controller moves the focus, not for the mouse, which a
ring on Play only confused. Keys and focus follow the page: up and down along the art column's foot (the editions,
Play, the updater's button), right to the page's pills and the release reader. A move onto a control that is not there
goes one step further, or stays. There are no input hints on the page. Steam Input on the Deck presents a game
controller, so Game Mode needs no keyboard.

Play keeps the initial focus. In What's New, use the arrows or D-pad to move between controls and up or down
to browse topics. The mouse wheel over the card or `Page Up` / `Page Down` steps through highlights or pages.
Escape or B closes an enlarged screenshot or returns from a topic before the usual page controls apply.

Active frames pace to the active monitor's native refresh rate (`CL_LauncherPaceEnd` in `client/cl_launcher_pad.c`,
clamped to 30–360 Hz) using a high-resolution deadline when VSync is off and yielding directly to `SDL_GL_SwapWindow`
when VSync is active, so 60–240 Hz displays run smoothly without halving to 30 or 48 FPS; while another window has the
focus (the game it started) the launcher draws 10 frames a second (`LN_IDLE_MS`), pauses drawing completely while
minimised or while unfocused behind a running game in Steam Deck Game Mode (`CL_LauncherShouldSkipDraw`, polling every
`LN_BG_MS` = 250 ms), so it takes no GPU or battery from the game. To keep startup fast, game
controller enumeration and audio device opening (`CL_SkinInitAudio`) run right after the first frame presents, the
automatic update check (`CL_UpdateStartPending`) starts on the next frame after controller and audio setup finish (so
WinHTTP/TLS DLL loads never contend with startup on the Windows loader lock), unused in-game shaders compile lazily on
first draw (`renderer/r_shader.c`), and TrueType glyph atlases bake lazily at their estimated power-of-two size
(`renderer/r_font.c`).

## The chooser

![The chooser over the launcher on a first start](images/first-run-setup.jpg)

- **Found installs** (`WC3Data_Find`). Playable folders come first (The Frozen Throne before Reign of Chaos-only),
  then folders it recognises but can't play. Each row has a one-line description ("Reign of Chaos + The Frozen
  Throne (1.29.2)"), the path (shortened in the middle when long), and a tag: where it was found, yellow **check**
  when it plays but something is missing (`War3Local.mpq`, half of The Frozen Throne), or red **cannot play**
  (Reforged, a damaged or incomplete `War3.mpq`, a patch older than 1.29: [older versions](#older-versions)). The focused row explains its tag under the list.
- **Launchers on the network** that share their files follow the installs, tagged **On your network**. One opens the
  [copy view](launcher-lan-share.md#what-the-player-sees), and the first button reads **Copy...** while it is chosen.
- **Select** uses the selected install. **Choose Folder…** opens a folder picker (below). **Search Again** rescans.
  **Quit** closes the game; with an install to go back to it reads **Back**.
- **Drag and drop**: dropping the folder, or a file inside it such as `War3.mpq`, onto the window uses that folder.
- **Messages** say exactly what is wrong. For a folder without `War3.mpq`: "There is no War3.mpq in …, choose the
  folder that contains War3.mpq". For Reforged: "That is Warcraft III: Reforged …".
- **Nothing found**: the title reads "Find Warcraft III" (the first start's normal state, not an error: the AppImage
  catalog's screenshot check reads "Not Found" as one), and an empty state explains which folder is needed and where
  Battle.net, home network, copied-folder and Steam Deck users find it (1.29.2; the discs' own versions are refused).
- **An update**: while the updater has something to offer (available, downloading, ready, failed: the page's
  [stage banner](#the-page)), the same banner sits between the subtitle and the list, 44 pixels high, and the dialog
  grows by it and an 8-pixel gap (`CL_SetupDrawUpdate`, `SETUP_UPDATE_H`), so the list keeps its five rows. Its button is the page's (`CL_LauncherUpdateAction`): Update,
  the download's progress, Restart, Try Again or Releases. Restart starts the new version with the chooser open again,
  since no folder is remembered. Passive states (checking, up to date, offline) stay in the dimmed rail footer. The
  folder browser below does not show it; backing out to the list does.

  Until this change the chooser took every key, click and button while the page's banner lay dimmed under it, and
  without an install it cannot be left (its last button is Quit), so a player without the game's files could not
  install a release that fixes their import. The look itself was never blocked: `CL_LauncherBegin` starts the
  updater whatever the install, and Restart needs none.

Controller: D-pad, A select, X choose folder, Y search again, B back or quit. Up from the first row (from the buttons
when nothing was found) reaches the update's button, down leaves it; the mouse wheel stays on the list. `F5` searches
again and looks for an update too (`CL_LauncherCheckNow`).

### Folder browser

![The in-game folder browser](images/first-run-setup-browser.jpg)

Steam Deck Game Mode (gamescope) has no usable system dialog, and some desktops have no picker installed. There,
**Choose Folder…** opens a browser drawn by the game itself, starting in the home folder. It lists subfolders
(hidden ones skipped), tags those that hold `War3.mpq` as **Warcraft III**, Reforged folders as **Reforged:
cannot play** and patches before 1.29 as **Too old: cannot play**, and enables **Use This Folder** once the folder shown holds the game. **Home** and **SD Card / USB**
(`/run/media/<user>`) jump to the usual places. Controller: A opens, B goes up a folder, Y uses the folder shown,
X goes back to the list; the mouse wheel moves the selection. Game Mode is detected from `XDG_CURRENT_DESKTOP`
containing `gamescope`, `SteamGamepadUI` or `GAMESCOPE_WAYLAND_DISPLAY`.

## How it looks

The launcher is laid out after a modern game launcher, Blizzard's own app the owner's model (owner decision,
2026-12-06): a dark charcoal window with its own title bar, the game's art in a full-height column on the left, Play as
a large button with its settings attached, pills for the other actions and a card for the news. What makes it
Warcraft III comes from the install in use (owner decision, 2026-12-07): the edition's animated main-menu scene and
logo, its music, Friz Quadrata, a loading-screen painting over the news, the game's menu cursor and click, an accent
per edition, and the peon's "Work, work." when the launcher starts (Open Work Work). No Blizzard logo or name of the
launcher's own: the title bar says "Open Work Work".

**The skin.** `client/cl_launcher_skin.c` names no game file. The game says what to take in its
`games/warcraft-3/share/config.cfg`, as `cl_launcher_skin_<name>` cvars, one edition's value under
`cl_launcher_skin_<name>_v0` (Reign of Chaos) or `_v1` (The Frozen Throne). A value `@Key` is a key of the theme file
(`cl_launcher_theme`, `UI\war3skins.txt`, section `cl_launcher_theme_section`, `Default`), looked up as `Key_V0` or
`Key_V1` and then as `Key`, so the logo, the music and the font are the ones the game's own menus use:

| Name | Warcraft III's | Used for |
|---|---|---|
| `logo` | `@MainMenuLogo`: `WarCraftIIILogo.mdl`, `WarCraftIIILogo_exp.mdl` | The animated logo at the column's head, a sprite (`re.DrawSprite`); the name in Friz without it |
| `music`, `music_volume` | `@GlueMusic`: `Mainscreen.mp3`, `War3XMainScreen.mp3`; `0.14` | Quiet background ambience at 0.14 (~-17 dB) of the player's music volume with a 1.2 s fade-in (`CL_MusicPlayMenuFade`) on start, focus or edition switch; stops when unfocused, when Play starts the game, or when muted (`cl_launcher_music 0`) |
| `font` | `@MasterFont`: Friz Quadrata | The logo's fallback, Play, headings, labels and pills; text stays Noto Sans |
| `scene` | `MainMenu3D.mdx`, `MainMenu3D_exp.mdx` | The animated scene behind the art column |
| `art`, `art_view` | The loading screens `Generic-Loading` (the world map) and the multiplayer Undead one (the Lich King), four tiles each | The band over the news; the view, "left top width" in fractions of the picture, picks its part |
| `accent` | `168 112 32` (Lordaeron's gold), `36 110 176` (Northrend's ice) | Play, its settings, the chosen edition's bar, the column's edge and the band's trim |
| `click`, `click_volume` | `GlueScreenClick` (`UISounds.slk`); `0.35` | Subtle press feedback scaled by `S_PlaySoundByNameVolume` and the player's mixer (`s_mastervolume`, `s_uivolume`, `s_volume`); silenced when muted |
| `start_sound`, `start_volume` | `Units\Orc\Peon\PeonYes3.wav`; `0.2` | Played once, 0.4 s after the launcher opens at 0.2 (~-14 dB) via `S_PlaySoundFileVolume`: "Work, work." Silenced when unfocused or muted (`cl_launcher_music 0`) |
| `icon` | `GlueScreen-ROC-EditionButton-up.blp`, `GlueScreen-TFT-EditionButton-up.blp` | Framed 26 px edition crests in the left column's edition tiles |
| `app_icon` | `open-work-work-icon.png` | Rounded 24 px Open Work Work crest beside "Open Work Work" in the title bar |

The menu cursor is captured once from the game's authored cursor (`re.CaptureCursor` in `renderer/r_cursor.c`,
black/white difference-matted and cropped to its hotspot) and installed as a native hardware OS cursor
(`SDL_CreateColorCursor` in `CL_SkinHardwareCursor`), so pointer motion runs on the compositor's hardware cursor plane
at the display's full refresh rate with zero frame latency, including over unfocused windows and resize edges. Setting
`r_cursor 0` keeps the desktop system cursor (arrow and hand); headless or software-only environments without color
cursor support fall back to `re.DrawCursor` while focused. The archives are opened with `FS_AddArchive` for the launcher only (`War3.mpq`, and
`War3x.mpq` and `War3Patch.mpq` when present), the sound device with them (`S_Init`); `fs_expansion` follows the
page's edition, because the file system hides `War3x.mpq` otherwise. Switching to a different Warcraft III folder
mid-session unloads and remounts the new install's archives (without replaying the start greeting), and the start
greeting is skipped if the window already lost focus or launcher audio is muted (`cl_launcher_music 0`) before its
0.4 s delay elapses. The launcher also mirrors the player's saved Sound options (`s_mastervolume`, `s_volume`,
`s_uivolume`, `s_dynamics`, `s_mono`) into the mixer (`CL_SkinApplyMix`) instead of running at full scale. When the launcher ends, the
archives are closed again and `fs_expansion` is set as it was. Without an install the column is plain dark, the name
written in Noto Sans, the accent blue, and nothing plays.

| Part | Look |
|---|---|
| Title bar | 40 px translucent `#0A0C10` with a bottom hairline and accent fade; app emblem, "Open Work Work" and a version badge; window controls 46 x 40 with animated hover |
| Art column | 320 px; the live 3D scene clear behind the logo and shaded into `#0B0D11` at its foot, edged by a 1 px glass hairline with an accent glow centred on Play |
| Edition | Two rounded 44 px glass tiles with 26 px edition crests; the active tile adds a horizontal accent wash, 3 px accent bar and status pip |
| Play | Seamless rounded 56 px split button in a vertical accent gradient with ambient glow, specular top highlight, hover sheen and play triangle / spinner; attached 56 px settings half with a sliders icon |
| Pills | Rounded 36 px dark-glass pills with leading/trailing geometric icons, top highlight and animated accent border glow on hover |
| Stage and card | Full-bleed live 3D scene behind dark scrims, a 68 px translucent top utility bar with install status pip, and a rounded glass release reader with a painted title band, a version badge, an uncropped screenshot and a segmented position indicator |
| Dialogs | Rounded elevated obsidian modals (`cl_launcher_draw.c`) with soft multi-layer drop shadow, 2 px accent top crown, pill toggle switches in Settings and an accent primary action button |
| Text | White `#F4F6FA` with subtle drop shadows on display headings and primary buttons, secondary `#949BA8`, labels in 14 px capitals |
| Focus | A 2 px rounded `#C4E0FF` ring just inside the control, once a key or a controller moves the focus |

![Nothing found](images/first-run-setup-empty.jpg)

Layout is in FDF units (screen height 0.6) on a 720-pixel reference grid (`SETUP_PX(n)`, `client/cl_launcher.h`),
so the page scales with the window. Dialogs (the chooser, Settings) are bordered cards on a centred 0.8-wide canvas;
a dialog dims the page under it, the title bar stays lit. Text switches to a scene of one unit per 2000 window
pixels, where glyphs bake at their on-screen size and stay sharp from 720p to 4K. Text steps by its
[font's own spacing](text-glyph-spacing.md#own-spacing-for-the-launcher), not by the game's. Body text is 16 pixels of
the 720 in every window, 24 at 1080 (small text 15 and labels 14, which 720 rounds up to 16), so what fits its box at
720 fits in every larger window. A text has a least size of 8 font units (16 pixels) at 720 pixels high and above; a
shorter window, down to its 800 by 450 minimum, scales that floor with it (`CL_SetupFont`), so the page is the 720
layout made smaller and its text stays inside its boxes. (A fixed floor made the text 1.8 times too large at 450
pixels, the AppImage catalog's 800 by 600 test screen: the empty state ran under the buttons.
`launcher.small_window_scales_the_reference_text` holds it.) **TODO:** lay out in screen pixels at the desktop's scale, as the editor does ([UI scale](editor/ui-scale.md)), so the page reflows instead of growing
with the window.

### Its own program

The launcher's process only shows the launcher: it brings the renderer up for its own window (no game data is
mounted; the install's MPQs are opened for its art alone) and ends when the window closes. Play and Editor start
this program again past it (`-play`, `-editor`) with `-data` and `-tft`/`-roc`, after `writeconfig`, so the started
program reads every choice made here; `CL_ReapProcesses` collects them when they end. Phones, tablets and the browser
start no second process and show no launcher. Before 2026-12-06 Play went on into the game in the launcher's own
window; the owner decided against that: a launcher starts separate applications.

## Where it looks

`WC3Data_Find` (`common/wc3data.c`) probes a fixed list of places, a few directory levels each, and never walks a
whole disk. On the Deck the full search takes under half a second, including the SD card. A folder qualifies when
it holds `War3.mpq` (any letter case). `War3x.mpq` adds The Frozen Throne. `.build.info` gives the Battle.net
version. `_retail_/`, or `Data/` with `.build.info` and no MPQs, marks Reforged.

Battle.net installs each game straight into the library folder the player picked, often a drive's root, so a
Battle.net Windows machine can hold both `D:\Warcraft III` (Reforged, `_retail_\`) and `D:\Warcraft III (Legacy)`
(1.29.2: `War3.mpq`, `War3x.mpq`, `War3Local.mpq`, `War3xLocal.mpq`, `Deprecated.mpq`, no `War3Patch.mpq`; German
clients list it as "Warcraft III (Archiv)"). Battle.net writes no `InstallPath`; its uninstall entry's
`InstallLocation` is the only record of where the library is.

### Older versions

Only 1.29 and later classic data plays (owner, issue #460: from 1.27 Reign of Chaos played only its campaign and
The Frozen Throne did not start). `WC3Data_Probe` takes the version from the first of these that says one, sets
`too_old` below 1.29, clears `roc`/`tft` and writes the reason into `problem` ("Warcraft III 1.28.5 is too old:
Open Work Work needs 1.29.2 …"), which the launcher page, the chooser, a dropped or picked folder and
`WC3Prepare_Run` all show:

| Source | Example | Note |
|---|---|---|
| `.build.info`'s active `Version` | `1.29.2.9232-legacy-tft` | Battle.net installs |
| `Warcraft III.exe`'s `VS_FIXEDFILEINFO` (signature `0xFEEF04BD`, then struct version `0x00010000`, then file version) | `1.29.2.9231` | Copied folders; the 1.29.2 exe is 14 MB with the block 13.9 MB in, about 30 ms to find |
| `War3Patch.mpq` present | `1.27 or older` | 1.28 folded the patch archive into the main ones; checked last because a 1.29.2 copied over an old folder can keep it |

A folder none of them dates (bare archives, the test fixtures) is let through.

| OS | Places |
|---|---|
| All | `$WARCRAFT_III_PATH`; `.`, `data`, `Warcraft III` next to the game |
| Windows | Registry, current user and machine, 64- and 32-bit views: classic `Blizzard Entertainment\Warcraft III\InstallPath`, Battle.net's uninstall entries `Microsoft\Windows\CurrentVersion\Uninstall\Warcraft III Legacy` (the 1.29.2 download) and `...\Uninstall\Warcraft III` (Reforged) `InstallLocation`; on every drive `Program Files (x86)\Warcraft III (Legacy)`, `Program Files\Warcraft III (Legacy)`, `Games\Warcraft III (Legacy)`, `Warcraft III (Legacy)`, `Program Files (x86)\Warcraft III`, `Program Files\Warcraft III`, `Games\Warcraft III`, `Warcraft III` |
| Linux, macOS | Wine/Lutris/Battle.net prefixes `~/Games/*/drive_c/Program Files*/Warcraft*`, `~/.wine/...`; Heroic `~/Games/Heroic/Prefixes/...`; Bottles (Flatpak and native); Steam Proton `compatdata/*/pfx/...`; Lutris Flatpak; any folder directly in `~/Games`; `~/Warcraft*`, `~/Documents/Warcraft*`, `~/Downloads/Warcraft*`; removable media `/run/media/*/*`, `/run/media/*/*/*`, `/run/media/*/*/Games/*`, `/media/*/*`, `/media/*/*/*`; macOS `/Applications/Warcraft*` |

## Folder picker

| OS | How |
|---|---|
| Windows | `IFileOpenDialog` with `FOS_PICKFOLDERS` (COM; links `ole32` and `uuid`) |
| Linux | `kdialog --getexistingdirectory`, else `zenity --file-selection --directory`; both go through the desktop portal where one runs |
| macOS | `osascript` `choose folder` |
| Steam Deck Game Mode, or none available | The game's own folder browser (above) |

## Testing it

The [test clock](unit-testing-cookbook.md#commands-and-editor-tests) lets Play and the status line render on
the same tick as a successful start. Store that tick unchanged and keep a separate validity flag. Rounding
an even tick up by one made the unsigned elapsed time wrap, briefly hiding the starting state and disabling
the double-click guard.

`make test-commands` runs the launcher through its real entry point `CL_Launcher` (`launcher.*` in
`games/warcraft-3/tests/test_launcher*.c`): clicks, keys and
controller buttons go through SDL's event queue, the
renderer is a stand-in that records each frame's texts and where they were drawn, the installs are made-up folders
(`test_wc3data_install`) and `update.json` comes from a local feed (`OWW_UPDATE_FEED`). A test waits for the chooser
by either title, since its search also looks at the machine's own folders. Dropped folders are handed to
`CL_LauncherEvent` directly: sdl2-compat (SDL2 2.32.50 and later on SDL3, MSYS2's SDL2) crashed in `SDL_PollEvent`
on an `SDL_DROPFILE` that `SDL_PushEvent` queued. `launcher.window_is_plain_whatever_the_game_display` brings up
SDL's dummy video driver (one 1024 by 768 screen), so the launcher's resize goes through its real path with the
game's Borderless set; `launcher.window_size_suits_the_screen` checks the size rule on screens from a laptop's to an
unscaled 4K one. The same suite covers the detector (`wc3data.*`: letter case,
versions, Reforged, empty folders, damaged and incomplete archives, half-present The Frozen Throne); versions older
than 1.29 are in `games/warcraft-3/tests/test_launcher_old_version.c`.

`launcher.direct_start*` and `launcher.minimized*` cover the minimized launcher, `commands.config_*` the config both
programs write. `launcher.chooser_*update*` (`test_launcher_chooser_update.c`) start without a folder, put the updater where a release build's look leaves it (`CL_UpdateTestState`,
[updates.md](updates.md#testing)) and reach the chooser's update with the mouse, the D-pad and `F5`.

To see it, give each run its own user folder, so the player's real config isn't touched, and drive it through
`com_cmdfile`:

```bash
XDG_DATA_HOME=/tmp/oww-launcher build/bin/openwarcraft3 +set com_cmdfile /tmp/oww-launcher/cmd
echo screenshot > /tmp/oww-launcher/cmd                                 # capture the page (or the chooser)
echo 'launcher_pick /path/to/Warcraft III' > /tmp/oww-launcher/cmd      # as if chosen or dropped
echo 'launcher_button y' > /tmp/oww-launcher/cmd                        # a controller button: a b x y start up down left right
echo launcher_rescan > /tmp/oww-launcher/cmd                            # the chooser's Search Again
echo launcher_quit > /tmp/oww-launcher/cmd                              # as if Quit was pressed
```

On Windows set `APPDATA` instead of `XDG_DATA_HOME`. Write each command to a temporary file and rename it into place;
the game runs the file once and deletes it. Screenshots land in `screenshots/` under the working folder.
`launcher_pick` goes to the chooser when it is open and to the page otherwise; `launcher_button` goes through SDL's
event queue, so it takes the same path as a real controller. Set `OWW_UPDATE_FEED` to a folder with an
`update.json` to fill What's New in a development build ([updates.md](updates.md#testing)),
`XDG_CURRENT_DESKTOP=gamescope` to get the in-game browser on a desktop, `HOME` to an empty folder for the
nothing-found state, and `WARCRAFT_III_PATH` to a folder to add it to the list.

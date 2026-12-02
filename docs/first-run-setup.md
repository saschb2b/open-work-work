# First-run setup

Open Work Work plays the player's own copy of Warcraft III. Nobody should need a terminal to tell the game where those
files are. When no usable Warcraft III folder is remembered, the game opens a setup screen before anything else.
It lists the installs it found, takes a folder the player picks, drops or browses to, explains any folder that won't
work, and then carries straight on into the main menu in the same window.

![First-run setup on the Steam Deck](images/first-run-setup.jpg)

## When it opens

| Situation | What happens |
|---|---|
| First start: no `data` in `config.cfg` and no `-data` argument | Setup opens |
| The remembered folder moved or lost its MPQs | Setup opens with "Your Warcraft III files are no longer in …" |
| The remembered folder is a Reforged install | Setup opens and explains that the classic files are needed |
| Started with `-setup` | Setup opens to choose another folder |
| `-data <folder>` given and valid, or a remembered valid folder | No setup; the game starts |
| Dedicated server (`+set dedicated 1`) | Never; the old usage text applies |
| Windows, with the executable inside or next to a Warcraft III folder | Found silently, as before (`Sys_DiscoverWarcraftDataDirectory`) |
| Web, iOS, Android | Not used; those ports have their own data flow |

The choice is stored in the archived `data` cvar and written at once (`writeconfig`), so a crash on the first
session doesn't lose it. A start without `-tft`/`-roc` and without `-data` plays The Frozen Throne when `War3x.mpq` is
present; command-line starts with `-data` keep the old Reign of Chaos default.

## What it shows

- **Found installs** (`WC3Data_Find`). Playable folders come first (The Frozen Throne before Reign of Chaos-only),
  then folders it recognises but can't play. Each row has a one-line description ("Reign of Chaos + The Frozen
  Throne (1.29.2)"), the path (shortened in the middle when long), and a tag: where it was found, gold **check**
  when it plays but something is missing (`War3Local.mpq`, half of The Frozen Throne), or red **cannot play**
  (Reforged, a damaged or incomplete `War3.mpq`). The focused row explains its tag under the list.
- **Play** uses the selected install. **Choose Folder…** opens a folder picker (below). **Search Again** rescans.
  **Quit** closes the game.
- **Drag and drop**: dropping the folder, or a file inside it such as `War3.mpq`, onto the window uses that folder.
- **Messages** say exactly what is wrong. For a folder without `War3.mpq`: "There is no War3.mpq in …, choose the
  folder that contains War3.mpq". For Reforged: "That is Warcraft III: Reforged …".
- **Nothing found**: an empty state explains which folder is needed and where Battle.net, CD and Steam Deck users
  find it.

Input: mouse (hover and click); keyboard (arrows, Tab, Enter, Escape); controller (D-pad, A select, X choose folder,
Y search again, B quit). Steam Input on the Deck presents a game controller, so Game Mode needs no keyboard.

### Folder browser

![The in-game folder browser](images/first-run-setup-browser.jpg)

Steam Deck Game Mode (gamescope) has no usable system dialog, and some desktops have no picker installed. There,
**Choose Folder…** opens a browser drawn by the game itself, starting in the home folder. It lists subfolders
(hidden ones skipped), tags those that hold `War3.mpq` as **Warcraft III** and Reforged folders as **Reforged:
cannot play**, and enables **Use This Folder** once the folder shown holds the game. **Home** and **SD Card / USB**
(`/run/media/<user>`) jump to the usual places. Controller: A opens, B goes up a folder, Y uses the folder shown,
X goes back to the list; the mouse wheel moves the selection. Game Mode is detected from `XDG_CURRENT_DESKTOP`
containing `gamescope`, `SteamGamepadUI` or `GAMESCOPE_WAYLAND_DISPLAY`.

### How it looks

It looks like Warcraft III's own menus because it is drawn with their art. The installs found on the first scan lend
it: the best playable one has `War3.mpq` (plus `War3x.mpq` and `War3Patch.mpq` when present) opened with
`FS_AddArchive` for the setup only. From those come the animated main-menu scene behind the dialog (`MainMenu3D_exp`
for The Frozen Throne, `MainMenu3D` otherwise, rendered like `menu_glue_scene.c` does), the Battle.net dialog box
(`DialogWar3.fdf`), the list-box frame (`ListBoxWar3.fdf`), the glue buttons with their keyboard and mouse-over
highlights (`StandardTemplates.fdf`), Friz Quadrata (`Fonts\FRIZQT__.TTF`) and the template text colours.
`fs_expansion` is switched on during the setup when the lending install has The Frozen Throne, because the file system
hides `War3x.mpq` otherwise. When the setup ends, the archives are closed again (`FS_RemoveArchive`) and
`fs_expansion` restored, so the chosen folder is mounted normally by `FS_AddDataDirectory`.

![Nothing found](images/first-run-setup-empty.jpg)

With nothing found there is no art to borrow. The same layout is then drawn in plain dark-and-gold shapes with the
bundled Noto Sans (`share/fonts/NotoSans-*.ttf`, OFL, see `share/fonts/OFL.txt`).

Layout is in FDF units (screen height 0.6) on a centred 0.8-wide canvas, like the game's menus. Shapes are drawn in
that scene, so the 9-slice borders tile exactly as in game. Text switches to a scene of one unit per 2000 window
pixels, where glyphs bake at their on-screen size and stay sharp from 720p to 4K.

### The renderer it starts

The renderer the setup brings up is the one the game keeps: `CL_InitRenderer` runs once, from the setup or from
`CL_Init`. Because it starts before any game data is mounted, its start-up assets (`TerrainArt\Terrain.slk`,
`CliffTypes.slk`, the splat tables, selection circles, team colours and glows) find nothing. Those misses are not
cached, so `CL_FirstRunSetupMounted` calls `re.LoadAssets` again right after `FS_AddDataDirectory`. Without it,
units would lose their team colours after a first-run start.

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

Give each run its own user folder, so the player's real config isn't touched. Drive the setup through
`com_cmdfile`:

```bash
XDG_DATA_HOME=/tmp/oww-setup build/bin/openwarcraft3 +set vid_native 0 +set vid_fullscreen 0 \
  +set com_cmdfile /tmp/oww-setup/cmd
echo screenshot > /tmp/oww-setup/cmd                                  # capture the setup screen
echo 'setup_pick /path/to/Warcraft III' > /tmp/oww-setup/cmd          # as if picked; continues into the menu
echo 'setup_button x' > /tmp/oww-setup/cmd                            # a controller button: a b x y up down left right
echo setup_quit > /tmp/oww-setup/cmd                                  # as if Quit was pressed
```

Write each command to a temporary file and rename it into place; the game runs the file once and deletes it.
Screenshots land in `screenshots/` under the working folder.
`setup_button` goes through SDL's event queue, so it takes the same path as a real controller. Set
`XDG_CURRENT_DESKTOP=gamescope` to get the in-game browser on a desktop, `HOME` to an empty folder for the
nothing-found state, and `WARCRAFT_III_PATH` to a folder to add it to the list.

`make test-commands` covers the detector (`wc3data.*`: letter case, versions, Reforged, empty folders, damaged
and incomplete archives, half-present The Frozen Throne).

# First-run setup

Open Work Work plays the player's own copy of Warcraft III. Nobody should need a terminal to tell the game where those
files are. When no usable Warcraft III folder is remembered, the game opens a setup screen before anything else.
It lists the installs it found, takes a folder the player picks or drops, explains any folder that won't work, and
then carries straight on into the main menu in the same window.

![First-run setup](images/first-run-setup.jpg)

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
  then folders it recognises but can't play, each with a one-line description ("Reign of Chaos + The Frozen Throne
  (1.29.2)"), the path, and where it was found.
- **Play** uses the selected install. **Choose folder…** opens the system's folder picker. **Search again** rescans.
  **Quit** closes the game.
- **Drag and drop**: dropping the folder, or a file inside it such as `War3.mpq`, onto the window uses that folder.
- **Messages** say exactly what is wrong. For a folder without `War3.mpq`: "There is no War3.mpq in …, choose the
  folder that contains War3.mpq". For Reforged: "That is Warcraft III: Reforged …".
- **Nothing found**: an empty state explains which folder is needed and where Battle.net, CD and Steam Deck users
  find it.

Input: mouse (hover and click); keyboard (arrows, Tab, Enter, Escape); controller (D-pad, A select, X choose folder,
Y search again, B quit). Steam Input on the Deck presents a game controller, so Game Mode needs no keyboard.

It draws with the renderer's plain 2D calls and the bundled Noto Sans (`share/fonts/NotoSans-*.ttf`, OFL, see
`share/fonts/OFL.txt`), because no Warcraft III art is available yet. The scene is scaled so glyphs bake at their
on-screen size (sharp from 720p to 4K). The renderer it brings up is the one the game keeps: `CL_InitRenderer`
runs once, from the setup or from `CL_Init`.

## Where it looks

`WC3Data_Find` (`common/wc3data.c`) probes a fixed list of places, a few directory levels each, and never walks a
whole disk. On the Deck the full search takes under half a second, including the SD card. A folder qualifies when
it holds `War3.mpq` (any letter case). `War3x.mpq` adds The Frozen Throne. `.build.info` gives the Battle.net
version. `_retail_/`, or `Data/` with `.build.info` and no MPQs, marks Reforged.

| OS | Places |
|---|---|
| All | `$WARCRAFT_III_PATH`; `.`, `data`, `Warcraft III` next to the game |
| Windows | Registry `HKCU\Software\Blizzard Entertainment\Warcraft III\InstallPath`; on every drive `Program Files (x86)\Warcraft III (Legacy)`, `Program Files\Warcraft III (Legacy)`, `Program Files (x86)\Warcraft III`, `Program Files\Warcraft III`, `Games\Warcraft III`, `Warcraft III` |
| Linux, macOS | Wine/Lutris/Battle.net prefixes `~/Games/*/drive_c/Program Files*/Warcraft*`, `~/.wine/...`; Heroic `~/Games/Heroic/Prefixes/...`; Bottles (Flatpak and native); Steam Proton `compatdata/*/pfx/...`; Lutris Flatpak; any folder directly in `~/Games`; `~/Warcraft*`, `~/Documents/Warcraft*`, `~/Downloads/Warcraft*`; removable media `/run/media/*/*`, `/run/media/*/*/*`, `/run/media/*/*/Games/*`, `/media/*/*`, `/media/*/*/*`; macOS `/Applications/Warcraft*` |

## Folder picker

| OS | How |
|---|---|
| Windows | `IFileOpenDialog` with `FOS_PICKFOLDERS` (COM; links `ole32` and `uuid`) |
| Linux | `kdialog --getexistingdirectory`, else `zenity --file-selection --directory`; both go through the desktop portal where one runs |
| macOS | `osascript` `choose folder` |
| None available | The message says to drop the folder onto the window or start with `-data` |

## Testing it

Give each run its own user folder, so the player's real config isn't touched. Drive the setup through
`com_cmdfile`:

```bash
XDG_DATA_HOME=/tmp/oww-setup build/bin/openwarcraft3 +set vid_native 0 +set vid_fullscreen 0 \
  +set com_cmdfile /tmp/oww-setup/cmd
echo screenshot > /tmp/oww-setup/cmd                                  # capture the setup screen
echo 'setup_pick /path/to/Warcraft III' > /tmp/oww-setup/cmd          # as if picked; continues into the menu
echo setup_quit > /tmp/oww-setup/cmd                                  # as if Quit was pressed
```

`make test-commands` covers the detector (`wc3data.*`: letter case, versions, Reforged, empty folders).

# RecompLauncher

[RecompLauncher](https://recomplauncher.com) installs, updates and starts recomps and engine reimplementations from
their GitHub releases. Open Work Work works with it through `recomplauncher.json` at the repository's root, written
to RecompLauncher's standard ([ADD-SUPPORT.md](https://github.com/elripalda/RecompLauncher/blob/main/docs/ADD-SUPPORT.md),
[DEVELOPERS.md](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md)) and checked against its
[schema](https://recomplauncher.com/schema/recomplauncher.json).

## What the player gets

- **Easy Setup.** The player picks their Warcraft III folder; the launcher checks it holds `War3.mpq`, runs the
  setup step (`-prepare`), and starts the game with `-data <folder>`, straight past Open Work Work's own launcher
  ([when it opens](first-run-setup.md#when-it-opens)).
- **Setup Step (`-prepare`).** Runs without a window (`common/wc3prepare.c`) before the first Play and after updates:
  verifies every present classic archive (`War3.mpq`, `War3Local.mpq`, `War3x.mpq`, `War3xLocal.mpq`, `War3Patch.mpq`)
  end-to-end (MPQ header, on-disk length, hash/block tables, and decompressed core game files), creates `{data}/Maps`
  and `{data}/saves` so the folder buttons work right away, and writes `{data}/prepared.txt`. A Reforged, truncated,
  missing-locale, half-copied Frozen Throne, or corrupt folder prints `wrong-input game <reason>` and exits 1 so Easy
  Setup reopens the folder picker with a plain explanation. When a new release re-runs the step and the copy has not
  changed, `{data}/prepared.txt` matches and it prints `progress 1 Already built` and exits 0 immediately.
- **Two games in one release** (`games`): Warcraft III: Reign of Chaos (`warcraftiiireign`, `-roc`) and Warcraft III:
  The Frozen Throne (`warcraftiiithefr`, `-tft`), each with its own tile and play time, sharing the one folder, the
  setup step and the saves. Without `-roc` or `-tft` a `-data` start plays Reign of Chaos, so each game's argument
  stands in for the edition the skipped launcher remembers. The launcher adds a game's `args` after `start.args` and
  the settings', and the game takes the last of `-roc`/`-tft` (`Cvar_ApplyBooleanCommandLineFlag`, `common/cvar.c`),
  so an edition setting beside the list could never change anything; the list replaced it. `start.args` ends with
  `-tft`, which each game's own argument overrides, so launchers older than 0.90 Beta 36, which skip the list and show
  one tile, play The Frozen Throne as before. The ids are the ones recomplauncher.com lists: keep them, as installs,
  saves and play time are keyed by them.
- **Saves backed up and synced:** `{data}/saves` (every save and campaign workspace), `{data}/profiles.txt` and
  `{data}/config.cfg`, in that order. Backups and cloud saves match entries by position, so a later move keeps the
  number and order ([Moving to `{data}`](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md#moving-to-data)).
- **Open Maps Folder** and **Open Saves Folder** buttons: `{data}/Maps` is where custom maps go and where the
  [map browser](map-browser.md) downloads to.

## What the game does under it

RecompLauncher sets these in every game it starts:

| Variable | Open Work Work |
|---|---|
| `RECOMPLAUNCHER_DATA` | The writable home (`fs_homepath`): config.cfg, saves, profiles, rejoin tokens, `Maps/` and `cache/` all go there instead of `~/.local/share/warcraft-3` or `%APPDATA%\warcraft-3` (`Sys_ResolveHomeDirectory`, `common/main.c`). A folder that cannot be created logs one line and the game keeps its settings beside itself, as a copy with no home does ([runtime](architecture/runtime.md)) |
| `RECOMPLAUNCHER=1` | The game's own updater is off (`UPD_LauncherManaged`, `common/update.c`): no look at the start, `update_check` refuses, `update_install` says "RecompLauncher updates it", and a release staged before is not put in place ([updates](updates.md#what-the-player-sees), "When nothing looks") |

`{data}` is `recompdata` inside the install; the launcher makes it before the game starts. `{data}/cache` holds the
map browser's previews, which backups leave out by design.

## Where the file ships

RecompLauncher reads `recomplauncher.json` from inside the AppImage first, then from the top of the release's zip or
tarball. `dist-scripts/linux/package.sh` copies it into both the Linux tarball and the AppImage root,
`dist-scripts/windows/package.sh` copies it into the top of the Windows zip (and `dist-scripts/windows/installer.nsi`
removes it on uninstall), and `dist-scripts/macos/package.sh` copies it beside `Open Work Work.app` at the top of the
macOS zip. `UPD_SafeEntry` (`common/update_apply.c`, shipped since 0.5.0) accepts a top-level `recomplauncher.json` so
copies at 0.5.0 and later keep updating cleanly.

The launcher picks a release file by the system and processor words in its name: `open-work-work-X.Y.Z-windows-x64.zip`
on Windows, the AppImage on Linux, and `open-work-work-X.Y.Z-macos-arm64.zip` on Apple Silicon macOS (over the `.dmg`).
The installer, `Open-Work-Work-X.Y.Z-Setup.exe`, has neither word on purpose, and the FFmpeg source has `source` in its
name, which the launcher skips. `system.linux.glibc` is 2.35 because the Linux files are built in `ubuntu:22.04`
([the Linux build](releasing.md#the-linux-build)); `system.macos.version` is `13.0` (OpenGL 3.2 Core).

## Checking it

```sh
python3 -c "import json,jsonschema,urllib.request; jsonschema.validate(json.load(open('recomplauncher.json')), json.load(urllib.request.urlopen('https://recomplauncher.com/schema/recomplauncher.json')))"
make test-update   # update.archive_may_carry_the_recomplauncher_manifest_beside_the_program, update.a_copy_recomplauncher_started_does_not_update_itself
tools/oww.py test commands 'wc3prepare.*'
```

A setup step and start as the launcher makes them, with a throwaway data folder:

```sh
RECOMPLAUNCHER=1 RECOMPLAUNCHER_DATA=/tmp/rl/recompdata build/bin/openwarcraft3 -prepare -data "$(cat .wc3data)"
RECOMPLAUNCHER=1 RECOMPLAUNCHER_DATA=/tmp/rl/recompdata build/bin/openwarcraft3 -data "$(cat .wc3data)" -tft +com_frame_limit 200
```

The log says `update: no update check in a copy RecompLauncher keeps up to date`, and `config.cfg` lands in
`/tmp/rl/recompdata`. The launcher's own Developer tab (Settings, Developers, Add a build) checks the file against a
local build.

## Not done

- **No log file:** the game logs to stderr only, so a RecompLauncher crash report has no `.log` to attach.

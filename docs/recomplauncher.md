# RecompLauncher

[RecompLauncher](https://recomplauncher.com) installs, updates and starts recomps and engine reimplementations from
their GitHub releases. Open Work Work works with it through `recomplauncher.json` at the repository's root, written
to RecompLauncher's standard ([ADD-SUPPORT.md](https://github.com/elripalda/RecompLauncher/blob/main/docs/ADD-SUPPORT.md),
[DEVELOPERS.md](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md)) and checked against its
[schema](https://recomplauncher.com/schema/recomplauncher.json).

## What the player gets

- **Easy Setup.** The player picks their Warcraft III folder; the launcher checks it holds `War3.mpq` and starts the
  game with `-data <folder>`, straight past Open Work Work's own launcher ([when it opens](first-run-setup.md#when-it-opens)).
- **Edition** on the game's page: The Frozen Throne (`-tft`, the default) or Reign of Chaos (`-roc`). Without one of
  them a `-data` start plays Reign of Chaos, so the setting stands in for the edition the skipped launcher remembers.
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
tarball. `dist-scripts/linux/package.sh` copies it to the AppImage's root. On Linux the launcher installs the
AppImage (unpacked, started through `AppRun` with `APPIMAGE` unset), so Linux players have it from the first release
with this change.

**Not in the zip and tarball yet.** Every copy's updater refuses an archive with a top-level file other than an
`.exe` or `.dll` (`UPD_SafeEntry`, `common/update_apply.c`), so a zip carrying the file would stop every copy at 0.4.1
or older from updating. `UPD_SafeEntry` now accepts a top-level `recomplauncher.json`; the archives carry it from the
release after the one that ships that rule (owner decision, 2026-12-08). Until then a Windows install from
RecompLauncher has no file of its own.

## Checking it

```sh
python3 -c "import json,jsonschema,urllib.request; jsonschema.validate(json.load(open('recomplauncher.json')), json.load(urllib.request.urlopen('https://recomplauncher.com/schema/recomplauncher.json')))"
make test-update   # update.archive_may_carry_the_recomplauncher_manifest_beside_the_program, update.a_copy_recomplauncher_started_does_not_update_itself
```

A start as the launcher makes it, with a throwaway data folder:

```sh
RECOMPLAUNCHER=1 RECOMPLAUNCHER_DATA=/tmp/rl/recompdata build/bin/openwarcraft3 -data "$(cat .wc3data)" -tft +com_frame_limit 200
```

The log says `update: no update check in a copy RecompLauncher keeps up to date`, and `config.cfg` lands in
`/tmp/rl/recompdata`. The launcher's own Developer tab (Settings, Developers, Add a build) checks the file against a
local build.

## Not done

- **Release file names** carry no version (`open-work-work-windows-x64.zip`): the game's updater builds each download's
  address from these fixed names ([update.json](updates.md#the-releases-updatejson)), so they stay.
- **The Windows installer** (`Open-Work-Work-Setup.exe`) sits beside the zip; RecompLauncher never runs installers
  and picks the `windows-x64` zip.
- **`system.linux.glibc` is 2.39**, the glibc of the `ubuntu-24.04` runner `release.yml` builds on. RecompLauncher
  asks for a build on an older system (`ubuntu:22.04` or the Steam Runtime's `sniper`) so it runs on more PCs.
- **No log file:** the game logs to stderr only, so a RecompLauncher crash report has no `.log` to attach.

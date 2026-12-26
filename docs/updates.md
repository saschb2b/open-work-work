# The game's own updates

A LAN game needs every player on the same network protocol, and players on Linux, Windows and the Steam Deck rarely
update at the same time. A release build therefore looks for a newer release at each start and, with one press,
downloads it, checks it and puts it in place. The release side (what a release publishes) is in
[GitHub Releases](releasing.md).

## What the player sees

Updates live in the launcher every start shows ([the launcher](first-run-setup.md#the-page)); the main menu and the
game show nothing about them (owner decision, 2026-12-02, [editor.md](editor.md)). Passive states stay quiet in the
left-rail footer alongside the installed version, while actionable states elevate to a full-width glass banner above
What's New:

- **Newest.** `v0.5.0 · Up to date` in the rail footer; a subtle **Check** action (`F5`) looks again.
- **The offer.** Banner: "Open Work Work 0.6.0 is available" (or "Open Work Work 0.6.0 is available — required for LAN
  play" when the network protocol differs). **Update** downloads this platform's file. Who does not update reads why in
  the LAN list ([games of another version](architecture/lan-versions.md)).
- **The download.** Banner: "Downloading Open Work Work 0.6.0 — 42%", with an integrated progress bar. Play still works;
  the download goes on in the background.
- **Ready.** Banner: "Open Work Work 0.6.0 is ready — restart to apply." **Restart** quits and opens the launcher again
  (`-launcher`, so **Start the game directly** runs no game then), which puts the new version in place first. Play leaves it for the next start.
- **A failure** (offline during the download, a file that does not match the release, a file another running copy
  holds, a staged release that could not be moved in) shows "Update failed: …" in the banner, with **Try Again** where
  the release is known.
- **A copy that cannot update itself** (a Flatpak, a read-only folder, settings kept beside the game, a folder that
  is not a release's) says why in the banner, and **Releases** opens github.com/saschb2b/open-work-work/releases.
- **What's New** shows the installed release's bundled notes (`share/warcraft-3/release-notes.json`) right away and
  previews a newer release's [highlights and changes by topic](#whats-new) when the check finishes.
  **Release Notes** opens its page.

Mouse, keyboard and controller reach these buttons like the rest of the page, so Steam Deck Game Mode needs no
keyboard. Updating never waits for the game's files: the look starts whatever the install, and while the install
chooser covers the page (the first start, a folder that moved, **Change Folder**) the banner shows in the chooser too,
above its list, with the same button ([the chooser](first-run-setup.md#the-chooser)). A fix to the data import can so
be installed, and restarted into, before a folder is chosen; `F5` there searches again and looks for an update. With **Start the game directly** the launcher looks while it is minimized and comes up after the game, once
for each release ([how](first-run-setup.md#start-the-game-directly)). A start that goes past the launcher (`-play`,
`+map`, `-data`) still looks; `update_status` prints what it found, and the next start's launcher offers it.

Offline, or when GitHub does not answer within 10 seconds, the footer reads `vX.Y.Z · Offline` with **Check**, the
bundled changelog stays visible in What's New, and the log has one `update:` line.

| Console | Does |
| --- | --- |
| `update_status` | Prints the state, this build's and the release's version, the download's percent and any error |
| `update_check` | Looks now, past the hour-long cache (also in a copy with `cl_update_check 0`) |
| `update_install` | Downloads and stages the release found |
| `update_restart` | Quits and starts again, putting a staged release in place |

**Turning it off:** toggle **Check for updates** in the launcher's Settings, or set `seta cl_update_check 0` in the
console or `config.cfg` (default `1`). The rail footer then reads `vX.Y.Z · Updates off`, What's New still displays
the installed release's bundled notes, and **Check** (`F5`) still looks once on demand.

**When nothing looks:** a copy RecompLauncher started (`RECOMPLAUNCHER=1`: the launcher installs every release, so
not even `update_check` looks and a staged release is left in `.oww-update`, [RecompLauncher](recomplauncher.md)),
a dev build (version `dev`) without `OWW_UPDATE_FEED`, a dedicated server,
`cl_update_check 0`, a scripted run (`com_frame_limit` above zero, unless `OWW_UPDATE_FEED` is set), a Linux system
without libcurl, a platform the release has no file for. A dev build has no release version to compare, so with a
feed it reads only the news and says "A development build: it does not update itself."

If a Windows update to 0.17.0 stopped at `cannot unpack share/warcraft-3/release/4.jpg`, press **F5** in the
launcher to refresh the offer. Once What's New shows 0.17.1 or later, choose **Update** or **Try Again**, then
**Restart**. Try Again alone can reuse the 0.17.0 download. A failed unpack leaves the installed game in place.

## The release's update.json

The release workflow writes `update.json` with [tools/update_manifest.py](https://github.com/saschb2b/open-work-work/blob/dev/tools/update_manifest.py)
and attaches it to every release, so `https://github.com/saschb2b/open-work-work/releases/latest/download/update.json`
is always the newest release's. That address is GitHub's download redirect, not its API, which limits a machine to
60 calls an hour. GitHub's "latest" skips drafts and pre-releases.

```json
{
  "version": "0.2.0",
  "tag": "v0.2.0",
  "protocol": 28,
  "notes": "https://github.com/saschb2b/open-work-work/releases/tag/v0.2.0",
  "title": "One file to start, on Windows, Linux and the Steam Deck",
  "entries": [
    "One download that starts the game, on Windows and Linux",
    "Windows finds Battle.net's Warcraft III (Legacy) by itself"
  ],
  "files": {
    "linux-x86_64": { "name": "open-work-work-0.2.0-linux-x86_64.tar.gz", "size": 61234567, "sha256": "..." },
    "linux-x86_64-appimage": { "name": "Open-Work-Work-0.2.0-x86_64.AppImage", "size": 65000000, "sha256": "..." },
    "windows-x64": { "name": "open-work-work-0.2.0-windows-x64.zip", "size": 70000000, "sha256": "..." }
  }
}
```

The keys under `files` are `UPD_PLATFORM` and `UPD_PLATFORM_APPIMAGE` in `common/update.h`, picked by
`UPD_PlatformKey`: a copy run from the AppImage asks for the AppImage, every other copy for its platform's archive (a
copy installed by `Open-Work-Work-X.Y.Z-Setup.exe` too: the installer is no update). Each `name` carries its
release's version (since 0.4.2; before, the names were fixed), and a copy downloads whatever name update.json gives,
so the names may change from one release to the next. Old copies ignore keys they do not
know, so a new key costs them nothing. `protocol` is
`BZ_PROTOCOL_VERSION` from `common/net.h` at the tag. update.json holds no address: the game builds
`https://github.com/saschb2b/open-work-work/releases/download/<tag>/<name>` itself and refuses a name that is more
than one plain path segment. The cached copy lives in the install's `.oww-update/update.json` and answers later
starts for an hour.

### What's New

`tools/update_manifest.py` reads [the release page](releases/overview.md) once for each output. Older launchers
use `title` (the centred heading) and `entries` (the `###` headings). Since 0.11 only highlights have those headings.
Stopping there lost both the explanations and the folded changes. A page with a Highlights section now supplies
these optional plain-text fields as well.

- `intro` and `notice` carry the opening pitch and compatibility note.
- `details` holds one paragraph per heading, in the same order as `entries`.
- `sections` holds a title and an array of changes for each folded area and for Fixes. The counts come from the
  non-empty rows, so editing a summary's printed count cannot hide changes.

Without a page, the tool uses the first sentence and bold leads from `CHANGELOG.md`. A tag with neither gets a
warning and no news. Both outputs must fit the existing 64 KiB reader, including the download metadata in
`update.json`. The generator fails before publishing an oversized file.

`make install-share` runs the tool with `--bundle` to write `share/warcraft-3/release-notes.json` and numbered
`release/<index>.jpg` files beside it. Only local pictures from `docs/images/<tag>/` qualify. Bit zero of
`pictures` means the first highlight has a screenshot, and so on. The launcher ignores that field in online
feeds. A check for the installed tag keeps the illustrated copy. A newer release can be previewed as text
without fetching images. `CL_UpdateNews` copies the snapshot under the updater lock only when its serial changes.

`UPD_ParseNews` decodes both files independently of `UPD_ParseManifest`, so a malformed story cannot block a
download. It decodes JSON escapes to UTF-8, rejects broken strings and embedded NULs, and shortens text at a
whole character. Buffers hold 192 bytes per short line and 1024 per paragraph. It keeps 16 highlights and
counts any extra headings for the footer. The topic index allows 10 groups and 384 rows in total. **Release
Notes** opens the GitHub release URL built from the validated tag by `UPD_NotesUrl`.

## How it works

| Path | Contents |
| --- | --- |
| `common/update.h`, `common/update.c` | Release versions (`X.Y.Z` only), the host allowlist, update.json's reader and its news reader, the asset and notes addresses, SHA-256 |
| `common/update_apply.c` | The `.tar.gz` (Linux) and `.zip` (Windows) readers on zlib, the entries a release may hold, staging, and the move into the install with rollback |
| `client/cl_http.c` | HTTPS GET: libcurl on Linux, WinHTTP on Windows, redirects followed by hand |
| `client/cl_update.c` | The cvar and commands, the start's look and the download on a thread, the state and news the launcher reads (`CL_UpdateStatus`, `CL_UpdateNews`) |
| `client/cl_launcher.c` | The Update row (`CL_LauncherUpdateView`), its button (`CL_LauncherUpdateAction`) and input routing |
| `client/cl_setup.c` | The same banner and button in the install chooser (`CL_SetupDrawUpdate`), in its focus order |
| `client/cl_launcher_news.c` | What's New, its highlights, picture viewer, topic index and page breaks |
| `common/main.c` | `-version`, `Sys_ApplyStagedUpdate` before `Com_Init`, `Sys_Relaunch` for Restart |
| `tools/update_manifest.py` | update.json from the release's files, and its news from the release's notes (`tools/release_notes.py`) |

1. **The look.** The launcher calls `CL_UpdateInitDeferred` to register cvars/commands and load bundled release notes
   immediately, then staggers startup subsystems one per frame after frame 1 has presented and frame 2 has pumped
   initial OS messages (controllers with `SDL_HINT_JOYSTICK_THREAD=1` on Windows and deduplicated opens, audio device
   opening, `CL_UpdateStartPending`, and `CL_StatsStartPending` on separate frames) so WinHTTP/TLS DLL loads never
   contend with startup on the Windows loader lock and the window stays responsive while `Checking...` is shown
   (`CL_Init` calls `CL_UpdateInit` directly when the launcher was skipped). The worker thread probes install
   writability (`CL_UpdateCheckInstall`) off the main thread, reads update.json (cache, `OWW_UPDATE_FEED`, or GitHub
   over a single reused HTTP session across redirects with a 5-second connect and 10-second total limit enforced on
   both Linux and Windows), parses it with `UPD_ParseManifest` and `UPD_ParseNews` and compares the release with
   `BZ_VERSION`. Every failure is one `update:` line on stderr and one line in the launcher. On close,
   `CL_UpdateCancel` signals the update thread before `CL_StatisticsShutdown` (which uses a 500 ms bounded wait on a
   detached worker) and audio teardown so both network workers stop in parallel.
2. **The download.** `update_install` streams the file to `<root>/.oww-update/<name>.part` (no total time limit;
   30 seconds without a byte stops it), checks its size and SHA-256 against update.json (`UPD_VerifyFile`), and
   unpacks it into `<root>/.oww-update/staged` (`UPD_Stage`), then writes `.oww-update/ready` with the version. The
   archive is refused before anything is written when an entry has `..`, an absolute or drive path, a link, or
   lies outside `bin/`, `lib/`, `share/`, `licenses/` and top-level `.exe`/`.dll` files; a staged release must hold
   the executable. The download is deleted once unpacked.
3. **The next start.** `Sys_ApplyStagedUpdate` runs before anything is loaded. A staged release newer than this
   build is moved over the install file by file; each file it replaces goes to `.oww-update/old/` (Windows can move
   a running executable or DLL, not delete it). If one move fails (another copy of the game holds a file), every
   moved file goes back, the staged release stays for the next start, and the launcher shows why. A staged release
   no newer than the build is removed. The next start removes `old/`.
4. **Starting the new version.** The game starts `<root>/<UPD_EXE_REL>` again with its arguments: on Linux with
   `execv`, so the process stays the same and Steam's Game Mode keeps the game; on Windows with `CreateProcessW`.
   The root is found once at the start: after the move, the system names the moved-aside file as the running one.

The install's root is the folder above `bin/` on Linux and the executable's folder on Windows (`CL_UpdateRoot`);
the installer puts it at `%LOCALAPPDATA%\Programs\Open Work Work`, which needs no administrator to write, and its
`uninstall.exe` stays there through every update.
Only files the release has are replaced; nothing is deleted. Warcraft III's archives (a Windows copy may sit in the
Warcraft III folder), maps, and the player's `config.cfg`, saves and downloaded maps in `~/.local/share/warcraft-3/`
or `%APPDATA%\warcraft-3\` are never written. A copy with no writable home keeps its settings in
`share/warcraft-3/`, which a release replaces, so such a copy does not update itself.

### An AppImage

Run from `Open-Work-Work-X.Y.Z-x86_64.AppImage`, the game's root is the AppImage's read-only mount, so it updates the file
itself. `CL_UpdateAppImage` reads the AppImage runtime's `APPIMAGE` (the file) and `APPDIR` (its mount), and counts
only when the executable lies in that mount, so a game started from another AppImage's shell is not taken for one.
Such a copy:

- asks update.json for `linux-x86_64-appimage`, and keeps no cached update.json (its mount is read-only, its
  folder the player's);
- can update when the AppImage's folder is writable (`~/Applications`, `~/Downloads`, the Deck's home); otherwise
  the launcher offers the releases page;
- downloads to `<AppImage>.part` beside it, checks size and SHA-256, and `UPD_ReplaceFile` makes it executable and
  renames it over the AppImage: one step, so a failure leaves the old file whole. The running game keeps the old
  file open and goes on. The file keeps the name it was downloaded with, version and all, so a Steam shortcut or a
  desktop entry pointing at it still works;
- stages nothing, so the next start has nothing to apply. **Restart** `execv`s the AppImage again, and the
  runtime mounts the new one.

AppImage tools update the same file without the game. `dist-scripts/linux/package.sh` writes the update information
`gh-releases-zsync|saschb2b|open-work-work|latest|Open-Work-Work-*-x86_64.AppImage.zsync` into the runtime's
`.upd_info` section (at its offset in the file, as `appimagetool -u` would; the build has no appimagetool) and runs
`zsyncmake` on the finished AppImage, so each release carries `Open-Work-Work-X.Y.Z-x86_64.AppImage.zsync` beside it.
`./Open-Work-Work-X.Y.Z-x86_64.AppImage --appimage-updateinformation` prints the string; AppImageUpdate, AppImageLauncher
and Gear Lever read it and download only the changed blocks. The AppImage catalog's test asks for it.

### HTTPS

Neither client follows a redirect by itself. Every hop is checked by `UPD_UrlAllowed`: HTTPS on the default port,
no user info, and the host one of `github.com`, `objects.githubusercontent.com` (GitHub's release storage until 2025)
or `release-assets.githubusercontent.com` (since). A release download takes two hops from github.com; `latest/download`
takes three. Certificates are the system's. The request sends the User-Agent
`OpenWorkWork/<version> (+https://github.com/saschb2b/open-work-work)` and nothing else. The same client serves the
[map browser](map-browser.md) with its own list of hosts.

- **Linux:** libcurl, loaded at the first request as `libcurl.so.4` or `libcurl-gnutls.so.4`. The build needs no
  curl headers or library; SteamOS and the usual desktop distributions have it. Without it the game logs that and
  never looks.
- **Windows:** Asynchronous WinHTTP (`-lwinhttp`, `WINHTTP_FLAG_ASYNC`) with per-user automatic proxy
  (`WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY`, falling back to `WINHTTP_ACCESS_TYPE_DEFAULT_PROXY` on older Windows/Wine).
  Each async phase (`WinHttpSendRequest`, `WinHttpReceiveResponse`, `WinHttpReadData`) polls `req->cancel` and the
  shared `HTTP_WaitBudgetMs` hop/stall deadline every 25 ms and closes the request handle on cancel or timeout with a
  reference-counted async context released on `WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING`, so closing the launcher or
  clicking Restart while a check is in flight never stalls shutdown.

### The version

The Makefile's `OWW_VERSION` is `X.Y.Z` when `HEAD` is exactly at a tag `vX.Y.Z`, else `dev`; the release workflow
passes it explicitly. It becomes `BZ_VERSION` in the game executable (a change rebuilds it through
`build/bin/.version`). `openwarcraft3 -version` prints it and exits; the log's first line and the console's
greeting show it, and the menu library gets it as `mi.version` for the main menu's bottom-right corner, where retail
prints its build ([main-menu version text](ui-authoring.md#main-menu-version-text)).

## Testing

The Windows ZIP for 0.17.0 passed a standard CRC check but failed in the 0.16.0 launcher at
`share/warcraft-3/release/4.jpg`. Its third 64 KiB input chunk produced exactly 64 KiB of output and
consumed the last byte of input. Calling `inflate` again before refilling returned `Z_BUF_ERROR`.
`upd_unzip_entry` now refills first when more compressed bytes remain. It still requires the stream's end
marker, the expected size and the correct CRC. `python3 tools/oww.py test update 'update.zip*'` exercises
this boundary with fixed Huffman literals and rejects the same stream with its final byte missing.

An installed launcher has to read the update before it can benefit from that fix. The Windows package stores
JPEGs without a second layer of compression. Before promotion the publisher runs
`bash dist-scripts/windows/check_update.sh dist/open-work-work-X.Y.Z-windows-x64.zip` on Linux from a
checkout with tags. It compiles the original reader from `v0.16.0` (also shipped in 0.17.0) and the current
reader, unpacks the same ZIP with each and compares their output. The original 0.17.0 ZIP reproduces the failure.

- `make test-update`: versions, the host allowlist, update.json and its refusals, the news (escapes, whole
  characters, broken text refused), SHA-256's known answers, the archive readers, the entries a release may hold,
  staging, the move into a made-up install (Warcraft III's files, a map and the player's config untouched), a
  discarded older stage and a failed move put back.
- `make test-update-manifest`: the tool's update.json from made-up files, its refusals, the news from a notes page,
  from the CHANGELOG and from neither, picture selection, size limits and platform keys against `common/update.h`, the workflow and
  the C test.
- `make test-commands`: `launcher.update_row_follows_the_updater` checks every state's line and button;
  `launcher.whats_new_comes_from_update_json` reads a local feed through the real launcher, opens Release Notes and
  looks again with Check Now; `launcher.frame_one_skips_blocking_post_init_and_staggers_startup`,
  `launcher.statistics_shutdown_cancels_promptly_and_bounds_stuck_network`,
  `launcher.http_wait_budget_enforces_cancel_poll_and_deadlines`, and
  `launcher.manual_f5_ignores_key_repeat_and_refreshes_nonblocking` cover staggered startup, non-blocking F5 refresh,
  async deadline budgets, and bounded shutdown. The `launcher.release_reader*` tests browse highlights and topics,
  page with the keyboard and mouse, go back by controller and refresh the feed while reading.
  `launcher.chooser_*update*` start with no folder and install from the chooser by mouse (a download that fails keeps
  Try Again there), restart from it by D-pad and A, and look again with `F5`. Their build is a dev build, which
  never finds a newer release, so the commands suite compiles `client/cl_update.c` and that test with `BZ_TESTS`
  (`games/warcraft-3/commands.mk`), and `CL_UpdateTestState` puts the updater where a release build's look leaves it.
  Its release names no file and its root has no `.oww-update`, so the real download fails at once and writes nothing.
  `launcher.an_update_that_fails_at_once_says_so` lets the install thread finish before its starter goes on
  (`tests/test_thread_first.h`). "Downloading" was once set after the thread's start and then hid its failure for good
  ([#3284](https://github.com/saschb2b/open-work-work/issues/3284)), so `CL_UpdateStart` sets it before. A launcher test
  that times out prints its stage and the updater's state.

**End to end with a local feed.** `OWW_UPDATE_FEED=<folder>` reads `update.json` and the release file from a
folder instead of GitHub (and lets a `com_frame_limit` run look). This plays a whole update without a release:

```bash
. ~/Games/open-realm-deps/env.sh                       # or a normal build environment
make -j FFMPEG=1 OWW_VERSION=0.0.2 build                # the "new release"
mkdir -p /tmp/oww/feed /tmp/oww/pack/bin /tmp/oww/pack/lib
cp build/bin/openwarcraft3 /tmp/oww/pack/bin/ && cp -r build/lib/. /tmp/oww/pack/lib/ && cp -r build/share /tmp/oww/pack/
tar --format=ustar -czf /tmp/oww/feed/open-work-work-0.0.2-linux-x86_64.tar.gz -C /tmp/oww/pack .
echo placeholder > /tmp/oww/feed/open-work-work-0.0.2-windows-x64.zip
python3 tools/update_manifest.py v0.0.2 /tmp/oww/feed > /tmp/oww/feed/update.json
make -j FFMPEG=1 OWW_VERSION=0.0.1 build                # the installed copy: pack it the same way into /tmp/oww/install
OWW_UPDATE_FEED=/tmp/oww/feed XDG_DATA_HOME=/tmp/oww/home \
  /tmp/oww/install/bin/openwarcraft3 -launcher -data "$(cat .wc3data)" +set com_cmdfile /tmp/oww/cmd
```

The launcher offers 0.0.2. `echo update_install > /tmp/oww/cmd` does what **Update** does, `echo update_restart >
/tmp/oww/cmd` what **Restart** does, and `update_status` in the same file prints the state. The log shows
`update: v0.0.2 is out`, `is ready`, `installed the downloaded release, starting it`, the banner
`Open Work Work 0.0.2` and finally `0.0.2 is the newest release`.

Not covered by tests: WinHTTP against GitHub (a Windows or Wine run of a release build), and a controller on a Steam
Deck in Game Mode (the launcher's tests press controller buttons through SDL's event queue).

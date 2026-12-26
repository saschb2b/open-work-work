# Native Windows build

OpenWarcraft3 uses GNU Make and a GCC-style unity build. On Windows, use an
MSYS2 UCRT64 environment with these packages:

```sh
pacman -S --needed make \
  mingw-w64-ucrt-x86_64-gcc \
  mingw-w64-ucrt-x86_64-SDL2 \
  mingw-w64-ucrt-x86_64-zlib \
  mingw-w64-ucrt-x86_64-libepoxy
```

MinGW headers can define `near` and `far` as empty macros. Which files see them depends on the
unity shard’s include order. To reproduce a collision such as the one in `server/sv_routing.c`,
compile just the affected translation unit (`g_world.c` for routing) with `-Dnear= -Dfar=`.
Applying those flags to every shard also affects files that never see the Windows headers.

From PowerShell, `tools/build-windows.ps1` builds the native executable and
writes a runnable folder to `dist\windows` by default. Override `-MsysRoot`
and `-PackageDir` when MSYS2 or the package belongs in a different location.

## Day to day: `tools/oww.py`

Once MSYS2 is installed (the next section), nothing has to be run inside its shell. `tools/oww.py` finds MSYS2's
MINGW64 (`C:\msys64`, or `MSYS2_ROOT`) and runs make through it, from PowerShell, Git Bash or an MSYS2 shell alike:

```powershell
python tools\oww.py doctor                       # toolchain, game data, what is built
python tools\oww.py build check                  # every module through the compiler's front end: seconds
python tools\oww.py build                        # the debug build
python tools\oww.py test commands 'editor.*'     # one suite, only the matching tests
python tools\oww.py build release                # CI's -O2 -Werror build, in build\release
python tools\oww.py linux test-menu              # a Linux-only suite, in CI's image through Docker
```

`linux` needs Docker; it builds the image of `tools/ci/Dockerfile` (`open-work-work-ci`) on its first run. It
copies the checkout's tracked and new files (without the pictures of `docs/`) into a Docker volume of its own and
builds there, so the second run compiles only what changed and the Windows `build\` folder is never touched;
`--reset` empties the volume. A file is copied only when its content changed and gets the container's time then,
so an edit made while an earlier run was still compiling is rebuilt too. Run one `linux` command at a time in a
checkout: two would build in the same tree.

## Fresh machine, as CI builds it

CI and the release use MINGW64 with FFmpeg (movies and music), built from source by `dist-scripts/ffmpeg/build.sh`
because MSYS2's `mingw-w64-x86_64-ffmpeg` is a GPL build ([FFmpeg](releasing.md#ffmpeg)); for a local build that
ships nothing, that package works too. A fresh Windows 11 may have no `winget` (App
Installer not yet installed); MSYS2's self-extracting base archive needs nothing else. From PowerShell:

```powershell
gh release download 2026-11-20 -R msys2/msys2-installer -p 'msys2-base-x86_64-*.sfx.exe*'   # check the .sha256
.\msys2-base-x86_64-20261120.sfx.exe -y -oC:\                                              # makes C:\msys64
$env:MSYSTEM='MINGW64'; $env:CHERE_INVOKING='1'
C:\msys64\usr\bin\bash.exe -lc 'pacman -Syu --noconfirm'                                   # twice: core first
C:\msys64\usr\bin\bash.exe -lc 'pacman -S --needed --noconfirm make diffutils mingw-w64-x86_64-{gcc,SDL2,libepoxy,zlib,pkgconf,python}'
C:\msys64\usr\bin\bash.exe -lc 'bash dist-scripts/ffmpeg/build.sh'                         # the release's LGPL FFmpeg
C:\msys64\usr\bin\bash.exe -lc 'PKG_CONFIG_PATH=$PWD/build/ffmpeg/lib/pkgconfig make -j$(nproc) BUILD=release FFMPEG=1 WERROR=1 build'
C:\msys64\usr\bin\bash.exe -lc 'pacman -S --needed --noconfirm zip unzip mingw-w64-x86_64-nsis'  # to package
```

`build/bin/openwarcraft3.exe` then runs from the checkout with `build\lib` (the engine DLLs) and
`C:\msys64\mingw64\bin` on `PATH`; a folder that runs anywhere needs the bundling below. A first run that leaves your
own settings alone points `APPDATA` at an empty folder (the game keeps its config in `%APPDATA%\warcraft-3`):

```sh
PATH="$PWD/build/lib:/mingw64/bin:$PATH" APPDATA=/tmp/oww-appdata build/bin/openwarcraft3.exe \
  +set vid_fullscreen 0 +set com_cmdfile /tmp/oww-appdata/cmd                # then: echo screenshot > ...cmd
```

Make recognises Windows by the `OS=Windows_NT` environment variable, which
every Windows process inherits. A launcher that starts bash with a cleared
environment (for example `env.exe` from another shell) loses it; make then
treats the machine as an unknown Unix, names the library `build/lib/libshared`
without `.dll`, and the link fails with `undefined reference to 'WinMain'`.
Pass `OS=Windows_NT` to make in that case.

## Tests on Windows

`make test-windows` runs the suites that build with the Windows CI flags and
pass on Windows: `test-core`, `test-lan-share`, `test-commands`, `test-mpq-compression`,
`test-sound`, `test-mdx-texture`, `test-ui-canvas` and `test-renderer-fow`. The
`windows` job in [ci.yml](https://github.com/saschb2b/open-work-work/blob/dev/.github/workflows/ci.yml) runs
`make BUILD=release FFMPEG=1 WERROR=1 test-windows` after the release build
(MSYS2 MINGW64, the packages listed in that job) and uploads
`build/tests/junit/` as `junit-windows` when a suite fails. Any single suite
works the same way, e.g. `make test-commands`.

MSYS2 supplies SDL2 through sdl2-compat. With 2.32.76 on SDL 3.4.22 the round trip from
`SDL_PushEvent` to `SDL_PollEvent` loses a synthetic wheel's integer delta and crashes copying a synthetic
drop's missing file path. The launcher reader test delivers motion and wheel in order to `CL_LauncherEvent`.
The editor tests use `TE_Drop` to call the real event handler, then free the path just as the host does.
These are test input conventions. Keep the system event queue in the running application.

Windows has no RPATH, so the Makefile puts `build/lib` (`LIB_DIR`) first on
`PATH` for every recipe. Test binaries, fixture tools such as `mpqtool.exe`,
and `make run` find `libshared.dll` and the other engine DLLs without copying
them. A test binary started by hand needs the same:
`PATH="$PWD/build/lib:$PATH" build/bin/test_commands.exe`.

A release-tree binary needs its own folder first: `PATH="$PWD/build/release/lib:$PATH"
build/release/bin/openwarcraft3-tests.exe ...`. `tools/oww.py`'s environment puts the debug `build/lib` on `PATH`,
so `build/release/bin/openwarcraft3-tests.exe` started from it silently loads the debug `libgame-wc3-test.dll` and
`libjass.dll`; `[BENCH]` numbers taken that way measure the debug libraries (and an old one, if only the release
tree was rebuilt).

Tests run in source order, as on Linux. MinGW calls a module's constructors in
reverse, so `Test_Register` (`shared/test.c`) undoes that per module; see
[Test Framework](https://github.com/saschb2b/open-work-work/blob/dev/CONTRIBUTING.md#test-framework).

Two C runtime differences have failed Windows-only before; code and tests must not rely on the POSIX behaviour:

- `rename(temporary, target)` does not replace an existing `target`. Remove the target first (`client/cl_rejoin.c`,
  `client/cl_control_groups.c`) or use `MoveFileExA` with `MOVEFILE_REPLACE_EXISTING` (`g_save.c`). Saving control
  groups to a slot a second time once kept the first save's groups
  (`server_session.committed_control_groups_are_visible_to_the_next_command`).
- `dup2` returns 0 on success, not the new descriptor; test it against `-1`
  (`wc3_score.score_log_runtime_cvar_controls_output`).

The rest of `make test` does not pass on Windows yet (checked on MINGW64,
GCC 16):

| Suite | What stops it |
|---|---|
| `test-mdx-ui`, `test-renderer-view`, `test-gl-shader` | The tests `#define glDisable`, `glCreateShader` and other GL names for their mocks; libepoxy already defines them as macros, so the redefinition warns and `WERROR=1` fails (all three pass without it) |
| `test-mapsite`, `test-update` | `mkdir(path, mode)`: MinGW's `mkdir` takes one argument |
| `test-server-net` | includes `arpa/inet.h` |
| `test-music-mp3`, `test-mdx-geoset`, `test-renderer-font`, `test-renderer-frame` | link with `--gc-sections` and rely on ELF dropping unused functions; on PE their undefined references stay |
| `test-renderer-model` | `r_war3map.c`'s GL 1.x calls (`glEnable`, `glBlendFunc`) have no declaration in the test build |
| `test-menu` | `menu_fdf.map_list_double_click_matches_the_entry` crashes (exit 127), also run alone. Its tests share state, so running the rest by name prefix is no substitute: use the Linux CI image |
| `test-wc3-engine` | crashes (exit 127), e.g. `wc3_api.event_registry_indexes_reuse_slots_and_rebuild_from_live_handlers` run alone; `BUILD=release WERROR=1` also stops on `-Wstringop-truncation` in `t_api.c` |
| `test-client-camera`, `test-wc3-map-launch` | pass in a debug build, but need `libgame-wc3-test.dll`, which hits the `t_api.c` warning above under the CI flags |
| `test-windows-bundle`, `test-eos-release`, `test-linux-media-release`, `test-wc3-iso-import`, `test-render-harness` | Python and shell helpers that fail on Windows; not investigated |

The Python source audits (`test-menu-boundary`, `test-game-abi-boundary`, and
the like) read the same files on any platform and run in the Linux job.

## What a runnable Windows folder must contain

A clean Windows install has no MSYS2, and Windows resolves DLLs from the
executable directory, so the package must ship every third-party DLL beside
`openwarcraft3.exe`:

- the engine build outputs (`openwarcraft3.exe`, `build-windows/lib/*.dll`),
- the staged `build/share` tree (engine fonts plus per-game defaults),
- the full MinGW runtime closure: SDL2, zlib, libepoxy **plus** their
  transitive deps (e.g. `libgcc_s_seh-1.dll`, `libwinpthread-1.dll`).
  Copying only the three named DLLs is not enough; without the transitive
  ones the exe still fails to start.

Both packaging paths compute that closure with `ldd` instead of a hardcoded
list, so new third-party links are picked up automatically:

- `dist-scripts/windows/bundle_mingw_dlls.sh <dest> <binaries...>` — copies
  every `ldd`-resolved DLL under the MSYS2 environment prefix into `<dest>`,
  ignores system DLLs (`C:/Windows/...`), and fails loudly when a dependency
  is unresolved (`not found`) or a required DLL (`SDL2.dll`, zlib as
  `libz-1.dll` from MSYS2 zlib 1.4 or `zlib1.dll` from older packages,
  `libepoxy-0.dll`) is absent. That failure is the regression guard for
  issue #462: the release job breaks instead of shipping a zip that cannot
  start. `<dest>` may be a drive path (`G:/...`); the script converts it with
  `cygpath -u`, because its colon would split the `PATH` entry `ldd` needs to
  find the engine DLLs. `tests/test_windows_bundle.py` (`make
  test-windows-bundle`) covers both cases with a fake `ldd` on Linux.
- `tools/build-windows.ps1` calls that script for local packages;
  `dist-scripts/windows/package.sh` calls it for the release files below
  (MINGW64 runner packages `mingw-w64-x86_64-zlib` explicitly since the
  engine links `-lz`).

## Release files

`bash dist-scripts/windows/package.sh <version> <out>`, in MSYS2 MINGW64 after `make BUILD=release FFMPEG=1 build`
with `zip`, `unzip` and `mingw-w64-x86_64-nsis` installed, makes both Windows files of a release; CI's Windows job and
`release.yml` run it. It copies the exe, the engine DLLs (only `*.dll`: `build/lib` also holds build stamps), the
`share` tree and the MinGW closure into `build/package/windows`, then:

- zips it as `open-work-work-<version>-windows-x64.zip`, the file every Windows copy updates from
  ([updates](updates.md)), and checks each entry against the updater's rule (`UPD_SafeEntry`: under `bin/`, `lib/`,
  `share/`, `licenses/`, or a top-level `.exe`/`.dll`). The 0.1.0 zip had `.wc3-sc2api-build-config` at its top
  level; a 0.1.0 copy refuses such a zip ("holds .wc3-sc2api-build-config, which no release has"), and accepts the
  new one;
- builds `Open-Work-Work-<version>-Setup.exe`, the download, from `dist-scripts/windows/installer.nsi`. Its name
  leaves out `windows-x64` on purpose, so a launcher that picks a release file by system and processor
  ([RecompLauncher](recomplauncher.md)) takes the zip and never the installer.

### Installer

`Open-Work-Work-<version>-Setup.exe` (NSIS 3, LZMA, about 45 MB):

- installs for the current user into `%LOCALAPPDATA%\Programs\Open Work Work`, with no administrator prompt, so the
  game's own updater can replace its files there;
- shows the end-user license (`EULA.txt`, [why](architecture/epic-online-services.md#licensing-of-an-eos-release))
  and installs once it is accepted, then offers **Run Open Work Work** (checked) on its last page. Its pages follow the
  Windows display language among Warcraft III's locales (English as the fallback);
- adds `Open Work Work` shortcuts to the Start menu and the desktop, and an entry in Settings > Apps (`HKCU\...\
  Uninstall\OpenWorkWork`: name, icon, publisher, location, uninstaller). There is no `DisplayVersion`: the game
  updates itself in place, so the entry would keep the installer's version;
- makes replays (`.owr`) files of the game, with its icon, so a double click plays one
  ([opening a file](architecture/replays.md#opening-a-file)). The uninstaller takes the type back;
- removes the release's files of a copy already there before installing, so no DLL of an older release lingers, and
  leaves anything else in the folder alone;
- `uninstall.exe` removes the shortcuts, the entry and the release's files (`share`, `licenses`, `.oww-update`,
  `*.dll`, the exe), and the folder when it is empty: screenshots taken in the game stay, and so do the player's
  settings, saves and maps in `%APPDATA%\warcraft-3`.

`/S` installs or uninstalls silently, and `/D=<folder>` (the last argument) installs elsewhere. The setup is unsigned,
so Windows SmartScreen asks once ("More info", then "Run anyway") until it is signed.

Checked on Windows 11: a silent install, the installed copy started with a `PATH` of only `C:\Windows`, an update in
place from a local feed (`OWW_UPDATE_FEED`, [updates](updates.md#testing)) to a newer zip, and a silent uninstall
that leaves no file, shortcut or entry.

## Icon and program name

The folder picker returns UTF-8. On a Western ANSI code page, the two UTF-8 bytes for `ö` in a
folder name reach `FindFirstFileA` as two characters. The launcher can then report a missing
`War3.mpq` before opening the archive. The executable embeds a
[UTF-8 process manifest](https://learn.microsoft.com/en-us/windows/apps/design/globalizing/use-utf8-code-page)
for the launcher and game on Windows 10 version 1903 and later. Earlier Windows versions ignore this setting.
Run `make test-windows-bundle` to check the resource declaration. To verify on Windows with a non-UTF-8
system locale, select a valid Legacy folder under `C:\Spiele\Schön\`, restart, and launch TFT.
Repeat with an ASCII path and with a missing archive ([#2885](https://github.com/saschb2b/open-work-work/issues/2885)).

`dist-scripts/windows/openwarcraft3.rc` is compiled by `windres` (MinGW binutils) into
`build/bin/openwarcraft3-res.o` and linked into `openwarcraft3.exe` (`APP_RES` in `games/warcraft-3/game.mk`; the
link pipes C from stdin with `-x c`, so the object follows `-x none`). It holds:

- the icon `dist-scripts/windows/open-work-work.ico`. Explorer shows the exe's first icon, and SDL2 registers the
  same one as the window's and the taskbar's, so nothing calls `SDL_SetWindowIcon` on Windows. Without it the
  taskbar shows Windows' blank program icon;
- a version block: "Open Work Work" as FileDescription (Task Manager, the firewall prompt of the first LAN game,
  Properties) and `OWW_VERSION` as file and product version (`0.1.0` gives `0,1,0,0`; `dev` gives `0,0,0,0`).

The window title, "Open Work Work", is set by `R_CreateWindow` in `renderer/r_main.c`.

The icon is generated from `docs/images/open-work-work-icon.png` (a forged gold pickaxe and war-hammer crest with an
icy-blue arcane gem on brushed obsidian, 16 to 256 pixels). After the master art changes, regenerate the Windows `.ico`,
Linux `.png`, and shipped `share/open-work-work-icon.png` (needs Pillow) and commit the results:

```sh
python3 tools/make_app_icon.py
```

## Display scaling

At 125 to 200% Windows display scaling (the default on 1440p and 4K laptops) Windows renders a program that declares
no DPI awareness at a reduced size and stretches the finished frame, so everything looks soft.
`SDL_WINDOW_ALLOW_HIGHDPI` on the window (`R_CreateWindow`) does nothing on Windows by itself, and the installer's
`ManifestDPIAware` covers only the installer.

`common/main.c` sets `SDL_HINT_WINDOWS_DPI_SCALING` to `1` before the first `SDL_InitSubSystem(SDL_INIT_VIDEO)`
(the launcher's `CL_QueryDisplayBounds` is the earliest), so the game, the launcher and the editor, which are all
`openwarcraft3.exe`, become per-monitor DPI aware (v2, falling back to v1 or system awareness on older Windows) when
SDL's video starts. SDL 2.24 and later read it; MSYS2 ships 2.32.

With that hint SDL keeps every window size, display bound and mouse position in scaled points (a 1280x720 window
is 2560x1440 pixels at 200%) and `SDL_GL_GetDrawableSize` gives the real pixels, the way macOS behaves. Layout,
pointer mapping and the window's own title bar hit test stay in window coordinates and the renderer draws into the
drawable, so nothing changes size on screen. Two things work differently:

- **The desktop mode is in pixels, the window in points.** `SDL_GetDesktopDisplayMode` reports 3840x2160 for a 4K
  screen at 200%, which as a window size is twice the screen. `R_GetDesktopMode` (`renderer/r_main.c`) therefore
  takes the native window's size from `SDL_GetDisplayBounds`; `tests/test_renderer_window.c` holds it.
- **The editor's scale stays 1 on Windows**: its window is already in points, and its backend maps Nuklear's
  geometry to the larger drawable ([UI scale](editor/ui-scale.md)).

Why the hint and not a manifest with `<dpiAwareness>PerMonitorV2</dpiAwareness>` in `openwarcraft3.rc`: a manifest
alone makes SDL work in raw pixels, so every window size, the launcher's and the editor's layout would shrink to half
at 200% unless each read a scale of its own; the hint is needed for points either way, and with it a manifest adds
only awareness for the moments before SDL's video starts, when no window exists.

Confirming it needs a Windows machine: at 150% the log's `Drawable size` is 1.5 times the window's, text is sharp,
and clicks land on buttons in the launcher, the game's menus and the editor.

## Graphics and networking

The Windows renderer uses libepoxy for runtime OpenGL dispatch because the
system `opengl32.dll` directly exports only OpenGL 1.1. Networking uses Winsock
2 and retains the same loopback/UDP behavior as the POSIX implementation.

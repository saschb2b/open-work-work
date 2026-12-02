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

From PowerShell, `tools/build-windows.ps1` builds the native executable and
writes a runnable folder to `dist\windows` by default. Override `-MsysRoot`
and `-PackageDir` when MSYS2 or the package belongs in a different location.

## Fresh machine, as CI builds it

CI and the release use MINGW64 with FFmpeg (movies and music). A fresh Windows 11 may have no `winget` (App
Installer not yet installed); MSYS2's self-extracting base archive needs nothing else. From PowerShell:

```powershell
gh release download 2026-11-20 -R msys2/msys2-installer -p 'msys2-base-x86_64-*.sfx.exe*'   # check the .sha256
.\msys2-base-x86_64-20261120.sfx.exe -y -oC:\                                              # makes C:\msys64
$env:MSYSTEM='MINGW64'; $env:CHERE_INVOKING='1'
C:\msys64\usr\bin\bash.exe -lc 'pacman -Syu --noconfirm'                                   # twice: core first
C:\msys64\usr\bin\bash.exe -lc 'pacman -S --needed --noconfirm make diffutils mingw-w64-x86_64-{gcc,SDL2,libepoxy,zlib,ffmpeg,pkgconf,python}'
C:\msys64\usr\bin\bash.exe -lc 'make -j$(nproc) BUILD=release FFMPEG=1 WERROR=1 build'    # from the checkout
```

`build/bin/openwarcraft3.exe` then runs from the checkout with `build\lib` (the engine DLLs) and
`C:\msys64\mingw64\bin` on `PATH`; a folder that runs anywhere needs the bundling below. A first run that leaves your
own settings alone points `APPDATA` at an empty folder (the game keeps its config in `%APPDATA%\warcraft-3`):

```sh
PATH="$PWD/build/lib:/mingw64/bin:$PATH" APPDATA=/tmp/oww-appdata build/bin/openwarcraft3.exe \
  +set vid_fullscreen 0 +set com_cmdfile /tmp/oww-appdata/cmd                # then: echo screenshot > ...cmd
```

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
  `.github/workflows/release.yml` calls it for `open-work-work-windows-x64.zip`
  (MINGW64 runner packages `mingw-w64-x86_64-zlib` explicitly since the
  engine links `-lz`).

## Icon and program name

`dist-scripts/windows/openwarcraft3.rc` is compiled by `windres` (MinGW binutils) into
`build/bin/openwarcraft3-res.o` and linked into `openwarcraft3.exe` (`APP_RES` in `games/warcraft-3/game.mk`; the
link pipes C from stdin with `-x c`, so the object follows `-x none`). It holds:

- the icon `dist-scripts/windows/open-work-work.ico`. Explorer shows the exe's first icon, and SDL2 registers the
  same one as the window's and the taskbar's, so nothing calls `SDL_SetWindowIcon` on Windows. Without it the
  taskbar shows Windows' blank program icon;
- a version block: "Open Work Work" as FileDescription (Task Manager, the firewall prompt of the first LAN game,
  Properties) and `OWW_VERSION` as file and product version (`0.1.0` gives `0,1,0,0`; `dev` gives `0,0,0,0`).

The window title, "Open Work Work", is set by `R_CreateWindow` in `renderer/r_main.c`.

The icon is the castle emblem of `docs/images/openrealm.png`, white on the web icon's navy, 16 to 256 pixels.
After the logo changes, make it again (needs Pillow) and commit the result:

```sh
python3 tools/make_app_icon.py --png /tmp/icon.png   # writes dist-scripts/windows/open-work-work.ico
```

## Graphics and networking

The Windows renderer uses libepoxy for runtime OpenGL dispatch because the
system `opengl32.dll` directly exports only OpenGL 1.1. Networking uses Winsock
2 and retains the same loopback/UDP behavior as the POSIX implementation.

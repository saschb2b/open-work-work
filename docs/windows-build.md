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

Make recognises Windows by the `OS=Windows_NT` environment variable, which
every Windows process inherits. A launcher that starts bash with a cleared
environment (for example `env.exe` from another shell) loses it; make then
treats the machine as an unknown Unix, names the library `build/lib/libshared`
without `.dll`, and the link fails with `undefined reference to 'WinMain'`.
Pass `OS=Windows_NT` to make in that case.

## Tests on Windows

`make test-windows` runs the suites that build with the Windows CI flags and
pass on Windows: `test-core`, `test-commands`, `test-mpq-compression`,
`test-sound`, `test-mdx-texture` and `test-ui-canvas`. The
`windows` job in [ci.yml](https://github.com/saschb2b/open-work-work/blob/dev/.github/workflows/ci.yml) runs
`make BUILD=release FFMPEG=1 WERROR=1 test-windows` after the release build
(MSYS2 MINGW64, the packages listed in that job) and uploads
`build/tests/junit/` as `junit-windows` when a suite fails. Any single suite
works the same way, e.g. `make test-commands`.

Windows has no RPATH, so the Makefile puts `build/lib` (`LIB_DIR`) first on
`PATH` for every recipe. Test binaries, fixture tools such as `mpqtool.exe`,
and `make run` find `libshared.dll` and the other engine DLLs without copying
them. A test binary started by hand needs the same:
`PATH="$PWD/build/lib:$PATH" build/bin/test_commands.exe`.

Tests run in source order, as on Linux. MinGW calls a module's constructors in
reverse, so `Test_Register` (`shared/test.c`) undoes that per module; see
[Test Framework](https://github.com/saschb2b/open-work-work/blob/dev/CONTRIBUTING.md#test-framework).

The rest of `make test` does not pass on Windows yet (checked on MINGW64,
GCC 16):

| Suite | What stops it |
|---|---|
| `test-mdx-ui`, `test-renderer-view`, `test-gl-shader` | The tests `#define glDisable`, `glCreateShader` and other GL names for their mocks; libepoxy already defines them as macros, so the redefinition warns and `WERROR=1` fails (all three pass without it) |
| `test-mapsite`, `test-update` | `mkdir(path, mode)`: MinGW's `mkdir` takes one argument |
| `test-server-net` | includes `arpa/inet.h` |
| `test-music-mp3`, `test-mdx-geoset`, `test-renderer-font`, `test-renderer-frame` | link with `--gc-sections` and rely on ELF dropping unused functions; on PE their undefined references stay |
| `test-renderer-model` | `r_war3map.c`'s GL 1.x calls (`glEnable`, `glBlendFunc`) have no declaration in the test build |
| `test-menu` | `menu_fdf.map_list_double_click_matches_the_entry` crashes (exit 127), also run alone; `BUILD=release WERROR=1` also stops on a `-Wformat-truncation` in `test_menu_fdf.c` |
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
  `.github/workflows/release.yml` calls it for `open-work-work-windows-x64.zip`
  (MINGW64 runner packages `mingw-w64-x86_64-zlib` explicitly since the
  engine links `-lz`).

The Windows renderer uses libepoxy for runtime OpenGL dispatch because the
system `opengl32.dll` directly exports only OpenGL 1.1. Networking uses Winsock
2 and retains the same loopback/UDP behavior as the POSIX implementation.

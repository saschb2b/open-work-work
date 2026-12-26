# macOS Build and Packaging

Open Work Work builds natively on Apple Silicon (`arm64`) Macs running macOS 13.0 (Ventura) or newer using Xcode
Command Line Tools, OpenGL 3.2 Core (`GLSL=150` by default on Darwin), and SDL2.

## Quick local build (Homebrew)

Install the Xcode Command Line Tools and SDL2, then build from the repository root:

```sh
xcode-select --install
brew install sdl2
make -j"$(sysctl -n hw.ncpu)" build
```

Without `MACOS_DEPS`, `Makefile` picks up `/opt/homebrew` on Apple Silicon (`ARCH=arm64`) or `/usr/local` on Intel
(`ARCH=x86_64`). `GLSL` defaults to `150` on macOS, matching the forward-compatible OpenGL 3.2 Core context requested
in `renderer/r_main.c`.

To play with your Warcraft III 1.29.2 Legacy folder:

```sh
build/bin/openwarcraft3 -data /path/to/Warcraft\ III
```

## Self-contained release build (DMG and RecompLauncher zip)

CI (`release build (macOS)` in `.github/workflows/ci.yml`) and tagged releases (`.github/workflows/release.yml`) build
without linking Homebrew so the bundle runs on any Apple Silicon Mac without installing dependencies:

```sh
brew install cmake pkgconf
bash dist-scripts/macos/deps.sh        # builds pinned shared SDL2 2.32.10 into build/macos-deps
bash dist-scripts/ffmpeg/build.sh      # builds LGPL FFmpeg into build/ffmpeg and build/lib
MACOS_DEPS="$PWD/build/macos-deps" PKG_CONFIG_PATH="$PWD/build/ffmpeg/lib/pkgconfig" \
  make -j"$(sysctl -n hw.ncpu)" BUILD=release FFMPEG=1 WERROR=1 build
MACOS_DEPS="$PWD/build/macos-deps" bash dist-scripts/macos/package.sh dev dist
```

Setting `MACOS_DEPS` takes Homebrew off the compiler and linker search paths completely. SDL2 is built **shared**
(`libSDL2-2.0.0.dylib` with `@rpath` install name), not static, because `openwarcraft3`, `librenderer.dylib`,
`libgame.dylib` and `libeditor.dylib` all link `-lSDL2` and must share one SDL2 runtime and one set of Objective-C
classes.

`dist-scripts/macos/package.sh <version> <out>` builds `Open Work Work.app` and produces two release files:

- **`Open-Work-Work-<version>-macos-arm64.dmg`** — drag-to-Applications disk image for direct downloads, with
  `Open Work Work.app`, an `Applications` symlink and `Read me.txt`.
- **`open-work-work-<version>-macos-arm64.zip`** — `Open Work Work.app` and `recomplauncher.json` side by side at the
  top level, the layout [RecompLauncher](recomplauncher.md) expects for macOS releases.

### Bundle layout

```text
Open Work Work.app/
  Contents/
    Info.plist
    MacOS/openwarcraft3                  # LC_RPATH: @executable_path/../lib
    lib/                                 # engine modules, libeditor.dylib, libSDL2-2.0.0.dylib, LGPL FFmpeg, optional EOS
    Resources/
      icon.icns                          # built from dist-scripts/linux/open-work-work.png via sips + iconutil
      share/                             # read-only game defaults (SDL_GetBasePath() points to Contents/Resources/)
      licenses/                          # EULA.txt, SDL2.txt, ffmpeg/, optional EOS/
```

`Info.plist` also names replays (`.owr`) as the app's own files, so Finder opens them with it
([opening a file](architecture/replays.md#opening-a-file)).

Inside a `.app` bundle, `SDL_GetBasePath()` returns `Contents/Resources/`:

- `Sys_ResolveShareDirectory()` (`common/main.c`) finds `Contents/Resources/share/`.
- `CL_EditorLoad()` (`client/cl_editor_lib.c`) loads `Contents/lib/libeditor.dylib` via `../lib/`.
- `CL_ProcessExecutable()` (`client/cl_process.c`) uses `_NSGetExecutablePath()` so the launcher's **Play** and
  **Editor** buttons spawn `Contents/MacOS/openwarcraft3` rather than looking inside `Contents/Resources/`.
- `client/cl_http.c` loads macOS's system `/usr/lib/libcurl.4.dylib` for the in-game EpicWar map browser and news.

### Signing, verification and Gatekeeper

Before creating the `.zip` and `.dmg`, `package.sh` verifies every binary:

1. Rewrites all bundled dylib install names and cross-references to `@rpath/<name>` (with `@loader_path` rpath).
2. Ad-hoc signs every bundled `.dylib` and the app bundle (`codesign --force --deep --sign -`), then checks
   `codesign --verify --deep --strict`.
3. Runs `dist-scripts/ffmpeg/check_license.py` to refuse non-LGPL FFmpeg.
4. Audits `otool -L` on `openwarcraft3` and every bundled `.dylib` to ensure every reference points only to
   `/System/Library/`, `/usr/lib/`, or `@rpath/`.
5. Verifies the disk image with `hdiutil verify`.

Release builds are ad-hoc signed rather than Apple-notarized. On first launch from a direct `.dmg` download, macOS
Gatekeeper may prompt the player to allow the app under **System Settings -> Privacy & Security -> Open Anyway**, or
clear quarantine with `xattr -dr com.apple.quarantine "/Applications/Open Work Work.app"`.

## Running tests on macOS

```sh
MACOS_DEPS="$PWD/build/macos-deps" PKG_CONFIG_PATH="$PWD/build/ffmpeg/lib/pkgconfig" \
  make -j"$(sysctl -n hw.ncpu)" BUILD=release FFMPEG=1 WERROR=1 test-macos
```

`make test-macos` runs the unit suites verified on Apple Silicon in CI (`test-core`, `test-update`, `test-lan-share`,
`test-mapsite`, `test-commands`, `test-mpq-compression`, `test-sound`, `test-mdx-texture`, `test-ui-canvas`, `test-renderer-fow`, and
`test-macos-packaging`).

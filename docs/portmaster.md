# PortMaster (aarch64 Linux handhelds)

Open Work Work publishes ready-to-install PortMaster archives
(`Open-Work-Work-X.Y.Z-portmaster-aarch64.zip`) for 64-bit ARM Linux gaming handhelds
running PortMaster firmwares such as ArkOS, muOS, ROCKNIX, JELOS, and Knulli.
No retail game data is ever bundled; supply your own Warcraft III files.

## Installation

1. Download `Open-Work-Work-X.Y.Z-portmaster-aarch64.zip` from
   [GitHub Releases](https://github.com/saschb2b/open-work-work/releases/latest) or the
   [download page](https://saschb2b.github.io/open-work-work/download/#portmaster).
2. Extract the zip into your PortMaster `ports/` directory so `open-work-work.sh` sits
   next to the `open-work-work/` folder (or install the archive via PortMaster's
   **Install from ZIP**). The archive contains no symbolic links, so it extracts cleanly
   onto FAT32 and exFAT SD cards as well as ext4.
3. Supply your Warcraft III files in one of two ways:
   - **MPQ archives (recommended):** copy your Warcraft III 1.29.2 Legacy archives
     (`War3.mpq`, `War3Local.mpq`, and optionally `War3x.mpq`, `War3xLocal.mpq`, and the
     `Movies/` folder) into `ports/open-work-work/gamefiles/warcraft-3/`.
   - **Original ISO import:** copy your original Reign of Chaos (and optionally Frozen
     Throne) `.iso` images directly into `ports/open-work-work/gamefiles/`. On first launch
     `open-work-work.sh` runs the bundled native C tools (`isoextract.aarch64` and
     `wc3setup.aarch64`) to extract and verify the archives and movies before launching; see
     `dist-scripts/portmaster/WC3-ISO-IMPORT.md`.
4. Launch **Open Work Work** from PortMaster. Config, saves, and downloaded maps are kept
   under `ports/open-work-work/conf/warcraft-3/` via `XDG_DATA_HOME`, and launch logs are
   written to `ports/open-work-work/log.txt`.

## Controls

`open-work-work.sh` exports PortMaster's `SDL_GAMECONTROLLERCONFIG` directly to SDL2 and
runs `$GPTOKEYB "openwarcraft3.${DEVICE_ARCH}" &` in **exit-hotkey-only mode** (without a
`-c` key-mapping file) so PortMaster's device kill chord (typically **Select + Start**)
works while Open Work Work handles native SDL2
[gamepad controls](games/warcraft-3/gamepad-controls.md) without conflicting synthetic
mouse or keyboard events.

- `cl_gamepad_nintendo 1` is enabled in the launch command for Nintendo-labelled handheld
  ABXY layouts; set `seta cl_gamepad_nintendo "0"` in `conf/warcraft-3/config.cfg` on
  Xbox-labelled devices.
- Click the left stick (**L3**) in a match to toggle between centred cursor and free
  right-stick aim; hold **LT / L2** in free cursor mode for direct command-card shortcuts,
  or use **Y** for the ten-sector radial menu.

## Package layout

```text
open-work-work.sh
open-work-work/
  openwarcraft3.aarch64      Native GLES3 release engine (BZ_VERSION baked in)
  isoextract.aarch64         Native ISO 9660/Joliet importer tool
  wc3setup.aarch64           Native Setup.mpq archive extractor/verifier
  libs.aarch64/              Engine/game modules (libshared, libsheet, libjass,
                             librenderer, libgame, libmenu)
  ffmpeg.aarch64/            LGPL 2.1 FFmpeg SONAME runtime libraries (dereferenced)
  share/                     Built-in configs, fonts, and bundled release-notes.json
  gamefiles/warcraft-3/      User-supplied Warcraft III data folder (.gitkeep only)
  licenses/                  EULA.txt, open-work-work-LICENSE.txt,
                             ffmpeg/COPYING.LGPLv2.1, ffmpeg/SOURCE.txt
  port.json, gameinfo.xml, cover.png, README.md, WC3-ISO-IMPORT.md
```

## Build, glibc floor, and verification

PortMaster builds cross-compile inside `dist-scripts/portmaster/Dockerfile`, based on the
immutable `debian/eol:bullseye` snapshot (`crossbuild-essential-arm64`, glibc 2.31, SDL2
2.0.14). Cross-compiling on `x86_64` runs at native host speed without QEMU binfmt
emulation and links only against bullseye's older symbol versions.

- **Renderer and media:** built with `BUILD=release GL_BACKEND=gles3 MSAA=0 FFMPEG=1
  WERROR=1 OWW_VERSION=<version>`. FFmpeg is built from the same pinned upstream LGPL 2.1
  tarball as desktop releases (`dist-scripts/ffmpeg/build.sh` with
  `CROSS_PREFIX=aarch64-linux-gnu- FFMPEG_ARCH=aarch64`), so GitHub Releases' attached
  `ffmpeg-A.B.C-source.tar.xz` covers PortMaster as well ([FFmpeg](releasing.md#ffmpeg)).
- **Shared library boundary:** SDL2 (`libSDL2-2.0.so.0`), `libGLESv2.so.2`, `libz.so.1`,
  and libc/libm/libpthread are left to the handheld firmware so each CFW supplies its
  matched graphics and SDL2 stack. `openwarcraft3.aarch64` carries relative RUNPATH
  `$ORIGIN/libs.aarch64:$ORIGIN/ffmpeg.aarch64` and every bundled `.so` carries `$ORIGIN`.
- **Automated verification (`dist-scripts/portmaster/verify.py`):** every CI
  (`release build (PortMaster)`) and Release (`portmaster`) run verifies:
  1. Archive integrity (`testzip`), required entries, POSIX executable bits, zero symlinks,
     and absence of `*-test.so`, `libeditor.so`, or retail data files (`.mpq`, `.w3m`,
     `.w3x`, `.w3n`, `.iso`).
  2. Every executable and shared library is `ELF64` `AArch64` and requires at most
     **`GLIBC_2.30`** (observed maximum is `GLIBC_2.29`), compatible with ArkOS (glibc
     2.30) and all newer PortMaster CFWs.
  3. Every `NEEDED` library is either bundled inside the zip or in the PortMaster CFW
     allowlist (`libc`, `libm`, `libdl`, `libpthread`, `librt`, `libgcc_s`, `libz`,
     `libSDL2-2.0`, `libEGL`, `libGLESv2`).
  4. Under `qemu-aarch64`, `openwarcraft3.aarch64 -version` prints the exact release
     version and all five FFmpeg libraries report an `LGPL` license from their runtime
     `*_license()` functions.

Build and verify locally with Docker:

```sh
bash dist-scripts/portmaster/build.sh dev dist
make test-portmaster-build
```

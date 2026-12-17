#!/usr/bin/env bash
# Package a Windows build into the release's Windows files (docs/windows-build.md#release-files):
#   Open-Work-Work-<version>-Setup.exe        the download: a per-user installer (installer.nsi)
#   open-work-work-<version>-windows-x64.zip  what the game's own updater unpacks over a copy (docs/updates.md)
# Run from the checkout after `make BUILD=release FFMPEG=1 build`, in MSYS2 MINGW64 with zip, unzip and NSIS:
#   bash dist-scripts/windows/package.sh <version> <out dir>
# The version names the files (tools/update_manifest.py names them the same). The installer's name has no "windows-x64":
# launchers that pick a release's file by its system and processor (RecompLauncher) take the zip, never the installer.
set -euo pipefail

version=$1
out=$2
here=$(cd "$(dirname "$0")" && pwd)
tree=build/package/windows

rm -rf "$tree"
mkdir -p "$tree" "$out"
cp build/bin/openwarcraft3.exe "$tree/"
# Only the modules: build/lib also holds build stamps such as .wc3-sc2api-build-config, and the updater refuses an
# archive with a top-level file that is not an .exe or .dll, so 0.1.0 could not have updated from such a zip.
# libeditor is one of the modules: the editor ships as a preview (docs/editor.md, decision 4), and the launcher shows
# its Editor button when the module is here.
for dll in build/lib/*.dll; do
    [[ $dll == *-test.dll ]] || cp "$dll" "$tree/"
done
[[ -f "$tree/libeditor.dll" ]] || { echo "package.sh: build/lib/libeditor.dll is missing" >&2; exit 1; }
cp -r build/share "$tree/"
# The end-user license (EULA.txt), which installer.nsi also shows before it installs.
mkdir -p "$tree/licenses"
cp EULA.txt "$tree/licenses/"
# Internet play when the build had EOS=1: game.mk puts the SDK runtime in build/bin, and it goes beside the exe.
bash "$here/../eos/bundle.sh" "$tree" build/bin/EOSSDK-Win64-Shipping.dll "$tree"
# A clean Windows install has no MSYS2: bundle the MinGW runtime closure beside the exe.
bash "$here/bundle_mingw_dlls.sh" "$tree" build/bin/openwarcraft3.exe build/lib/*.dll
ls "$tree"/avcodec-*.dll "$tree"/avformat-*.dll >/dev/null # a release plays movies and music (FFMPEG=1)
# The LGPL FFmpeg from dist-scripts/ffmpeg/build.sh: its licence and source note, and nothing else may ship.
mkdir -p "$tree/licenses"
cp -r build/ffmpeg/licenses/. "$tree/licenses/"
python3 "$here/../ffmpeg/check_license.py" "$tree"
# RecompLauncher reads recomplauncher.json at the top of the Windows zip (docs/recomplauncher.md).
cp recomplauncher.json "$tree/"

zip="$(cd "$out" && pwd)/open-work-work-$version-windows-x64.zip"
setup="$out/Open-Work-Work-$version-Setup.exe"
rm -f "$zip"
# JPEGs are already compressed. Store them directly so older launchers can install the fixed reader
# even when a picture's DEFLATE stream would fill both 64 KiB buffers at once.
(cd "$tree" && zip -qr -n .jpg "$zip" .)
# The updater's rule for entries (UPD_SafeEntry, common/update_apply.c): under bin/ lib/ share/ licenses/, a top-level
# .exe or .dll, or the top-level recomplauncher.json. One entry outside it and every copy refuses the update. Listed
# first, so an unzip failure stops the script instead of reading as "nothing outside".
entries=$(unzip -Z1 "$zip")
if bad=$(grep -vE '^(bin|lib|share|licenses)/' <<<"$entries" | grep -viE '^[^/]+\.(exe|dll)$' | grep -vE '^recomplauncher\.json$'); then
    echo "package.sh: the game's updater would refuse $zip for: $bad" >&2
    exit 1
fi

nums=0.0.0.0
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] && nums=$version.0
# makensis works in the script's folder: every path it gets is absolute.
makensis -V2 -WX -DVERSION="$version" -DVERSION_NUMS="$nums" -DSOURCE="$(cygpath -wa "$tree")" \
    -DOUTFILE="$(cygpath -wa "$setup")" "$(cygpath -wa "$here/installer.nsi")"
ls -l "$zip" "$setup"

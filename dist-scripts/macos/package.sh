#!/usr/bin/env bash
# Package a macOS build into the release's macOS files (docs/macos-build.md, docs/releasing.md):
#   Open-Work-Work-<version>-macos-<arch>.dmg   the drag-to-Applications disk image for direct downloads
#   open-work-work-<version>-macos-<arch>.zip   Open Work Work.app + recomplauncher.json for RecompLauncher
# Run from the checkout after `dist-scripts/macos/deps.sh`, `dist-scripts/ffmpeg/build.sh`, and
# `MACOS_DEPS=$PWD/build/macos-deps PKG_CONFIG_PATH=$PWD/build/ffmpeg/lib/pkgconfig make BUILD=release FFMPEG=1 build`:
#   bash dist-scripts/macos/package.sh <version> <out dir>
set -euo pipefail

version=$1
out=$2
arch=${ARCH:-arm64}
macos_min=${MACOS_MIN:-13.0}
here=$(cd "$(dirname "$0")" && pwd)

mkdir -p "$out"
abs_out=$(cd "$out" && pwd)
zipfile="$abs_out/open-work-work-$version-macos-$arch.zip"
dmgfile="$abs_out/Open-Work-Work-$version-macos-$arch.dmg"

stage=build/package/macos
app_stage="$stage/app"
zip_stage="$stage/zip"
dmg_stage="$stage/dmg"
app="$app_stage/Open Work Work.app"
contents="$app/Contents"

rm -rf "$stage"
mkdir -p "$contents/MacOS" "$contents/lib" "$contents/Resources/licenses" "$zip_stage" "$dmg_stage"

cp build/bin/openwarcraft3 "$contents/MacOS/openwarcraft3"
chmod 755 "$contents/MacOS/openwarcraft3"

# Engine modules and LGPL FFmpeg from build/lib: skip test libraries and leave EOS to bundle.sh so EOS=0 never leaks.
for dylib in build/lib/*.dylib; do
    base=$(basename "$dylib")
    case "$base" in
        *-test.dylib|libEOSSDK-*.dylib) continue ;;
    esac
    cp -L "$dylib" "$contents/lib/$base"
    chmod 755 "$contents/lib/$base"
done
[[ -f "$contents/lib/libeditor.dylib" ]] || { echo "package.sh: build/lib/libeditor.dylib is missing" >&2; exit 1; }

cp -R build/share "$contents/Resources/share"
cp EULA.txt "$contents/Resources/licenses/EULA.txt"

# Internet play when built with EOS=1: libEOSSDK-Mac-Shipping.dylib into Contents/lib, notices into Resources/licenses.
bash "$here/../eos/bundle.sh" "$contents/Resources" build/lib/libEOSSDK-Mac-Shipping.dylib "$contents/lib"

# Bundled shared SDL2 and its license.
if [[ -n ${MACOS_DEPS:-} ]]; then
    sdl_prefix=$MACOS_DEPS
elif [[ $arch == arm64 ]]; then
    sdl_prefix=/opt/homebrew
else
    sdl_prefix=/usr/local
fi
sdl_dylib="$sdl_prefix/lib/libSDL2-2.0.0.dylib"
[[ -f "$sdl_dylib" ]] || { echo "package.sh: $sdl_dylib is missing (run dist-scripts/macos/deps.sh)" >&2; exit 1; }
cp -L "$sdl_dylib" "$contents/lib/libSDL2-2.0.0.dylib"
chmod 755 "$contents/lib/libSDL2-2.0.0.dylib"
if [[ -f "$sdl_prefix/share/licenses/SDL2.txt" ]]; then
    cp "$sdl_prefix/share/licenses/SDL2.txt" "$contents/Resources/licenses/SDL2.txt"
elif [[ -f "$sdl_prefix/opt/sdl2/LICENSE.txt" ]]; then
    cp "$sdl_prefix/opt/sdl2/LICENSE.txt" "$contents/Resources/licenses/SDL2.txt"
else
    echo "package.sh: SDL2 license file missing under $sdl_prefix" >&2
    exit 1
fi

# LGPL FFmpeg license and source note from dist-scripts/ffmpeg/build.sh.
cp -R build/ffmpeg/licenses/. "$contents/Resources/licenses/"

# Normalize every bundled dylib's install name and rewrite any direct link to a bundled library to @rpath/<basename>.
for dylib in "$contents/lib/"*.dylib; do
    base=$(basename "$dylib")
    install_name_tool -id "@rpath/$base" "$dylib"
    if ! otool -l "$dylib" | grep -F 'path @loader_path ' > /dev/null; then
        install_name_tool -add_rpath @loader_path "$dylib"
    fi
done

for bin in "$contents/MacOS/openwarcraft3" "$contents/lib/"*.dylib; do
    while IFS= read -r dep; do
        dep_base=$(basename "$dep")
        if [[ -f "$contents/lib/$dep_base" && $dep != "@rpath/$dep_base" ]]; then
            install_name_tool -change "$dep" "@rpath/$dep_base" "$bin"
        fi
    done < <(otool -L "$bin" | awk '/^[[:space:]]+/ {print $1}')
done

# Build Contents/Resources/icon.icns from the shared PNG icon so no binary .icns lives in git.
iconset="$stage/icon.iconset"
mkdir -p "$iconset"
for size in 16 32 128 256 512; do
    sips -z "$size" "$size" "$here/../linux/open-work-work.png" --out "$iconset/icon_${size}x${size}.png" > /dev/null
    size2=$((size * 2))
    sips -z "$size2" "$size2" "$here/../linux/open-work-work.png" --out "$iconset/icon_${size}x${size}@2x.png" > /dev/null
done
iconutil -c icns "$iconset" -o "$contents/Resources/icon.icns"

# Fill Info.plist (CFBundleShortVersionString must stay numeric, so non-release versions use 0.0.0).
if [[ $version =~ ^([0-9]+(\.[0-9]+){0,2}) ]]; then
    short_version=${BASH_REMATCH[1]}
else
    short_version=0.0.0
fi
sed \
    -e "s/@VERSION@/$version/g" \
    -e "s/@SHORT_VERSION@/$short_version/g" \
    -e "s/@MACOS_MIN@/$macos_min/g" \
    "$here/Info.plist" > "$contents/Info.plist"
plutil -lint "$contents/Info.plist" > /dev/null

# Ad-hoc sign every bundled dylib and then the app bundle (Apple Silicon refuses unsigned Mach-O binaries).
for dylib in "$contents/lib/"*.dylib; do
    codesign --force --sign - "$dylib"
done
codesign --force --deep --sign - "$app"
codesign --verify --deep --strict "$app"

# Refuse non-LGPL FFmpeg and any link to Homebrew or build paths outside macOS system libraries and @rpath.
python3 "$here/../ffmpeg/check_license.py" "$contents/lib"
for bin in "$contents/MacOS/openwarcraft3" "$contents/lib/"*.dylib; do
    bad=$(otool -L "$bin" | awk '/^[[:space:]]+/ {print $1}' | grep -Ev '^(/System/Library/|/usr/lib/|@rpath/)' || true)
    if [[ -n $bad ]]; then
        echo "package.sh: $bin references non-system libraries:" >&2
        echo "$bad" >&2
        exit 1
    fi
done

# RecompLauncher-ready zip: Open Work Work.app at the top with recomplauncher.json beside it (docs/recomplauncher.md).
cp -a "$app" "$zip_stage/"
cp recomplauncher.json "$zip_stage/"
rm -f "$zipfile"
(cd "$zip_stage" && zip -qry "$zipfile" "Open Work Work.app" recomplauncher.json)

# Drag-to-Applications DMG for direct downloads.
cp -a "$app" "$dmg_stage/"
ln -s /Applications "$dmg_stage/Applications"
cp "$here/README.txt" "$dmg_stage/Read me.txt"
rm -f "$dmgfile"
hdiutil create -volname "Open Work Work" -srcfolder "$dmg_stage" -ov -format UDZO "$dmgfile"
hdiutil verify "$dmgfile"

echo "package.sh: $version (macOS $arch)"
ls -l "$zipfile" "$dmgfile"

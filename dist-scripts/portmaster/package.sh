#!/usr/bin/env bash
# Package an aarch64 GLES3 PortMaster build into a ready-to-install PortMaster zip:
#   Open-Work-Work-<version>-portmaster-aarch64.zip
#
# Run from the checkout root inside the oww-portmaster cross-compile image after:
#   CROSS_PREFIX=aarch64-linux-gnu- FFMPEG_ARCH=aarch64 bash dist-scripts/ffmpeg/build.sh
#   PKG_CONFIG_PATH=$PWD/build/ffmpeg/lib/pkgconfig make -j"$(nproc)" \
#     CC=aarch64-linux-gnu-gcc HOST_CC=gcc BUILD=release GL_BACKEND=gles3 MSAA=0 \
#     FFMPEG=1 WERROR=1 OWW_VERSION=<version> openwarcraft3 build/bin/isoextract build/bin/wc3setup
#
# Usage:
#   bash dist-scripts/portmaster/package.sh <version> <out dir>
set -euo pipefail

if [[ $# -ne 2 ]]; then
    echo "Usage: $0 <version> <out dir>" >&2
    exit 2
fi

version=$1
out=$2
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
zip_name="Open-Work-Work-${version}-portmaster-aarch64.zip"
zip_path="$(mkdir -p "$out" && cd -- "$out" && pwd)/${zip_name}"
stage="build/package/portmaster"
pkg_dir="${stage}/open-work-work"

rm -rf "$stage"
mkdir -p \
    "$pkg_dir/libs.aarch64" \
    "$pkg_dir/ffmpeg.aarch64" \
    "$pkg_dir/gamefiles/warcraft-3" \
    "$pkg_dir/licenses/ffmpeg"

# Top-level PortMaster launcher script.
install -m 755 "$here/open-work-work.sh" "$stage/open-work-work.sh"

# PortMaster metadata, artwork, and player docs.
cp "$here/port.json" "$pkg_dir/port.json"
cp "$here/gameinfo.xml" "$pkg_dir/gameinfo.xml"
cp "$here/cover.png" "$pkg_dir/cover.png"
cp "$here/README.md" "$pkg_dir/README.md"
cp "$here/WC3-ISO-IMPORT.md" "$pkg_dir/WC3-ISO-IMPORT.md"

# Main ARM64 executable and native ISO/Setup.mpq importer tools.
install -m 755 build/bin/openwarcraft3 "$pkg_dir/openwarcraft3.aarch64"
install -m 755 build/bin/isoextract "$pkg_dir/isoextract.aarch64"
install -m 755 build/bin/wc3setup "$pkg_dir/wc3setup.aarch64"

# Set portable relative RUNPATH so openwarcraft3.aarch64 resolves bundled engine and FFmpeg libs
# even outside open-work-work.sh's LD_LIBRARY_PATH.
patchelf --set-rpath '$ORIGIN/libs.aarch64:$ORIGIN/ffmpeg.aarch64' "$pkg_dir/openwarcraft3.aarch64"

# Engine/game shared libraries only (exclude test libraries and FFmpeg, which lives in ffmpeg.aarch64/).
for so in build/lib/lib*.so; do
    [[ -e "$so" ]] || continue
    base=$(basename "$so")
    case "$base" in
        *-test.so|libeditor.so|libav*.so*|libsw*.so*) continue ;;
    esac
    cp -a "$so" "$pkg_dir/libs.aarch64/"
    patchelf --set-rpath '$ORIGIN' "$pkg_dir/libs.aarch64/$base"
done

# Unified LGPL FFmpeg libraries built by dist-scripts/ffmpeg/build.sh.
# Copy dereferenced SONAME files (lib*.so.<major>) with no symlinks so the zip
# extracts cleanly on FAT32/exFAT handheld SD cards as well as ext4.
# Keep them in ffmpeg.aarch64/ separate from engine libs (open-work-work.sh prepends it to LD_LIBRARY_PATH).
for stem in libavcodec libavformat libavutil libswscale libswresample; do
    found=0
    for so in build/ffmpeg/lib/"${stem}".so.[0-9]*; do
        base=$(basename "$so")
        [[ $base =~ ^${stem}\.so\.[0-9]+$ ]] || continue
        cp -L "$so" "$pkg_dir/ffmpeg.aarch64/$base"
        chmod 755 "$pkg_dir/ffmpeg.aarch64/$base"
        patchelf --set-rpath '$ORIGIN' "$pkg_dir/ffmpeg.aarch64/$base"
        found=1
    done
    if [[ $found -ne 1 ]]; then
        echo "package.sh: missing FFmpeg SONAME for ${stem} in build/ffmpeg/lib/" >&2
        exit 1
    fi
done

# Built-in engine and Warcraft III read-only resources (configs, fonts, release-notes.json).
cp -a build/share "$pkg_dir/share"

# License notices (EULA, MIT license, LGPL 2.1 FFmpeg license & source offer).
cp EULA.txt "$pkg_dir/licenses/EULA.txt"
cp LICENSE "$pkg_dir/licenses/open-work-work-LICENSE.txt"
cp build/ffmpeg/licenses/ffmpeg/COPYING.LGPLv2.1 "$pkg_dir/licenses/ffmpeg/COPYING.LGPLv2.1"
cp build/ffmpeg/licenses/ffmpeg/SOURCE.txt "$pkg_dir/licenses/ffmpeg/SOURCE.txt"

# Preserve the user-supplied Warcraft III data folder without bundling any game files.
: > "$pkg_dir/gamefiles/warcraft-3/.gitkeep"

rm -f "$zip_path"
(cd "$stage" && zip -9 -r "$zip_path" .)

python3 "$here/verify.py" "$zip_path" "$version" --check-runtime
echo "package.sh: $version -> $zip_path"
ls -lh "$zip_path"

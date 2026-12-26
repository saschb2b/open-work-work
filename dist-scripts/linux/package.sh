#!/usr/bin/env bash
# Package a Linux build into the release's Linux files (docs/releasing.md#what-a-release-holds):
#   Open-Work-Work-<version>-x86_64.AppImage      the download: one file that starts on any desktop and the Steam Deck
#   Open-Work-Work-<version>-x86_64.AppImage.zsync  what AppImageUpdate and other AppImage tools update it from
#   open-work-work-<version>-linux-x86_64.tar.gz  what copies unpacked from a tarball update from (docs/updates.md)
# Run from the checkout after `make BUILD=release FFMPEG=1 build`, with tools/ci/apt-packages.txt installed:
#   bash dist-scripts/linux/package.sh <version> <out dir>
# The version names the files (tools/update_manifest.py names them the same); the executable already carries it
# (OWW_VERSION).
set -euo pipefail

version=$1
out=$2
here=$(cd "$(dirname "$0")" && pwd)
tarball="$out/open-work-work-$version-linux-x86_64.tar.gz"
appimage="$out/Open-Work-Work-$version-x86_64.AppImage"
# The AppImage runtime, the small program at the head of every AppImage that mounts the rest: a dated release of
# AppImage/type2-runtime (no FUSE library needed on the host), pinned by its SHA-256.
runtime_url=https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
runtime_sha256=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d
tree=build/package/linux
appdir=build/package/AppDir
runtime=build/package/runtime-x86_64

rm -rf "$tree" "$appdir"
mkdir -p "$tree/bin" "$tree/lib" "$out"
cp build/bin/openwarcraft3 "$tree/bin/"
# Only the modules: build/lib also holds build stamps and the test libraries. libeditor is one of them: the editor
# ships as a preview (docs/editor.md, decision 4), and the launcher shows its Editor button when the module is here.
for so in build/lib/*.so; do
    [[ $so == *-test.so ]] || cp "$so" "$tree/lib/"
done
[[ -f "$tree/lib/libeditor.so" ]] || { echo "package.sh: build/lib/libeditor.so is missing" >&2; exit 1; }
cp -r build/share "$tree/"
# The end-user license (EULA.txt): the EOS Developer Agreement (3.1c) lets its runtime reach only players bound by one.
mkdir -p "$tree/licenses"
cp EULA.txt "$tree/licenses/"
# Internet play when the build had EOS=1: the SDK runtime beside the modules, its notices in licenses/EOS.
bash "$here/../eos/bundle.sh" "$tree" build/lib/libEOSSDK-Linux-Shipping.so "$tree/lib"
python3 "$here/bundle_media.py" build/bin/openwarcraft3 "$tree/lib"
# The LGPL FFmpeg from dist-scripts/ffmpeg/build.sh: its licence and source note, and nothing else may ship.
mkdir -p "$tree/licenses"
cp -r build/ffmpeg/licenses/. "$tree/licenses/"
python3 "$here/../ffmpeg/check_license.py" "$tree/lib"
# RecompLauncher reads /recomplauncher.json at the top of the tarball and inside the AppImage (docs/recomplauncher.md).
cp recomplauncher.json "$tree/"
# The executable's ../lib and ../share stay as they are. ustar: the game's own updater unpacks it.
tar --format=ustar --owner=0 --group=0 -czf "$tarball" -C "$tree" .

# The AppImage: the same files plus SDL2, which a desktop may lack, the entry, the menu entry and the icon.
cp -a "$tree" "$appdir"
python3 "$here/bundle_media.py" --with libSDL2-2.0 build/bin/openwarcraft3 "$appdir/lib"
install -m 755 "$here/AppRun" "$appdir/AppRun"
cp "$here/open-work-work.desktop" "$here/open-work-work.png" "$appdir/"
ln -s open-work-work.png "$appdir/.DirIcon"
# The replay's file type, where AppImageLauncher (libappimage) looks for it when it adds the menu entry.
install -Dm 644 "$here/open-work-work-replay.xml" "$appdir/usr/share/mime/packages/open-work-work-replay.xml"
[[ -f $runtime ]] || curl -fsSL -o "$runtime" "$runtime_url"
echo "$runtime_sha256  $runtime" | sha256sum -c --quiet
rm -f build/package/AppDir.squashfs
mksquashfs "$appdir" build/package/AppDir.squashfs -root-owned -noappend -comp zstd -quiet
cat "$runtime" build/package/AppDir.squashfs > "$appimage"
# Update information, as appimagetool -u writes it: the runtime's .upd_info section names the latest release's .zsync,
# so AppImageUpdate, AppImageLauncher and Gear Lever update the file too (docs/updates.md#an-appimage). zsyncmake then
# describes the finished file; its relative URL is the AppImage beside it in the release.
update_info="gh-releases-zsync|saschb2b|open-work-work|latest|Open-Work-Work-*-x86_64.AppImage.zsync"
section=$(readelf -SW "$runtime" | sed -nE 's/.*\] \.upd_info +PROGBITS +[0-9a-f]+ ([0-9a-f]+) ([0-9a-f]+) .*/\1 \2/p')
[[ $section ]] || { echo "package.sh: $runtime has no .upd_info section" >&2; exit 1; }
read -r offset size <<< "$section"
(( ${#update_info} < 16#$size )) || { echo "package.sh: the update information is longer than .upd_info" >&2; exit 1; }
printf '%s' "$update_info" | dd of="$appimage" bs=1 seek=$((16#$offset)) conv=notrunc status=none
chmod 755 "$appimage"
zsyncmake -u "$(basename "$appimage")" -o "$appimage.zsync" "$appimage"
echo "package.sh: $version"
ls -l "$tarball" "$appimage" "$appimage.zsync"

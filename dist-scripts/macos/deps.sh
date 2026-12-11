#!/usr/bin/env bash
# Build the pinned shared SDL2 for self-contained macOS releases (docs/macos-build.md):
#   bash dist-scripts/macos/deps.sh [prefix]
# Default prefix: build/macos-deps. Pass MACOS_DEPS=$PWD/build/macos-deps to `make` and `dist-scripts/macos/package.sh`
# so nothing links Homebrew's /opt/homebrew or /usr/local libraries.
#
# Built shared (libSDL2-2.0.0.dylib with @rpath install name), never static: openwarcraft3, librenderer.dylib,
# libgame.dylib and libeditor.dylib all link -lSDL2 and must share one SDL2 runtime and one set of Objective-C classes.
set -euo pipefail

prefix=${1:-"$PWD/build/macos-deps"}
arch=${ARCH:-arm64}
macos_min=${MACOS_MIN:-13.0}
sdl_version=2.32.10
sdl_sha256=5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165
sdl_url="https://github.com/libsdl-org/SDL/releases/download/release-$sdl_version/SDL2-$sdl_version.tar.gz"

stamp="sdl2-$sdl_version-$arch-$macos_min"
if [[ -f "$prefix/.version" ]] && [[ $(cat "$prefix/.version") == "$stamp" ]] && \
   [[ -f "$prefix/lib/libSDL2-2.0.0.dylib" ]]; then
    mkdir -p build/lib
    cp -L "$prefix/lib/libSDL2-2.0.0.dylib" build/lib/libSDL2-2.0.0.dylib
    chmod 755 build/lib/libSDL2-2.0.0.dylib
    echo "deps.sh: $stamp already built in $prefix"
    exit 0
fi

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

tarball="$work/SDL2-$sdl_version.tar.gz"
curl -fsSL -o "$tarball" "$sdl_url"
echo "$sdl_sha256  $tarball" | shasum -a 256 -c --quiet
tar -xzf "$tarball" -C "$work"

jobs=$(sysctl -n hw.ncpu)
rm -rf "$prefix"
cmake -S "$work/SDL2-$sdl_version" -B "$work/build" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$prefix" \
    -DCMAKE_OSX_ARCHITECTURES="$arch" \
    -DCMAKE_OSX_DEPLOYMENT_TARGET="$macos_min" \
    -DCMAKE_INSTALL_NAME_DIR=@rpath \
    -DSDL_SHARED=ON \
    -DSDL_STATIC=OFF \
    -DSDL_TEST=OFF
cmake --build "$work/build" --parallel "$jobs"
cmake --install "$work/build"

# Ensure the installed dylib carries @rpath/libSDL2-2.0.0.dylib and a valid ad-hoc signature for Apple Silicon.
sdl_dylib="$prefix/lib/libSDL2-2.0.0.dylib"
[[ -f "$sdl_dylib" ]] || { echo "deps.sh: $sdl_dylib is missing after install" >&2; exit 1; }
install_name_tool -id "@rpath/libSDL2-2.0.0.dylib" "$sdl_dylib"
codesign --force --sign - "$sdl_dylib"

mkdir -p "$prefix/share/licenses" build/lib
cp "$work/SDL2-$sdl_version/LICENSE.txt" "$prefix/share/licenses/SDL2.txt"
cp -L "$sdl_dylib" build/lib/libSDL2-2.0.0.dylib
chmod 755 build/lib/libSDL2-2.0.0.dylib
printf '%s\n' "$stamp" > "$prefix/.version"
echo "deps.sh: built $stamp in $prefix"

#!/usr/bin/env bash
# Build the LGPL-only FFmpeg the releases ship (docs/releasing.md#ffmpeg), from the pinned upstream tarball:
#   bash dist-scripts/ffmpeg/build.sh
# Run from the checkout, before `make BUILD=release FFMPEG=1 build`, with PKG_CONFIG_PATH=$PWD/build/ffmpeg/lib/pkgconfig
# for that make. Ubuntu (gcc, make, curl, xz), macOS (Xcode Command Line Tools, curl) and MSYS2 MINGW64 (the same,
# plus diffutils) all work. Single-threaded, without x86 assembly (--disable-autodetect, --disable-x86asm): MPEG-4 Part 2
# movies and MP3 decode fast enough without either, and the build needs no nasm.
#
# Leaves:
#   build/ffmpeg/                      the install prefix: headers, import libraries, pkg-config files
#   build/lib/                         the runtime libraries (libavcodec.so.N, avcodec-N.dll, libavcodec.N.dylib, ...),
#                                      where the executable's run path and the package scripts find them
#   build/ffmpeg/licenses/ffmpeg/      COPYING.LGPLv2.1 and SOURCE.txt, which package.sh copies into licenses/
#   build/ffmpeg-src/<tarball>         the exact source, which release.yml attaches to the release (LGPL section 6)
#
# The game needs only these decoders: the campaign movies are AVI with MPEG-4 Part 2 (DivX/BLZ0) video and MP3
# audio (client/cl_movie.c), the music is MP3 or WAV (client/cl_music.c), and the map browser's previews are WebP
# or JPEG (client/cl_mapsite.c). The movies of a Reforged install are AVI with VP9 video and a soundtrack in Ogg
# Vorbis beside it. None of them needs --enable-gpl or --enable-nonfree; the distributions' FFmpeg
# packages are GPL builds, which may not ship with the EOS SDK (docs/architecture/epic-online-services.md).
set -euo pipefail

version=8.1.4
sha256=8155bdaf6640bfcec206d543a152832d1737a225eb64edf7d9e4f912f0f04bac
tarball=ffmpeg-$version.tar.xz
url=https://ffmpeg.org/releases/$tarball
# shellcheck disable=SC2054 # the commas separate configure's component lists, not array elements
features=(
    --disable-everything --disable-autodetect --disable-programs --disable-doc --disable-debug --disable-x86asm
    --disable-avdevice --disable-avfilter --enable-avformat --enable-avcodec --enable-avutil --enable-swscale --enable-swresample --enable-protocol=file
    --enable-demuxer=avi,mp3,wav,ogg
    --enable-decoder=mpeg4,mp3,mp3float,pcm_s16le,pcm_u8,adpcm_ms,adpcm_ima_wav,webp,mjpeg,vp9,vorbis
    --enable-parser=mpeg4video,mpegaudio,mjpeg,webp,vp9,vorbis
)

src=build/ffmpeg-src
prefix=$PWD/build/ffmpeg
# MSYS2: a C:/... path, which both its shell tools and the native gcc and pkgconf read.
if command -v cygpath > /dev/null; then prefix=$(cygpath -m "$prefix"); fi
mkdir -p "$src" build/lib
[[ -f $src/$tarball ]] || curl -fsSL -o "$src/$tarball" "$url"
if [[ $(uname -s) == Darwin ]]; then
    echo "$sha256  $src/$tarball" | shasum -a 256 -c --quiet
else
    echo "$sha256  $src/$tarball" | sha256sum -c --quiet
fi
rm -rf "$src/ffmpeg-$version" "$prefix"
tar -xJf "$src/$tarball" -C "$src"

configure_platform=()
if [[ -n ${CROSS_PREFIX:-} ]]; then
    configure_platform=(
        --enable-cross-compile
        --cross-prefix="$CROSS_PREFIX"
        --arch="${FFMPEG_ARCH:-aarch64}"
        --target-os="${FFMPEG_TARGET_OS:-linux}"
    )
elif [[ $(uname -s) == Darwin ]]; then
    arch=${ARCH:-arm64}
    macos_min=${MACOS_MIN:-13.0}
    configure_platform=(
        --extra-cflags="-arch $arch -mmacosx-version-min=$macos_min"
        --extra-ldflags="-arch $arch -mmacosx-version-min=$macos_min"
    )
fi

cd "$src/ffmpeg-$version"
./configure --prefix="$prefix" --enable-shared --disable-static --enable-pic "${configure_platform[@]}" "${features[@]}" > configure.log 2>&1 || {
    tail -20 configure.log ffbuild/config.log >&2
    exit 1
}
# The licence the build reports at run time (avcodec_license()); anything but LGPL stops the release.
grep -q '^#define FFMPEG_LICENSE "LGPL version 2.1 or later"$' config.h || {
    echo "build.sh: FFmpeg $version is not configured as LGPL 2.1 or later" >&2
    exit 1
}
jobs=$(nproc 2>/dev/null || sysctl -n hw.ncpu)
# FFmpeg's own compiler warnings stay in make.log; a failure prints its end.
make -j"$jobs" > make.log 2>&1 && make install >> make.log 2>&1 || {
    tail -40 make.log >&2
    exit 1
}
cd - > /dev/null

# The runtime libraries beside the game's own modules: build/lib is on the executable's run path, and the package
# scripts and their bundlers take FFmpeg from there.
if [[ -d $prefix/bin ]] && compgen -G "$prefix/bin/*.dll" > /dev/null; then
    cp "$prefix"/bin/*.dll build/lib/
elif [[ $(uname -s) == Darwin ]]; then
    rm -f build/lib/lib{avcodec,avformat,avutil,swscale,swresample}*.dylib
    for lib in avcodec avformat avutil swscale swresample; do
        for path in "$prefix"/lib/lib"$lib".[0-9]*.dylib; do
            base=$(basename "$path")
            [[ $base =~ ^lib${lib}\.[0-9]+\.dylib$ ]] || continue
            cp -L "$path" "build/lib/$base"
            chmod 755 "build/lib/$base"
        done
    done
    # Rewrite install names and inter-FFmpeg links to @rpath and give each dylib @loader_path so both openwarcraft3
    # and check_license.py (ctypes.CDLL) resolve siblings without DYLD_LIBRARY_PATH.
    for dylib in build/lib/lib{avcodec,avformat,avutil,swscale,swresample}.[0-9]*.dylib; do
        base=$(basename "$dylib")
        install_name_tool -id "@rpath/$base" "$dylib"
        if ! otool -l "$dylib" | grep -F 'path @loader_path ' > /dev/null; then
            install_name_tool -add_rpath @loader_path "$dylib"
        fi
        while IFS= read -r dep; do
            case "$dep" in
                "$prefix"/lib/*.dylib)
                    install_name_tool -change "$dep" "@rpath/$(basename "$dep")" "$dylib"
                    ;;
            esac
        done < <(otool -L "$dylib" | awk '/^[[:space:]]+/ {print $1}')
        codesign --force --sign - "$dylib"
    done
    # Point the link-time copies in $prefix/lib at @rpath too so `make` embeds @rpath/lib*.dylib in openwarcraft3.
    for dylib in "$prefix"/lib/lib{avcodec,avformat,avutil,swscale,swresample}.[0-9]*.dylib; do
        [[ -L $dylib ]] && continue
        id=$(otool -D "$dylib" | sed -n '2p')
        if [[ -n $id && $id == "$prefix"/lib/*.dylib ]]; then
            install_name_tool -id "@rpath/$(basename "$id")" "$dylib"
            codesign --force --sign - "$dylib"
        fi
    done
else
    cp -P "$prefix"/lib/lib*.so.* build/lib/
    # Each library finds its siblings beside it, never a distribution FFmpeg of the same soname but another version.
    for so in "$prefix"/lib/lib*.so.*.*.*; do
        patchelf --set-rpath '$ORIGIN' "build/lib/$(basename "$so")"
    done
fi

mkdir -p "$prefix/licenses/ffmpeg"
cp "$src/ffmpeg-$version/COPYING.LGPLv2.1" "$prefix/licenses/ffmpeg/"
cat > "$prefix/licenses/ffmpeg/SOURCE.txt" <<EOF
FFmpeg $version, licensed under the GNU Lesser General Public License version 2.1 or later (COPYING.LGPLv2.1).
Open Work Work ships FFmpeg's unmodified libraries as separate files; replace them with your own build if you like.

Source: ${tarball%.tar.xz}-source.tar.xz (SHA-256 $sha256), attached to this Open Work Work release on GitHub and published at $url
Configured with: --enable-shared --disable-static --enable-pic ${features[*]}
EOF
# The caller puts PKG_CONFIG_PATH on make's command line (game.mk asks pkg-config for FFMPEG=1). Not through
# GITHUB_ENV: MSYS2's login shell (/etc/profile) resets PKG_CONFIG_PATH to /mingw64's, so CI's Windows job never saw it.
echo "build.sh: FFmpeg $version (LGPL) in $prefix; build with PKG_CONFIG_PATH=\$PWD/build/ffmpeg/lib/pkgconfig"

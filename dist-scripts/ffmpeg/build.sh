#!/usr/bin/env bash
# Build the LGPL-only FFmpeg the releases ship (docs/releasing.md#ffmpeg), from the pinned upstream tarball:
#   bash dist-scripts/ffmpeg/build.sh
# Run from the checkout, before `make BUILD=release FFMPEG=1 build`, with PKG_CONFIG_PATH=$PWD/build/ffmpeg/lib/pkgconfig
# for that make (in GitHub Actions the script sets it). Ubuntu (gcc, make, curl, xz) and MSYS2 MINGW64 (the same,
# plus diffutils) both work. Single-threaded, without assembly (--disable-autodetect, --disable-x86asm): MPEG-4 Part 2
# movies and MP3 decode fast enough without either, and the build needs no nasm.
#
# Leaves:
#   build/ffmpeg/                      the install prefix: headers, import libraries, pkg-config files
#   build/lib/                         the runtime libraries (libavcodec.so.N, avcodec-N.dll, ...), where the
#                                      executable's run path and the package scripts find them
#   build/ffmpeg/licenses/ffmpeg/      COPYING.LGPLv2.1 and SOURCE.txt, which package.sh copies into licenses/
#   build/ffmpeg-src/<tarball>         the exact source, which release.yml attaches to the release (LGPL section 6)
#
# The game needs only these decoders: the campaign movies are AVI with MPEG-4 Part 2 (DivX/BLZ0) video and MP3
# audio (client/cl_movie.c), the music is MP3 or WAV (client/cl_music.c), and the map browser's previews are WebP
# or JPEG (client/cl_mapsite.c). None of them needs --enable-gpl or --enable-nonfree; the distributions' FFmpeg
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
    --enable-demuxer=avi,mp3,wav
    --enable-decoder=mpeg4,mp3,mp3float,pcm_s16le,pcm_u8,adpcm_ms,adpcm_ima_wav,webp,mjpeg
    --enable-parser=mpeg4video,mpegaudio,mjpeg,webp
)

src=build/ffmpeg-src
prefix=$PWD/build/ffmpeg
# MSYS2: a C:/... path, which both its shell tools and the native gcc and pkgconf read.
if command -v cygpath > /dev/null; then prefix=$(cygpath -m "$prefix"); fi
mkdir -p "$src" build/lib
[[ -f $src/$tarball ]] || curl -fsSL -o "$src/$tarball" "$url"
echo "$sha256  $src/$tarball" | sha256sum -c --quiet
rm -rf "$src/ffmpeg-$version" "$prefix"
tar -xJf "$src/$tarball" -C "$src"

cd "$src/ffmpeg-$version"
./configure --prefix="$prefix" --enable-shared --disable-static --enable-pic "${features[@]}" > configure.log 2>&1 || {
    tail -20 configure.log ffbuild/config.log >&2
    exit 1
}
# The licence the build reports at run time (avcodec_license()); anything but LGPL stops the release.
grep -q '^#define FFMPEG_LICENSE "LGPL version 2.1 or later"$' config.h || {
    echo "build.sh: FFmpeg $version is not configured as LGPL 2.1 or later" >&2
    exit 1
}
# FFmpeg's own compiler warnings stay in make.log; a failure prints its end.
make -j"$(nproc)" > make.log 2>&1 && make install >> make.log 2>&1 || {
    tail -40 make.log >&2
    exit 1
}
cd - > /dev/null

# The runtime libraries beside the game's own modules: build/lib is on the Linux executable's $ORIGIN/../lib run path,
# and both package scripts and their bundlers take FFmpeg from there.
if [[ -d $prefix/bin ]] && compgen -G "$prefix/bin/*.dll" > /dev/null; then
    cp "$prefix"/bin/*.dll build/lib/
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

Source: $tarball (SHA-256 $sha256), attached to this Open Work Work release on GitHub and published at $url
Configured with: --enable-shared --disable-static --enable-pic ${features[*]}
EOF
# In GitHub Actions the next steps' make finds this FFmpeg first (game.mk asks pkg-config for FFMPEG=1). The POSIX
# form even on MSYS2: its runtime splits a C:/... value at the colon when it hands the variable to native pkgconf,
# and converts a /c/... list properly.
pkg_config_path=$PWD/build/ffmpeg/lib/pkgconfig
if [[ -n ${GITHUB_ENV:-} ]]; then echo "PKG_CONFIG_PATH=$pkg_config_path" >> "$GITHUB_ENV"; fi
echo "build.sh: FFmpeg $version (LGPL) in $prefix; build with PKG_CONFIG_PATH=$pkg_config_path"

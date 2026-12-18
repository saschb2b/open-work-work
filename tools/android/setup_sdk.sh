#!/usr/bin/env bash
# Install the pinned Android SDK (API 35, build-tools 35.0.1, NDK 28.2.13676358) and SDL2 2.32.10 source tree.
set -euo pipefail

ROOT=$(cd -- "$(dirname -- "$0")/../.." && pwd)
SDK_DIR="${ANDROID_HOME:-$ROOT/build/android/sdk}"
SDL_DIR="${SDL_SOURCE_DIR:-$ROOT/build/android/SDL2-2.32.10}"
DOWNLOADS="${ROOT}/build/android/downloads"

CMDLINE_LINUX_URL="https://dl.google.com/android/repository/commandlinetools-linux-11076708_latest.zip"
CMDLINE_LINUX_SHA256="2d2d50857e4eb553af5a6dc3ad507a17adf43d115264b1afc116f95c92e5e258"
SDL_URL="https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10.tar.gz"
SDL_SHA256="5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165"

verify_sha256() {
    local expected="$1" file="$2"
    if command -v sha256sum >/dev/null 2>&1; then
        printf '%s  %s\n' "$expected" "$file" | sha256sum -c - >/dev/null
    else
        printf '%s  %s\n' "$expected" "$file" | shasum -a 256 -c - >/dev/null
    fi
}

mkdir -p "$SDK_DIR" "$DOWNLOADS"

SDKMANAGER="$SDK_DIR/cmdline-tools/latest/bin/sdkmanager"
if [ ! -x "$SDKMANAGER" ]; then
    if [ "$(uname -s)" != "Linux" ]; then
        echo "Missing $SDKMANAGER; install Android command-line tools per docs/android.md" >&2
        exit 1
    fi
    archive="$DOWNLOADS/commandlinetools-linux-11076708_latest.zip"
    if [ ! -f "$archive" ]; then
        curl -fsSL -o "$archive" "$CMDLINE_LINUX_URL"
    fi
    verify_sha256 "$CMDLINE_LINUX_SHA256" "$archive"
    rm -rf "$SDK_DIR/cmdline-tools"
    mkdir -p "$SDK_DIR/cmdline-tools"
    unzip -q "$archive" -d "$SDK_DIR/cmdline-tools"
    mv "$SDK_DIR/cmdline-tools/cmdline-tools" "$SDK_DIR/cmdline-tools/latest"
fi

if [ ! -f "$SDK_DIR/platforms/android-35/android.jar" ] \
    || [ ! -f "$SDK_DIR/build-tools/35.0.1/aapt2" ] \
    || [ ! -f "$SDK_DIR/ndk/28.2.13676358/build/cmake/android.toolchain.cmake" ]; then
    set +o pipefail
    yes | "$SDKMANAGER" --sdk_root="$SDK_DIR" --licenses >/dev/null || true
    set -o pipefail
    "$SDKMANAGER" --sdk_root="$SDK_DIR" \
        "platforms;android-35" \
        "build-tools;35.0.1" \
        "ndk;28.2.13676358" >/dev/null
fi

if [ ! -f "$SDL_DIR/CMakeLists.txt" ]; then
    sdl_archive="$DOWNLOADS/SDL2-2.32.10.tar.gz"
    if [ ! -f "$sdl_archive" ]; then
        curl -fsSL -o "$sdl_archive" "$SDL_URL"
    fi
    verify_sha256 "$SDL_SHA256" "$sdl_archive"
    mkdir -p "$(dirname -- "$SDL_DIR")"
    tar -xzf "$sdl_archive" -C "$(dirname -- "$SDL_DIR")"
fi

echo "Android SDK ready: $SDK_DIR"
echo "SDL2 source ready: $SDL_DIR"

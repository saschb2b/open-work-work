#!/usr/bin/env bash
# Build and package Open Work Work for PortMaster (aarch64 Linux handhelds) inside Docker.
#
# Uses Debian bullseye's crossbuild-essential-arm64 toolchain (dist-scripts/portmaster/Dockerfile),
# so x86_64 hosts compile at native speed without QEMU binfmt emulation, and binaries stay within
# the GLIBC_2.30 floor required by ArkOS and newer PortMaster firmwares.
#
# Usage:
#   bash dist-scripts/portmaster/build.sh [version] [out_dir]
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/../.." && pwd)"
VERSION="${1:-dev}"
OUT_DIR="${2:-${REPO_ROOT}/dist}"
IMAGE_NAME="${PORTMASTER_IMAGE:-oww-portmaster}"
ZIP_NAME="Open-Work-Work-${VERSION}-portmaster-aarch64.zip"

mkdir -p "${OUT_DIR}"
OUT_DIR="$(cd -- "${OUT_DIR}" && pwd)"

echo "Building PortMaster cross-compile image (${IMAGE_NAME})..."
docker build -f "${SCRIPT_DIR}/Dockerfile" -t "${IMAGE_NAME}" "${SCRIPT_DIR}"

echo "Cross-compiling and packaging Open Work Work ${VERSION} for PortMaster (aarch64)..."
docker run --rm \
    -u "$(id -u):$(id -g)" \
    -v "${REPO_ROOT}:/src:ro" \
    -v "${OUT_DIR}:/out" \
    -e "HOME=/tmp" \
    -e "OWW_VERSION=${VERSION}" \
    "${IMAGE_NAME}" \
    bash -euxo pipefail -c '
        work=$(mktemp -d)
        trap "rm -rf \"$work\"" EXIT
        cp -a /src/. "$work/"
        cd "$work"
        rm -rf build
        CROSS_PREFIX=aarch64-linux-gnu- FFMPEG_ARCH=aarch64 bash dist-scripts/ffmpeg/build.sh
        PKG_CONFIG_PATH="$PWD/build/ffmpeg/lib/pkgconfig" \
            make -j"$(nproc)" \
            CC=aarch64-linux-gnu-gcc HOST_CC=gcc \
            BUILD=release GL_BACKEND=gles3 MSAA=0 FFMPEG=1 WERROR=1 \
            OWW_VERSION="$OWW_VERSION" \
            openwarcraft3 build/bin/isoextract build/bin/wc3setup
        bash dist-scripts/portmaster/package.sh "$OWW_VERSION" /out
    '

if [[ ! -s "${OUT_DIR}/${ZIP_NAME}" ]]; then
    echo "ERROR: PortMaster zip was not created: ${OUT_DIR}/${ZIP_NAME}" >&2
    exit 1
fi

echo
echo "Created: ${OUT_DIR}/${ZIP_NAME}"

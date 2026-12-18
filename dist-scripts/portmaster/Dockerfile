# Cross-compilation image for PortMaster (aarch64 Linux handhelds).
#
# Debian bullseye's glibc (2.31) and SDL2 (2.0.14) stay at or below the oldest
# firmware PortMaster serves (ArkOS has glibc 2.30; the packaged binaries and
# libraries are verified against the GLIBC_2.30 ceiling during packaging).
# SDL2, EGL, and GLESv2 are linked against bullseye's arm64 libraries and not
# bundled: every PortMaster firmware provides its own matched graphics/SDL2 stack.
#
# debian/eol:bullseye is Debian's archived image whose snapshot packages are
# immutable. Building with crossbuild-essential-arm64 compiles at native x86_64
# speed without QEMU binfmt emulation; qemu-user is included only for smoke
# verification of the finished aarch64 binaries and LGPL FFmpeg libraries.
FROM debian/eol:bullseye

ENV DEBIAN_FRONTEND=noninteractive

RUN sed -i -e 's/^deb /# deb /' -e 's/^# deb \(http:\/\/snapshot\)/deb [check-valid-until=no] \1/' /etc/apt/sources.list \
 && dpkg --add-architecture arm64 \
 && apt-get update \
 && apt-get install -y --no-install-recommends \
    build-essential \
    crossbuild-essential-arm64 \
    ca-certificates \
    curl \
    file \
    findutils \
    gawk \
    git \
    make \
    patchelf \
    pkg-config \
    python3 \
    qemu-user \
    unzip \
    xz-utils \
    zip \
    libegl1-mesa-dev:arm64 \
    libgles2-mesa-dev:arm64 \
    libsdl2-dev:arm64 \
    zlib1g-dev:arm64 \
 && rm -rf /var/lib/apt/lists/*

#!/usr/bin/env python3
"""Bundle the Linux FFmpeg runtime closure without replacing the host's libc.

--with adds more linked libraries and their closures: the AppImage brings SDL2 (--with libSDL2-2.0), which a desktop
may lack, while the tarball keeps using the system's (dist-scripts/linux/package.sh). Each library's Debian copyright
notice goes to licenses/<package>/copyright beside the destination."""

import argparse
from pathlib import Path
import re
import shutil
import subprocess

REQUIRED = ("libavformat", "libavcodec", "libavutil", "libswscale", "libswresample")
DOC_ROOT = Path("/usr/share/doc")
HOST_RUNTIME = re.compile(r"(?:libc|libm|libdl|libpthread|librt|libresolv|libgcc_s|libstdc\+\+)\.so\.|ld-linux|lib(?:drm|va[.-]|vdpau|GL|EGL|vulkan|OpenCL|X|xcb)")


def dependencies(paths):
    result = subprocess.run(["ldd", *map(str, paths)], check=True, capture_output=True, text=True)
    if "not found" in result.stdout:
        raise RuntimeError("Unresolved media dependencies:\n" + result.stdout)
    return {Path(match.group(1)) for match in re.finditer(r"=> (/[^\n]+?) \(", result.stdout)}


def bundle(binary, destination, extra=()):
    names = REQUIRED + tuple(extra)
    linked = dependencies([binary])
    roots = [path for path in linked if any(path.name.startswith(name + ".so.") for name in names)]
    missing = [name for name in names if not any(path.name.startswith(name + ".so.") for path in roots)]
    if any(name in REQUIRED for name in missing):
        raise RuntimeError("Linux releases require FFMPEG=1 for background music playback")
    if missing:
        raise RuntimeError(f"{binary} does not link {', '.join(missing)}")
    libraries = sorted(path for path in set(roots) | dependencies(roots) if not HOST_RUNTIME.match(path.name))
    notices = {}
    for library in libraries:
        owner = subprocess.run(["dpkg-query", "-S", str(library.resolve())], capture_output=True, text=True)
        if owner.returncode:
            # Some distro base images contain runtime files that are not
            # registered in dpkg (for example, /usr/lib/.../libbz2.so).
            # They still belong in the dependency closure; package-owned
            # FFmpeg libraries below retain the stricter license check.
            continue
        package = owner.stdout.split(": ", 1)[0].split(":", 1)[0]
        notice = DOC_ROOT / package / "copyright"
        if not notice.is_file():
            raise RuntimeError(f"Missing copyright notice for {library}: {notice}")
        notices[package] = notice
    destination.mkdir(parents=True, exist_ok=True)
    for library in libraries:
        output = destination / library.name
        shutil.copyfile(library, output)
        # Executable RUNPATH is not inherited for FFmpeg's transitive libraries.
        subprocess.run(["patchelf", "--set-rpath", "$ORIGIN", str(output)], check=True)
    for package, notice in notices.items():
        output = destination.parent / "licenses" / package / "copyright"
        output.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(notice, output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--with", dest="extra", action="append", default=[], metavar="LIBRARY",
                        help="also bundle this linked library (soname up to .so, e.g. libSDL2-2.0)")
    parser.add_argument("binary", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    bundle(args.binary, args.destination, args.extra)

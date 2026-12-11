#!/usr/bin/env python3
"""Refuse a package whose FFmpeg is not LGPL (docs/releasing.md#ffmpeg).

    python3 dist-scripts/ffmpeg/check_license.py <folder with the packaged FFmpeg libraries>

Loads each of the five libraries the game links (libavcodec.so.N on Linux, avcodec-N.dll on Windows,
libavcodec.N.dylib on macOS) and asks it for its licence, as FFmpeg reports it at run time. A GPL or nonfree build may
not ship beside the EOS SDK, and the releases promise LGPL in licenses/ffmpeg/."""

import ctypes
import os
from pathlib import Path
import re
import sys

LIBRARIES = ("avcodec", "avformat", "avutil", "swscale", "swresample")


def library_file(folder, name):
    pattern = re.compile(rf"(?:lib)?{name}(?:\.so\.\d+|-\d+\.dll|\.\d+\.dylib)$")
    matches = sorted(path for path in folder.iterdir() if pattern.match(path.name))
    if len(matches) != 1:
        raise RuntimeError(f"{folder} holds {len(matches)} {name} libraries, expected one")
    return matches[0]


def licenses(folder):
    folder = Path(folder).resolve()
    if hasattr(os, "add_dll_directory"):
        os.add_dll_directory(str(folder))  # Windows: the DLLs load their siblings from here
    result = {}
    for name in LIBRARIES:
        library = ctypes.CDLL(str(library_file(folder, name)))
        function = getattr(library, name + "_license")
        function.restype = ctypes.c_char_p
        result[name] = function().decode("utf-8", "replace")
    return result


def main():
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    try:
        found = licenses(sys.argv[1])
    except (OSError, RuntimeError) as error:
        print(f"check_license.py: {error}", file=sys.stderr)
        return 1
    bad = {name: text for name, text in found.items() if not text.startswith("LGPL")}
    for name, text in bad.items():
        print(f"check_license.py: {name} is {text}, not LGPL", file=sys.stderr)
    if not bad:
        print(f"check_license.py: FFmpeg is {found['avcodec']}")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())

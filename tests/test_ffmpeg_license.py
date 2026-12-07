#!/usr/bin/env python3
"""dist-scripts/ffmpeg/check_license.py: a package refuses an FFmpeg that is not LGPL."""

import ctypes
import ctypes.util
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
CHECK = ROOT / "dist-scripts/ffmpeg/check_license.py"
NAMES = ("avcodec", "avformat", "avutil", "swscale", "swresample")


def check(folder):
    return subprocess.run([sys.executable, str(CHECK), str(folder)], capture_output=True, text=True)


class FFmpegLicenseTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.folder = Path(directory.name)

    def test_folder_without_ffmpeg_fails(self):
        result = check(self.folder)
        self.assertEqual(result.returncode, 1)
        self.assertIn("0 avcodec libraries, expected one", result.stderr)

    def test_two_versions_of_one_library_fail(self):
        (self.folder / "libavcodec.so.61").write_bytes(b"")
        (self.folder / "libavcodec.so.62").write_bytes(b"")
        result = check(self.folder)
        self.assertEqual(result.returncode, 1)
        self.assertIn("2 avcodec libraries", result.stderr)

    def test_a_gpl_build_is_refused(self):
        # The distributions' FFmpeg is a GPL build (the CI image installs Ubuntu's).
        paths = {name: ctypes.util.find_library(name) for name in NAMES}
        if not all(paths.values()):
            self.skipTest("no system FFmpeg")
        library = ctypes.CDLL(paths["avcodec"])
        library.avcodec_license.restype = ctypes.c_char_p
        if library.avcodec_license().startswith(b"LGPL"):
            self.skipTest("the system FFmpeg is LGPL")
        cache = subprocess.run(["ldconfig", "-p"], capture_output=True, text=True).stdout
        for soname in paths.values():
            found = re.search(rf"^\s*{re.escape(soname)} \(.*\) => (\S+)$", cache, re.MULTILINE)
            if not found:
                self.skipTest(f"ldconfig does not list {soname}")
            (self.folder / soname).symlink_to(found.group(1))
        result = check(self.folder)
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("avcodec is GPL", result.stderr)


if __name__ == "__main__":
    unittest.main()

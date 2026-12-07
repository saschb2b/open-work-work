#!/usr/bin/env python3
"""dist-scripts/eos/bundle.sh: what internet play puts into a release tree; no SDK or credentials required."""

import os
from pathlib import Path
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
BUNDLE = ROOT / "dist-scripts/eos/bundle.sh"
RUNTIME = "libEOSSDK-Linux-Shipping.so"


class EOSBundleTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.tree = self.root / "tree"
        (self.tree / "lib").mkdir(parents=True)
        (self.tree / "share/warcraft-3").mkdir(parents=True)
        self.runtime = self.root / "build/lib" / RUNTIME
        self.runtime.parent.mkdir(parents=True)
        self.runtime.write_bytes(b"runtime fixture")
        notice = self.root / "data/eos/ThirdPartyNotices/ThirdPartySoftwareNotice.txt"
        notice.parent.mkdir(parents=True)
        notice.write_text("notice fixture")
        self.config = self.tree / "share/warcraft-3/eos.cfg"

    def bundle(self, eos):
        environment = dict(os.environ, EOS=eos, EOS_SDK_ROOT=str(self.root / "data/eos/SDK"))
        return subprocess.run(["bash", str(BUNDLE), str(self.tree), str(self.runtime), str(self.tree / "lib")],
                              env=environment, capture_output=True, text=True)

    def test_eos_build_ships_runtime_notices_and_config(self):
        self.config.write_text("OWW_EOS_PRODUCT_ID=fixture\n")
        result = self.bundle("1")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual((self.tree / "lib" / RUNTIME).read_bytes(), b"runtime fixture")
        self.assertEqual((self.tree / "licenses/EOS/ThirdPartySoftwareNotice.txt").read_text(), "notice fixture")

    def test_eos_build_without_player_config_fails(self):
        result = self.bundle("1")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("eos.cfg is missing", result.stderr)
        self.assertFalse((self.tree / "lib" / RUNTIME).exists())

    def test_eos_build_without_notices_fails(self):
        self.config.write_text("OWW_EOS_PRODUCT_ID=fixture\n")
        (self.root / "data/eos/ThirdPartyNotices/ThirdPartySoftwareNotice.txt").unlink()
        result = self.bundle("1")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("ThirdPartySoftwareNotice.txt is missing", result.stderr)

    def test_sdk_free_build_adds_nothing(self):
        result = self.bundle("0")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertFalse((self.tree / "licenses").exists())
        self.assertFalse((self.tree / "lib" / RUNTIME).exists())

    def test_sdk_free_package_refuses_a_left_over_config_or_runtime(self):
        self.config.write_text("OWW_EOS_CLIENT_SECRET=fixture\n")
        self.assertNotEqual(self.bundle("0").returncode, 0)
        self.config.unlink()
        (self.tree / "lib" / RUNTIME).write_bytes(b"stale runtime")
        self.assertNotEqual(self.bundle("0").returncode, 0)


if __name__ == "__main__":
    unittest.main()

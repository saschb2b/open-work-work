#!/usr/bin/env python3
"""tools/update_manifest.py: the update.json the game reads (docs/updates.md), from made-up release files."""

import hashlib
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("update_manifest", ROOT / "tools/update_manifest.py")
tool = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(tool)


class UpdateManifestTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.dist = Path(self.directory.name)
        for i, name in enumerate(tool.FILES.values()):
            (self.dist / name).write_bytes(b"release file %d" % i)

    def test_every_platform_file_with_size_and_sha256(self):
        out = subprocess.run([sys.executable, str(ROOT / "tools/update_manifest.py"), "v0.2.0", str(self.dist)],
                             check=True, capture_output=True, text=True).stdout
        data = json.loads(out)
        self.assertEqual(data["version"], "0.2.0")
        self.assertEqual(data["tag"], "v0.2.0")
        self.assertEqual(data["protocol"], tool.protocol())
        self.assertEqual(data["notes"], "https://github.com/saschb2b/open-work-work/releases/tag/v0.2.0")
        for key, name in tool.FILES.items():
            body = (self.dist / name).read_bytes()
            self.assertEqual(data["files"][key], {"name": name, "size": len(body),
                                                  "sha256": hashlib.sha256(body).hexdigest()})
        self.assertNotIn("url", out)  # the game builds the address from the tag

    def test_refuses_a_non_release_tag_or_a_missing_file(self):
        for tag in ("0.2.0", "v0.2", "v0.2.0-rc1", "dev"):
            with self.assertRaises(SystemExit):
                tool.manifest(tag, self.dist)
        (self.dist / tool.FILES["windows-x64"]).unlink()
        with self.assertRaises(SystemExit) as raised:
            tool.manifest("v0.2.0", self.dist)
        self.assertIn("windows", str(raised.exception))

    def test_platform_keys_and_names_match_the_game_and_the_workflow(self):
        header = (ROOT / "common/update.h").read_text()
        self.assertEqual(set(re.findall(r'#define UPD_PLATFORM(?:_APPIMAGE)? "([^"]+)"', header)), set(tool.FILES))
        workflow = (ROOT / ".github/workflows/release.yml").read_text()
        for name in tool.FILES.values():
            self.assertIn(name, workflow)
        test = (ROOT / "tests/test_update.c").read_text()  # the C test's sample is this tool's shape
        for key, name in tool.FILES.items():
            self.assertIn(f'\\"{key}\\"', test)
            self.assertIn(f'\\"name\\": \\"{name}\\"', test)

    def test_protocol_comes_from_net_h(self):
        root = Path(self.directory.name) / "repo"
        (root / "common").mkdir(parents=True)
        (root / "common/net.h").write_text("#define BZ_PROTOCOL_VERSION 31 // v31 something\n")
        self.assertEqual(tool.protocol(root), 31)
        (root / "common/net.h").write_text("/* none */\n")
        with self.assertRaises(SystemExit):
            tool.protocol(root)


if __name__ == "__main__":
    unittest.main()

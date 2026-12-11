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
        self.names = tool.file_names("0.2.0")
        # the release files of 0.2.0 and of 0.3.0, which the What's New tests take
        for i, name in enumerate([*self.names.values(), *tool.file_names("0.3.0").values()]):
            (self.dist / name).write_bytes(b"release file %d" % i)

    def test_every_platform_file_with_size_and_sha256(self):
        out = subprocess.run([sys.executable, str(ROOT / "tools/update_manifest.py"), "v0.2.0", str(self.dist)],
                             check=True, capture_output=True, text=True).stdout
        data = json.loads(out)
        self.assertEqual(data["version"], "0.2.0")
        self.assertEqual(data["tag"], "v0.2.0")
        self.assertEqual(data["protocol"], tool.protocol())
        self.assertEqual(data["notes"], "https://github.com/saschb2b/open-work-work/releases/tag/v0.2.0")
        for key, name in self.names.items():
            self.assertIn("0.2.0", name)  # every file names its version
            body = (self.dist / name).read_bytes()
            self.assertEqual(data["files"][key], {"name": name, "size": len(body),
                                                  "sha256": hashlib.sha256(body).hexdigest()})
        self.assertNotIn("url", out)  # the game builds the address from the tag

    def test_refuses_a_non_release_tag_or_a_missing_file(self):
        for tag in ("0.2.0", "v0.2", "v0.2.0-rc1", "dev"):
            with self.assertRaises(SystemExit):
                tool.manifest(tag, self.dist)
        with self.assertRaises(SystemExit) as raised:  # another version's files are not this release's
            tool.manifest("v0.2.1", self.dist)
        self.assertIn("0.2.1", str(raised.exception))
        (self.dist / self.names["windows-x64"]).unlink()
        with self.assertRaises(SystemExit) as raised:
            tool.manifest("v0.2.0", self.dist)
        self.assertIn("windows", str(raised.exception))

    def test_platform_keys_and_names_match_the_game_and_the_workflow(self):
        header = (ROOT / "common/update.h").read_text()
        self.assertEqual(set(re.findall(r'#define UPD_PLATFORM(?:_APPIMAGE)? "([^"]+)"', header)), set(tool.FILES))
        workflow = (ROOT / ".github/workflows/release.yml").read_text()
        for name in tool.file_names("${{ env.VERSION }}").values():
            self.assertIn(name, workflow)
        packaging = "".join((ROOT / f"dist-scripts/{os}/package.sh").read_text() for os in ("linux", "windows"))
        for name in tool.file_names("$version").values():  # what package.sh writes is what update.json names
            self.assertIn(name, packaging)
        test = (ROOT / "tests/test_update.c").read_text()  # the C test's sample is this tool's shape
        for key, name in self.names.items():
            self.assertIn(f'\\"{key}\\"', test)
            self.assertIn(f'\\"name\\": \\"{name}\\"', test)
        for key in ("title", "entries"):
            self.assertIn(f'\\"{key}\\"', test)

    def repo(self, files):
        root = Path(self.directory.name) / "repo"
        for name, text in {"common/net.h": "#define BZ_PROTOCOL_VERSION 31 // v31\n", **files}.items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_text(text, encoding="utf-8")
        return root

    def test_whats_new_comes_from_the_release_page(self):
        root = self.repo({"docs/releases/v0.3.0.md": (
            "# Open Work Work 0.3.0\n\n<h2 align=\"center\">The <i>launcher</i> opens every start.</h2>\n\n"
            "## 🚀 Start playing\n\n### A [launcher](../launcher.md) with `Play` &amp; What's New\n\nText.\n\n"
            "### The <b>Editor</b> waits for its module\n"),
            "CHANGELOG.md": "## 0.3.0 (2026-12-03)\n\n- **Not this one.** The page wins.\n"})
        data = tool.manifest("v0.3.0", self.dist, root)
        self.assertEqual(data["title"], "The launcher opens every start")
        self.assertEqual(data["entries"], ["A launcher with Play & What's New", "The Editor waits for its module"])

    def test_whats_new_falls_back_to_the_changelog(self):
        root = self.repo({"CHANGELOG.md": (
            "## Unreleased\n\n## 0.3.0 (2026-12-03)\n\nOne launcher for every start. Saves still load.\n\n"
            "- **The launcher opens every start.** It shows the install.\n- **`-play` goes past it.** As before.\n"
            "## 0.2.0 (2026-12-02)\n\n- **Older.** No.\n")})
        data = tool.manifest("v0.3.0", self.dist, root)
        self.assertEqual(data["title"], "One launcher for every start")
        self.assertEqual(data["entries"], ["The launcher opens every start", "-play goes past it"])

    def test_a_release_without_notes_has_no_whats_new(self):
        root = self.repo({"CHANGELOG.md": "## Unreleased\n"})
        data = tool.manifest("v0.3.0", self.dist, root)
        self.assertNotIn("title", data)
        self.assertNotIn("entries", data)
        self.assertEqual(data["version"], "0.3.0")

    def test_bundled_notes_selects_version_or_latest_for_dev(self):
        root = self.repo({
            "docs/releases/v0.4.0.md": "# Open Work Work 0.4.0\n\n<h2>Older release.</h2>\n\n### Old item\n",
            "docs/releases/v0.5.0.md": "# Open Work Work 0.5.0\n\n<h2>Latest release.</h2>\n\n### New item\n",
        })
        exact = tool.bundled_notes("0.4.0", root)
        self.assertEqual(exact["tag"], "v0.4.0")
        self.assertEqual(exact["title"], "Older release")
        self.assertEqual(exact["entries"], ["Old item"])
        dev = tool.bundled_notes("dev", root)
        self.assertEqual(dev["tag"], "v0.5.0")
        self.assertEqual(dev["title"], "Latest release")
        self.assertEqual(dev["entries"], ["New item"])
        out_file = Path(self.directory.name) / "release-notes.json"
        subprocess.run([sys.executable, str(ROOT / "tools/update_manifest.py"), "--notes", "0.5.0", str(out_file)],
                       check=True)
        shipped = json.loads(out_file.read_text(encoding="utf-8"))
        self.assertEqual(shipped["tag"], "v0.5.0")
        self.assertTrue(shipped["title"])
        self.assertTrue(shipped["entries"])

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

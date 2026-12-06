#!/usr/bin/env python3
"""tools/changelog.py: the unreleased entries, one file per pull request, folded into CHANGELOG.md at a release."""

import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("changelog", ROOT / "tools/changelog.py")
tool = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(tool)

CHANGELOG = """# Changelog

Releases, newest first.

## Unreleased

- **An entry from before the fragments.** It was written into this file
  and is released with the rest.

## 0.2.0 (2026-12-02)

- **Old news.** Already out.
"""


class ChangelogTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.root = Path(self.directory.name)
        (self.root / "CHANGELOG.md").write_text(CHANGELOG, encoding="utf-8", newline="\n")
        (self.root / tool.FRAGMENT_DIR).mkdir()
        (self.root / tool.FRAGMENT_DIR / "README.md").write_text("# Not an entry\n", encoding="utf-8")

    def fragment(self, name, text):
        (self.root / tool.FRAGMENT_DIR / name).write_text(text, encoding="utf-8", newline="\n")

    def test_a_fragment_becomes_a_bullet_with_indented_continuation(self):
        self.fragment("ships-fire.md", "**Ships fire.** Every cannon fires\non its own cooldown.\n")
        self.assertEqual(tool.fragment_bullets(self.root), ["- **Ships fire.** Every cannon fires\n  on its own cooldown."])

    def test_two_paragraphs_are_two_entries_and_crlf_reads_the_same(self):
        self.fragment("two.md", "**One.** First.\r\n\r\n**Two.** Second.\r\n")
        self.assertEqual(tool.fragment_bullets(self.root), ["- **One.** First.", "- **Two.** Second."])

    def test_unreleased_is_the_fragments_then_the_entries_still_in_the_changelog(self):
        self.fragment("waves.md", "**Waves start.** They do.\n")
        text = tool.unreleased(self.root)
        self.assertTrue(text.startswith("- **Waves start.** They do.\n- **An entry from before the fragments.**"))
        self.assertNotIn("Old news", text)
        self.assertNotIn("Not an entry", text)  # the folder's README is not a fragment

    def test_malformed_fragments_are_named(self):
        cases = {
            "Ships_Fire.md": ("**Fine.** Text.\n", "lower case with dashes"),
            "empty.md": ("\n\n", "empty"),
            "bullet.md": ("- **Listed.** Text.\n", "without a list marker"),
            "heading.md": ("## Heading\n", "without a list marker"),
            "plain.md": ("Ships fire now.\n", "bold lead sentence"),
            "no-stop.md": ("**Ships fire** now.\n", "bold lead sentence"),
        }
        for name, (text, expected) in cases.items():
            with self.subTest(name=name):
                found = tool.problems(name, text)
                self.assertEqual(len(found), 1, found)
                self.assertIn(expected, found[0])
                self.assertTrue(found[0].startswith(f"{tool.FRAGMENT_DIR}/{name}: "))
        self.assertEqual(tool.problems("ships-fire.md", "**Ships fire!** Text.\n\n**And sink.** More.\n"), [])

    def test_release_moves_every_entry_under_the_version_and_deletes_the_fragments(self):
        self.fragment("waves.md", "**Waves start.** They do.\n")
        with self.assertRaises(SystemExit) as nothing:
            tool.release("0.2.0", "2026-12-24", self.root)
        self.assertIn("already has a section", str(nothing.exception))
        self.assertEqual(tool.release("0.3.0", "2026-12-24", self.root), 0)
        text = (self.root / "CHANGELOG.md").read_text(encoding="utf-8")
        self.assertIn("## Unreleased\n\n## 0.3.0 (2026-12-24)\n\n- **Waves start.** They do.\n"
                      "- **An entry from before the fragments.** It was written into this file\n"
                      "  and is released with the rest.\n\n## 0.2.0 (2026-12-02)\n\n- **Old news.** Already out.\n", text)
        self.assertTrue(text.startswith("# Changelog\n\nReleases, newest first.\n\n## Unreleased\n"))
        self.assertEqual(tool.fragment_paths(self.root), [])
        self.assertTrue((self.root / tool.FRAGMENT_DIR / "README.md").exists())
        self.assertEqual(tool.unreleased(self.root), "")

    def test_release_refuses_bad_input_and_changes_nothing(self):
        before = (self.root / "CHANGELOG.md").read_text(encoding="utf-8")
        self.fragment("plain.md", "Ships fire now.\n")
        for version, expected in (("0.3", "not a version"), ("0.3.0", "bold lead sentence")):
            with self.subTest(version=version), self.assertRaises(SystemExit) as refused:
                tool.release(version, "2026-12-24", self.root)
            self.assertIn(expected, str(refused.exception))
        self.assertEqual((self.root / "CHANGELOG.md").read_text(encoding="utf-8"), before)
        self.assertEqual(len(tool.fragment_paths(self.root)), 1)

    def test_release_with_nothing_to_release_refuses(self):
        (self.root / "CHANGELOG.md").write_text("# Changelog\n\n## Unreleased\n\n## 0.2.0 (2026-12-02)\n\n- **Old.** x\n",
                                                encoding="utf-8", newline="\n")
        with self.assertRaises(SystemExit) as refused:
            tool.release("0.3.0", "2026-12-24", self.root)
        self.assertIn("nothing to release", str(refused.exception))

    def test_the_repository_s_own_fragments_pass(self):
        out = subprocess.run([sys.executable, "-I", str(ROOT / "tools/changelog.py"), "--check"], capture_output=True,
                             text=True)
        self.assertEqual(out.returncode, 0, out.stdout + out.stderr)


if __name__ == "__main__":
    unittest.main()

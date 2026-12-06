#!/usr/bin/env python3
"""tools/changelog.py: entry files fold into CHANGELOG.md at a release, and malformed ones are named."""
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import changelog  # noqa: E402
import release_notes  # noqa: E402

LOG = "# Changelog\n\nIntro.\n\n## Unreleased\n\n- **Old way.** Still under the heading.\n\n## 0.2.0 (2026-12-02)\n\n- **Before.** Kept.\n"


class ChangelogTest(unittest.TestCase):
    def repo(self, files):
        root = tempfile.mkdtemp()
        for name, text in files.items():
            path = os.path.join(root, name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
        return root

    def read(self, root, name="CHANGELOG.md"):
        with open(os.path.join(root, name), encoding="utf-8") as f:
            return f.read()

    def test_release_folds_files_and_the_old_section(self):
        root = self.repo({"CHANGELOG.md": LOG,
                          "changelog.d/README.md": "# How\n",
                          "changelog.d/b-trees.md": "- **Trees blink.** As in Warcraft III.\n",
                          "changelog.d/a-sobi.md": "- **Sobi Mask works.** Mana comes back\n  faster.\n"})
        gone = changelog.release("0.3.0", root, today="2026-12-07")
        self.assertEqual(gone, ["changelog.d/a-sobi.md", "changelog.d/b-trees.md"])
        self.assertEqual(self.read(root), (
            "# Changelog\n\nIntro.\n\n## Unreleased\n\n## 0.3.0 (2026-12-07)\n\n"
            "- **Sobi Mask works.** Mana comes back\n  faster.\n- **Trees blink.** As in Warcraft III.\n"
            "- **Old way.** Still under the heading.\n\n## 0.2.0 (2026-12-02)\n\n- **Before.** Kept.\n"))
        self.assertEqual(os.listdir(os.path.join(root, "changelog.d")), ["README.md"])
        # The release's own tooling reads the section the fold wrote.
        self.assertEqual(release_notes.source("v0.3.0", root)[1].count("- **"), 3)
        self.assertEqual(changelog.unreleased(root), "")

    def test_release_refuses_an_empty_release(self):
        root = self.repo({"CHANGELOG.md": "# Changelog\n\n## Unreleased\n\n## 0.2.0 (2026-12-02)\n\n- **Before.** Kept.\n"})
        with self.assertRaises(SystemExit):
            changelog.release("0.3.0", root)

    def test_release_without_older_sections(self):
        root = self.repo({"CHANGELOG.md": "# Changelog\n\n## Unreleased\n", "changelog.d/x.md": "- **First.** Entry.\n"})
        changelog.release("0.1.0", root, today="2026-12-07")
        self.assertEqual(self.read(root), "# Changelog\n\n## Unreleased\n\n## 0.1.0 (2026-12-07)\n\n- **First.** Entry.\n")

    def test_malformed_files_are_named_and_block_a_release(self):
        root = self.repo({"CHANGELOG.md": LOG,
                          "changelog.d/plain.md": "Trees blink.\n",
                          "changelog.d/flush.md": "- **Lead.** First line\nsecond line at the margin.\n",
                          "changelog.d/gap.md": "- **One.** A.\n\n- **Two.** B.\n",
                          "changelog.d/two.md": "- **One.** A.\n- **Two.** B.\n"})
        self.assertEqual(list(changelog.problems(root)), [
            "changelog.d/flush.md:2: continuation lines are indented by two spaces",
            "changelog.d/gap.md:2: no blank lines inside an entry file",
            "changelog.d/plain.md: must start with '- **Bold lead sentence.**'"])
        with self.assertRaises(SystemExit):
            changelog.release("0.3.0", root)
        self.assertEqual(self.read(root), LOG)


if __name__ == "__main__":
    unittest.main()

"""The launcher's offline copy and update.json should tell the same story as a release page."""
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import update_manifest as tool


class LauncherNotes(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.page = self.root / "docs/releases/v1.2.3.md"
        self.page.parent.mkdir(parents=True)
        self.page.write_text("""# A release
<p align="center"><img src="../images/v1.2.3/opener.jpg" alt="Cover"></p>
<h2 align="center">On your way.</h2>
<p align="center">Find your **favourite** map.</p>
<p align="center">Saves still load. Report bugs on <a href="https://example.org/issues">GitHub</a>.</p>

---
## ✨ Highlights
### Open a map.

Try a [shortcut](../path.md)
or use `File`.

### Start playing.
<p><img src="../images/v1.2.3/second.jpg"></p>

It's ready &amp; waiting.

## 🧭 Everything else
<details markdown>
<summary><b>Looks and sound</b> (2)</summary>

- Music resumes.
- Lines are
  easier to read.

</details>

## 🔧 Fixes

- Saves work.
""", encoding="utf-8")

    def test_release_keeps_the_story_and_the_folded_changes(self):
        news = tool.news("v1.2.3", self.root)
        self.assertEqual(news["entries"], ["Open a map", "Start playing"])
        self.assertIn("details", news)
        self.assertEqual(news["details"], ["Try a shortcut or use File.", "It's ready & waiting."])
        self.assertEqual(news["intro"], "Find your favourite map.")
        self.assertEqual(news["notice"], "Saves still load.")
        self.assertEqual(news["sections"], [
            {"title": "Looks and sound", "entries": ["Music resumes.", "Lines are easier to read."]},
            {"title": "Fixes", "entries": ["Saves work."]},
        ])
        self.assertNotIn("pictures", news)
        self.assertNotIn("src=", json.dumps(news))

    def test_only_local_page_images_ship_and_stale_slots_go_away(self):
        images = self.root / "docs/images/v1.2.3"
        images.mkdir(parents=True)
        (images / "opener.jpg").write_bytes(b"cover")
        (images / "second.jpg").write_bytes(b"inline")
        folder = self.root / "out"
        data = tool.bundled_notes("dev", self.root, folder)
        self.assertEqual(data.pop("pictures"), 3)
        self.assertEqual(data, {"tag": "v1.2.3", **tool.news("v1.2.3", self.root)})
        self.assertEqual((folder / "release/0.jpg").read_bytes(), b"cover")
        self.assertEqual((folder / "release/1.jpg").read_bytes(), b"inline")
        self.page.write_text(self.page.read_text(encoding="utf-8").replace("../images/", "https://example.org/"),
                             encoding="utf-8")
        self.assertEqual(tool.bundled_notes("dev", self.root, folder)["pictures"], 0)
        self.assertFalse(list((folder / "release").iterdir()))

    def test_release_stays_readable_by_installed_launchers(self):
        data = {"entries": ["Old style"]}
        self.assertEqual(json.loads(tool.encode(data)), data)
        with self.assertRaisesRegex(SystemExit, "too large"):
            tool.encode({"intro": "é" * 32768})


if __name__ == "__main__":
    unittest.main()

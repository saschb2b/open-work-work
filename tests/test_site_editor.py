"""The product tour and the old wiki bookmarks share an editor URL prefix."""
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class EditorPageTest(unittest.TestCase):
    def test_tour_survives_wiki_redirects(self):
        with tempfile.TemporaryDirectory() as tmp:
            site = Path(tmp)
            for path in ("editor", "editor/terrain"):
                folder = site / "docs" / path
                folder.mkdir(parents=True)
                (folder / "index.html").write_text("wiki", encoding="utf-8", newline="\n")
            subprocess.run([sys.executable, ROOT / "tools/build_site.py", site], check=True)
            tour = (site / "editor/index.html").read_text(encoding="utf-8")
            self.assertIn('href="../download/"', tour)
            self.assertIn('href="../docs/editor/', tour)
            self.assertIn("data-lightbox", tour)
            self.assertIn("open-work-work/editor/</loc>", (site / "sitemap.xml").read_text(encoding="utf-8"))
            redirect = (site / "editor/terrain/index.html").read_text(encoding="utf-8")
            self.assertIn("../../docs/editor/terrain/", redirect)

"""Exercise the published dashboard with offline and paginated GitHub inputs."""
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def report(number, *labels, closed=None):
    return dict(number=number, labels=[dict(name=name) for name in ("parity", *labels)],
                created_at="2026-12-01T10:00:00Z", closed_at=closed, title="<script>alert(1)</script>")


class ParityTest(unittest.TestCase):
    def build(self, pages=None):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        site = Path(tmp.name)
        command = [sys.executable, ROOT / "tools/build_site.py", site]
        if pages is not None:
            fixture = site / "issues.json"
            fixture.write_text(json.dumps(pages), encoding="utf-8", newline="\n")
            command.extend(["--issues", fixture])
        subprocess.run(command, check=True)
        home = (site / "index.html").read_text(encoding="utf-8")
        self.assertIn('href="parity/"', home)
        self.assertIn("/parity/</loc>", (site / "sitemap.xml").read_text(encoding="utf-8"))
        return home, (site / "parity/index.html").read_text(encoding="utf-8")

    def test_paginated_snapshot(self):
        pages = [[report(1, "needs-measurement", "ai"), dict(report(2), pull_request={})],
                 [report(3, "priority:high"), report(4, "priority:high", closed="2026-12-02T10:00:00Z")]]
        home, page = self.build(pages)
        for html in (home, page):
            self.assertIn("<strong>2</strong>Open reports", html)
            self.assertIn("<strong>1</strong>High priority", html)
            self.assertIn("<strong>1</strong>Need measurement", html)
            self.assertNotIn("<script>alert", html)
        self.assertIn("3 filed", page)
        self.assertIn("1 closed", page)
        self.assertIn("label%3Aai%20label%3Aneeds-measurement", page)
        self.assertIn('aria-label="Computer players, Need measurement, 1"', page)
        self.assertIn("84 entries reached", page)
        self.assertIn("51 own endings", page)
        self.assertIn("33 scripted", page)

    def test_offline(self):
        home, page = self.build()
        for html in (home, page):
            self.assertIn("View open reports", html)
            self.assertNotIn("<strong>0</strong>Open reports", html)

    def test_no_events_and_same_instant(self):
        for pages in ([[]], [[report(5, closed="2026-12-01T10:00:00Z")]]):
            home, page = self.build(pages)
            self.assertIn("<strong>0</strong>Open reports", home)
            self.assertIn("0</strong>Need measurement", page)


if __name__ == "__main__":
    unittest.main()

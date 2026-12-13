"""Verify the static release evidence before the browser updates the version badge."""
import json
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class ReleaseParityTest(unittest.TestCase):
    def test_rebuild_refreshes_both_pages(self):
        changelog = (ROOT / "CHANGELOG.md").read_text(encoding="utf-8")
        version = re.search(r"^## (\d+\.\d+\.\d+) ", changelog, re.M)[1]
        with tempfile.TemporaryDirectory() as tmp:
            snapshot = Path(tmp) / "reports.json"
            site = Path(tmp) / "site"
            issue = dict(number=90000, title="Example", created_at="2026-12-13T10:00:00Z",
                         closed_at=None, labels=dict(nodes=[]), timelineItems=dict(nodes=[]))
            pages = [dict(data=dict(repository=dict(issues=dict(nodes=[issue]))))]
            for closed_at, open_count in [(None, 1), ("2026-12-13T11:00:00Z", 0)]:
                issue["closed_at"] = closed_at
                snapshot.write_text(json.dumps(pages), encoding="utf-8", newline="\n")
                subprocess.run([sys.executable, ROOT / "tools/build_site.py", site, "--issues", snapshot],
                               check=True)
                home = (site / "index.html").read_text(encoding="utf-8")
                parity = (site / "parity/index.html").read_text(encoding="utf-8")
                for html in (home, parity):
                    self.assertIn(f"<strong>{open_count}</strong>Open reports", html)
                self.assertIn(f'/releases/tag/v{version}"', parity)
                self.assertIn(f"<b>{1 - open_count} closed</b>", parity)
                self.assertEqual(parity.count('data-issue="90000"'), 1)


if __name__ == "__main__":
    unittest.main()

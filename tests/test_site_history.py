"""Historical behavior counts stay distinct from the GitHub queue."""
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class HistoryTest(unittest.TestCase):
    def render(self, issues=None):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)
            command = [sys.executable, ROOT / "tools/build_site.py", path]
            if issues is not None:
                fixture = path / "reports.json"
                fixture.write_text(json.dumps([issues]), encoding="utf-8", newline="\n")
                command.extend(["--issues", fixture])
            subprocess.run(command, check=True)
            return (path / "parity/index.html").read_text(encoding="utf-8")

    def test_from_fork(self):
        page = self.render()
        self.assertIn('id="history-chart"', page)
        self.assertIn("01d7074dcf3ab0a1995ea4a471ee3a5bcead070d", page)
        self.assertIn("2026-12-01", page)
        self.assertIn("releases/tag/v0.2.0", page)
        self.assertIn("releases/tag/v0.9.0", page)
        self.assertIn("/pull/337", page)
        self.assertIn("/issues/308", page)
        speed = page.split('data-issue="308"', 1)[1].split("</tr>", 1)[0]
        self.assertIn("2026-12-02", speed)
        self.assertIn("2026-12-10", speed)
        self.assertIn("/pull/14", speed)
        # A match that needed no correction must not get an implementation date.
        uphill = page.split('data-issue="590"', 1)[1].split("</tr>", 1)[0]
        self.assertIn('data-stage="matched"', uphill)
        self.assertRegex(uphill, r"<td>—</td>\s*<td>—</td>\s*<td>2026-12-13</td>")
        self.assertIn("/pull/669", uphill)

    def test_import_never_promotes_a_closure_or_counts_a_migration_twice(self):
        def issue(number):
            return dict(number=number, created_at="2026-12-12T21:16:43Z",
                        closed_at="2026-12-13T04:00:00Z", labels=[dict(name="gameplay")],
                        title="<script>alert(1)</script>")

        page = self.render([issue(587), issue(90000), dict(issue(90001), pull_request={})])
        self.assertEqual(page.count('data-issue="587"'), 1)
        self.assertNotIn('data-issue="90001"', page)
        self.assertNotIn("<script>alert", page)
        self.assertIn('data-issue="90000" data-stage="recorded"', page)
        self.assertIn('data-issue="587" data-stage="matched"', page)

    def test_only_a_merged_runtime_change_counts(self):
        repository = {"nameWithOwner": "example/game"}
        issues = []
        for number, path in enumerate(["docs/a.md", "games/warcraft-3/game/tests/t_a.c",
                                       "games/warcraft-3/game/skills/s_a.c"], 80000):
            closer = dict(number=number + 10, baseRefName="dev", repository=repository.copy(),
                          mergedAt="2026-12-14T01:00:00Z", files=dict(nodes=[dict(path=path)]))
            issues.append(dict(number=number, created_at="2026-12-13T23:00:00Z",
                               closed_at="2026-12-14T01:00:01Z", title="Example",
                               labels=dict(nodes=[]), timelineItems=dict(nodes=[dict(closer=closer)])))
        repository["issues"] = dict(nodes=issues)
        page = self.render(dict(data=dict(repository=repository)))
        self.assertIn('data-issue="80000" data-stage="recorded"', page)
        self.assertIn('data-issue="80001" data-stage="recorded"', page)
        self.assertIn('data-issue="80002" data-stage="changed"', page)
        self.assertIn("/pull/80012", page)


if __name__ == "__main__":
    unittest.main()

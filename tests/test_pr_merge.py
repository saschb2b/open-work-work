#!/usr/bin/env python3
"""tools/pr_merge.py: a pull request merges only when dev cannot break from it, against a scripted `gh`."""

import importlib.util
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("pr_merge", ROOT / "tools/pr_merge.py")
tool = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(tool)

HEAD = "0123456789abcdef0123456789abcdef01234567"


class FakeGh:
    """Answers the three questions the tool asks and records every call."""

    def __init__(self, behind=0, dev="success", **pr):
        self.calls = []
        self.behind, self.dev = behind, dev
        self.pr = {"number": 7, "title": "Ships fire", "state": "OPEN", "isDraft": False, "baseRefName": "dev",
                   "headRefName": "ships", "headRefOid": HEAD, "body": "Ships fire now.",
                   "statusCheckRollup": [
                       {"__typename": "CheckRun", "name": "lint", "status": "COMPLETED", "conclusion": "SUCCESS"},
                       {"__typename": "CheckRun", "name": "docs", "status": "COMPLETED", "conclusion": "SKIPPED"},
                       {"__typename": "StatusContext", "context": "pages", "state": "SUCCESS"}], **pr}

    def __call__(self, *args):
        self.calls.append(args)
        if args[:2] == ("pr", "view"):
            return json.dumps(self.pr)
        if args[0] == "api":
            assert args[1].endswith(f"/compare/dev...{HEAD}"), args
            return json.dumps({"behind_by": self.behind, "ahead_by": 3})
        if args[:2] == ("run", "list"):
            return json.dumps([{"conclusion": self.dev, "headSha": "feedfacefeedface", "url": "https://x/run/1"}])
        if args[:2] == ("pr", "merge"):
            return ""
        raise AssertionError(args)

    def merges(self):
        return [call for call in self.calls if call[:2] == ("pr", "merge")]


class PrMergeTests(unittest.TestCase):
    def refused(self, expected, allow=None, **state):
        fake = FakeGh(**state)
        ok, text = tool.merge(7, fake, **(allow or {}))
        self.assertFalse(ok, text)
        self.assertIn(expected, text)
        self.assertEqual(fake.merges(), [], "a refused pull request must not reach gh pr merge")
        return text

    def test_a_ready_pull_request_merges_as_a_merge_commit_pinned_to_its_head(self):
        fake = FakeGh()
        ok, text = tool.merge(7, fake)
        self.assertTrue(ok, text)
        self.assertEqual(fake.merges(), [("pr", "merge", "7", "--merge", "--match-head-commit", HEAD)])
        self.assertIn("#7 merged into dev", text)

    def test_a_branch_behind_dev_is_refused_with_what_to_run(self):
        text = self.refused("lacks 2 commit(s) of dev", behind=2)
        self.assertIn("git merge origin/dev", text)

    def test_a_red_dev_takes_only_its_repair(self):
        text = self.refused("dev is red at feedface", dev="failure")
        self.assertIn('gh pr list --base dev --search "Fix dev in:title"', text)  # two agents repaired #79 twice
        fake = FakeGh(dev="failure")
        self.assertTrue(tool.merge(7, fake, fixes_dev=True)[0])
        self.assertEqual(len(fake.merges()), 1)

    def test_a_dev_run_in_progress_does_not_block(self):
        self.assertTrue(tool.merge(7, FakeGh(dev=None))[0])

    def test_failing_running_and_missing_checks_are_refused(self):
        failing = {"__typename": "CheckRun", "name": "build and test (Linux)", "status": "COMPLETED",
                   "conclusion": "FAILURE"}
        running = {"__typename": "CheckRun", "name": "release build (Windows)", "status": "IN_PROGRESS",
                   "conclusion": None}
        waiting = {"__typename": "StatusContext", "context": "pages", "state": "PENDING"}
        self.refused("failing checks: build and test (Linux)", statusCheckRollup=[failing])
        self.refused("still running: release build (Windows)", statusCheckRollup=[running])
        self.refused("still running: pages", statusCheckRollup=[waiting])
        self.refused("has no checks on 01234567", statusCheckRollup=[])

    def test_an_open_owner_decision_waits_for_the_owner(self):
        body = "Sight widens.\n\n**Decision for the owner:** cap the range at 1800?"
        self.refused("asks for a decision of the owner", body=body)
        self.assertTrue(tool.merge(7, FakeGh(body=body), owner_decided=True)[0])

    def test_drafts_other_bases_and_closed_pull_requests_are_refused(self):
        self.refused("#7 is a draft", isDraft=True)
        self.refused("targets main", baseRefName="main")
        self.refused("#7 is merged", state="MERGED")

    def test_every_reason_is_reported_at_once(self):
        text = self.refused("lacks 1 commit(s)", behind=1, dev="failure", isDraft=True)
        self.assertEqual(len(text.splitlines()), 3, text)

    def test_check_reports_without_merging(self):
        fake = FakeGh()
        found, pr = tool.problems(7, fake)
        self.assertEqual(found, [])
        self.assertEqual(pr["headRefOid"], HEAD)
        self.assertEqual(fake.merges(), [])


if __name__ == "__main__":
    unittest.main()

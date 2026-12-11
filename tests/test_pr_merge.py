#!/usr/bin/env python3
"""tools/pr_merge.py: a pull request merges after the checks of docs/pull-requests.md, against a scripted `gh`."""

import importlib.util
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("pr_merge", ROOT / "tools/pr_merge.py")
tool = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(tool)
tool.MERGEABLE_WAIT = 0  # no waiting between asks in a test

HEAD ="0123456789abcdef0123456789abcdef01234567"


class FakeGh:
    """Answers what the tool asks of gh and records every call. `shared` is what both_changed would find."""

    def __init__(self, dev="success", shared=(), **pr):
        self.calls = []
        self.dev, self.shared = dev, list(shared)
        self.pr = {"number": 7, "title": "Ships fire", "state": "OPEN", "isDraft": False, "baseRefName": "dev",
                   "headRefName": "ships", "headRefOid": HEAD, "body": "Ships fire now.", "mergeable": "MERGEABLE",
                   "statusCheckRollup": [
                       {"__typename": "CheckRun", "name": "lint", "status": "COMPLETED", "conclusion": "SUCCESS"},
                       {"__typename": "CheckRun", "name": "docs", "status": "COMPLETED", "conclusion": "SKIPPED"},
                       {"__typename": "StatusContext", "context": "pages", "state": "SUCCESS"}], **pr}

    def __call__(self, *args):
        self.calls.append(args)
        if args[:2] == ("pr", "view"):
            return json.dumps(self.pr)
        if args[:2] == ("run", "list"):
            return json.dumps([{"conclusion": self.dev, "headSha": "feedfacefeedface", "url": "https://x/run/1"}])
        if args[:2] == ("pr", "merge"):
            return ""
        raise AssertionError(args)

    def overlap(self, head):
        assert head == HEAD, head
        return self.shared

    def merges(self):
        return [call for call in self.calls if call[:2] == ("pr", "merge")]


class PrMergeTests(unittest.TestCase):
    def merge(self, fake, **allow):
        return tool.merge(7, fake, fake.overlap, **allow)

    def refused(self, expected, allow=None, **state):
        fake = FakeGh(**state)
        ok, text = self.merge(fake, **(allow or {}))
        self.assertFalse(ok, text)
        self.assertIn(expected, text)
        self.assertEqual(fake.merges(), [], "a refused pull request must not reach gh pr merge")
        return text

    def test_a_ready_pull_request_merges_as_a_merge_commit_pinned_to_its_head(self):
        fake = FakeGh()
        ok, text = self.merge(fake)
        self.assertTrue(ok, text)
        self.assertEqual(fake.merges(), [("pr", "merge", "7", "--merge", "--match-head-commit", HEAD)])
        self.assertIn("#7 merged into dev", text)
        self.assertIn("gh run list --branch dev", text)  # the merger watches dev's run and fixes forward

    def test_a_branch_that_is_only_behind_merges_as_it_is(self):
        """dev moving is not an event: nothing here asks how far behind the branch is."""
        fake = FakeGh(shared=[])
        self.assertTrue(self.merge(fake)[0])
        self.assertFalse([call for call in fake.calls if call[0] == "api"], "no question about commits behind")

    def test_a_file_both_sides_changed_asks_for_one_merge_of_dev(self):
        text = self.refused("dev has since changed 2 file(s) #7 changes (a.c, b.h)", shared=["a.c", "b.h"])
        self.assertIn("git merge origin/dev", text)
        self.assertIn("never a rebase", text)
        many = self.refused("and 4 more", shared=[f"f{i}.c" for i in range(12)])
        self.assertIn("f7.c", many)
        self.assertNotIn("f8.c", many)

    def test_a_conflict_asks_for_one_merge_of_dev(self):
        self.refused("#7 conflicts with dev", mergeable="CONFLICTING")
        fake = FakeGh(mergeable="UNKNOWN")
        self.assertIn("has not worked out yet", self.merge(fake)[1])
        self.assertEqual(len([call for call in fake.calls if call[:2] == ("pr", "view")]), tool.MERGEABLE_TRIES)

    def test_a_red_dev_takes_only_its_fix(self):
        self.refused("dev is red at feedface", dev="failure")
        fake = FakeGh(dev="failure")
        self.assertTrue(self.merge(fake, fixes_dev=True)[0])
        self.assertEqual(len(fake.merges()), 1)

    def test_a_dev_run_in_progress_does_not_block(self):
        self.assertTrue(self.merge(FakeGh(dev=None))[0])

    def test_checks_of_the_head_commit_must_have_finished_and_passed(self):
        """#79 was merged eight seconds after its last push, #92 two minutes before its tests failed."""
        failing = {"__typename": "CheckRun", "name": "build and test (Linux)", "status": "COMPLETED",
                   "conclusion": "FAILURE"}
        running = {"__typename": "CheckRun", "name": "release build (Windows)", "status": "IN_PROGRESS",
                   "conclusion": None}
        queued = {"__typename": "CheckRun", "name": "build and test (Linux)", "status": "QUEUED", "conclusion": None}
        waiting = {"__typename": "StatusContext", "context": "pages", "state": "PENDING"}
        self.refused("failing checks: build and test (Linux)", statusCheckRollup=[failing])
        self.refused("still running: release build (Windows)", statusCheckRollup=[running])
        self.refused("still running: build and test (Linux)", statusCheckRollup=[queued])
        self.refused("still running: pages", statusCheckRollup=[waiting])
        self.refused("has no checks on 01234567 yet", statusCheckRollup=[])

    def test_an_open_owner_decision_waits_for_the_owner(self):
        body = "Sight widens.\n\n**Decision for the owner:** cap the range at 1800?"
        self.refused("asks for a decision of the owner", body=body)
        self.assertTrue(self.merge(FakeGh(body=body), owner_decided=True)[0])

    def test_drafts_other_bases_and_closed_pull_requests_are_refused(self):
        self.refused("#7 is a draft", isDraft=True)
        self.refused("targets main", baseRefName="main")
        self.refused("#7 is merged", state="MERGED")

    def test_every_reason_is_reported_at_once(self):
        text = self.refused("has since changed", shared=["a.c"], dev="failure", isDraft=True)
        self.assertEqual(len(text.splitlines()), 3, text)

    def test_arming_hands_the_wait_for_checks_to_github(self):
        """The ruleset on dev requires every CI job, so auto-merge waits for the head commit's checks itself."""
        running = {"__typename": "CheckRun", "name": "lint", "status": "IN_PROGRESS", "conclusion": None}
        fake = FakeGh(statusCheckRollup=[running], shared=["a.c"], mergeable="CONFLICTING")
        ok, text = tool.arm(7, fake)
        self.assertTrue(ok, text)
        self.assertEqual(fake.merges(), [("pr", "merge", "7", "--auto", "--merge")])
        self.assertIn("conflicts with dev now", text)

    def test_arming_refuses_what_github_would_not_stop(self):
        for state, expected in ((dict(isDraft=True), "is a draft"), (dict(baseRefName="main"), "targets main"),
                                (dict(dev="failure"), "dev is red"),
                                (dict(body="**Decision for the owner:** yes?"), "decision of the owner")):
            fake = FakeGh(**state)
            ok, text = tool.arm(7, fake)
            self.assertFalse(ok, text)
            self.assertIn(expected, text)
            self.assertEqual(fake.merges(), [])
        self.assertTrue(tool.arm(7, FakeGh(dev="failure"), fixes_dev=True)[0])

    def test_check_reports_without_merging(self):
        fake = FakeGh()
        found, pr = tool.problems(7, fake, fake.overlap)
        self.assertEqual(found, [])
        self.assertEqual(pr["headRefOid"], HEAD)
        self.assertEqual(fake.merges(), [])


if __name__ == "__main__":
    unittest.main()

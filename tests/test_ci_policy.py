"""Exercise CI's runner selection and the release check without contacting GitHub."""

import json
import os
from pathlib import Path
import subprocess
import sys
import textwrap
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import pr_merge

CI = (ROOT / ".github/workflows/ci.yml").read_text(encoding="utf-8")
SHA = "a" * 40


class Routing(unittest.TestCase):
    def scope(self, event, files="", count=1, draft=False):
        # Run the actual filter step under Actions' bash flags with the API response stubbed.
        script = CI.split("      - id: filter\n")[1].split("        run: |\n")[1].split("\n  scripts:")[0]
        result = subprocess.run(
            ["bash", "-eo", "pipefail", "-c", 'gh() { printf "%s\\n" "$FILES"; }\n' + textwrap.dedent(script)],
            env=dict(os.environ, EVENT=event, DRAFT=str(draft).lower(), CHANGED=str(count), FILES=files,
                     GITHUB_OUTPUT="/dev/stdout"),
            capture_output=True, text=True, check=True)
        return dict(line.split("=", 1) for line in result.stdout.splitlines() if "=" in line)

    def test_ordinary_pr_and_docs(self):
        for path, code in [("common/net.c", "true"), ("docs/checks.md", "false"), ("web/index.html", "false")]:
            self.assertEqual(self.scope("pull_request", path), {"code": code, "full": "false"})

    def test_build_paths_and_incomplete_lists_request_every_platform(self):
        full = {"code": "true", "full": "true"}
        for path in ["Makefile", "games/warcraft-3/game.mk", "common/macos.c", "common/sys_parent.c", "port/web/main.c",
                     "dist-scripts/windows/package.sh", ".github/workflows/ci.yml", "tools/ci/apt-packages.txt",
                     "tools/android/build_probe.py", "packaging/android/GameManifest.xml"]:
            with self.subTest(path=path):
                self.assertEqual(self.scope("pull_request", "common/net.c\n" + path, 2), full)
        self.assertEqual(self.scope("pull_request", "docs/page.md", 3000), full)
        for event in ("schedule", "workflow_dispatch"):
            self.assertEqual(self.scope(event), full)

    def test_dev_push_only_runs_linux_and_keeps_the_latest_pending_commit(self):
        self.assertIn("branches: [dev]", CI)
        self.assertIn("cron:", CI)
        self.assertIn("github.event.pull_request.number", CI.split("jobs:")[0])
        self.assertIn("github.event_name == 'push' && github.ref", CI.split("jobs:")[0])
        self.assertIn("cancel-in-progress: ${{ github.event_name == 'pull_request' }}", CI)
        for job in ("changes", "scripts", "lint", "docs", "test", "release-linux", "windows", "macos", "android", "portmaster", "browser"):
            section = CI.split(f"\n  {job}:\n")[1].split("    runs-on:")[0]
            if job == "test":
                # Only a draft skips the job: a skipped job's name is never evaluated, so a skipped ready PR would
                # report no "build and test (Linux)" and stay blocked.
                self.assertIn("if: ${{ !cancelled() && !github.event.pull_request.draft }}", section)
            elif job in ("changes", "lint"):
                self.assertIn("if: github.event_name != 'push'", section)
            else:
                self.assertIn("if: needs.changes.outputs.full == 'true'", section)

    def test_docs_only_prs_report_the_linux_check_without_building(self):
        test = CI.split("\n  test:\n")[1].split("\n  release-linux:\n")[0]
        # dev pushes skip the classifier and always test; make reads BUILD, so the flag has its own name.
        self.assertIn("RUN_TESTS: ${{ github.event_name == 'push' || needs.changes.outputs.code == 'true' }}", test)
        self.assertNotIn("\n      BUILD:", test)
        steps = test.split("    steps:")[1].split("\n      - ")[1:]
        self.assertIn("if: env.RUN_TESTS != 'true'", steps[0])
        for step in steps[1:]:
            if "actions/cache/save" in step or "upload-artifact" in step:
                continue
            with self.subTest(step=step.splitlines()[0]):
                self.assertIn("if: env.RUN_TESTS == 'true'", step)

    def test_draft_builds_resume_when_ready(self):
        self.assertEqual(self.scope("pull_request", "Makefile", draft=True), {"code": "false", "full": "false"})
        self.assertEqual(self.scope("pull_request", "Makefile", draft=False), {"code": "true", "full": "true"})
        self.assertIn("github.event.pull_request.draft && 'deferred on draft' || 'build and test (Linux)'", CI)

    def test_lightweight_checks_share_the_lint_runner_only_for_routine_prs(self):
        lint = CI.split("\n  lint:\n")[1].split("\n  docs:\n")[0]
        for job in ("scripts", "docs"):
            action = f"uses: ./.github/actions/check-{job}"
            self.assertIn(f"{action}\n        if: needs.changes.outputs.full == 'false'", lint)
            self.assertEqual(CI.count(action), 2)

    def test_nightly_failures_do_not_block_ordinary_merges(self):
        def gh(*args):
            self.assertIn(("--event", "push"), list(zip(args, args[1:])))
            return "[]"
        self.assertEqual(pr_merge.red_dev(gh, False), [])


class ReleaseGate(unittest.TestCase):
    def setUp(self):
        import oww_release
        self.tool = oww_release
        self.record = {"event": "workflow_dispatch", "headSha": SHA, "headBranch": "dev",
                       "conclusion": "success", "databaseId": 17}
        self.jobs = [{"name": name, "conclusion": "success"} for name in (
            "scripts (shellcheck, actionlint)", "lint (make lint)", "docs (mkdocs --strict)",
            "build and test (Linux)", "release build (Linux)", "release build (Windows)",
            "browser (WebAssembly)", "release build (macOS)", "release build (Android)",
            "release build (PortMaster)")]

    def gh(self, *args):
        if args[:2] == ("run", "list"):
            self.assertIn("ci.yml", args)
            self.assertIn(SHA, args)
            return json.dumps([self.record])
        self.assertEqual(args[:3], ("run", "view", "17"))
        return json.dumps({"jobs": self.jobs})

    def test_only_complete_dev_matrices_qualify(self):
        for event in ("schedule", "workflow_dispatch"):
            self.record["event"] = event
            self.tool.verify(SHA, self.gh)
        for key, value in [("event", "push"), ("event", "pull_request"), ("headSha", "b" * 40),
                           ("headBranch", "other"), ("conclusion", "failure"), ("conclusion", None)]:
            with patch.dict(self.record, {key: value}), self.assertRaises(SystemExit):
                self.tool.verify(SHA, self.gh)
        for status in ("skipped", "failure", None):
            with patch.dict(self.jobs[-1], conclusion=status), self.assertRaises(SystemExit):
                self.tool.verify(SHA, self.gh)
        self.jobs.pop()
        with self.assertRaises(SystemExit):
            self.tool.verify(SHA, self.gh)

    def test_promotion_pins_both_refs_and_stops_before_writing_on_failure(self):
        with patch.object(self.tool, "verify") as verify, patch.object(subprocess, "run") as git:
            verify.side_effect = SystemExit("no full run")
            with self.assertRaises(SystemExit):
                self.tool.promote(SHA, "0.5.0")
            git.assert_not_called()
            verify.side_effect = None
            with self.assertRaises(SystemExit):
                self.tool.promote(SHA, "dev")
            git.assert_not_called()
            self.tool.promote(SHA, "0.5.0")
            verify.assert_called_with(SHA)
            commands = [call.args[0] for call in git.call_args_list]
            self.assertIn(["git", "merge-base", "--is-ancestor", "origin/main", SHA], commands)
            self.assertIn(["git", "merge-base", "--is-ancestor", SHA, "origin/dev"], commands)
            self.assertEqual(commands[-2], ["git", "tag", "-a", "v0.5.0", "-m", "Open Work Work 0.5.0", SHA])
            self.assertEqual(commands[-1], ["git", "push", "--atomic", "origin", SHA + ":refs/heads/main",
                                            "refs/tags/v0.5.0"])

    def test_publish_requires_a_checked_commit(self):
        workflow = (ROOT / ".github/workflows/release.yml").read_text(encoding="utf-8")
        candidate = workflow.split("  candidate:\n")[1].split("  linux:\n")[0]
        self.assertIn("oww.py release-check", candidate)
        self.assertIn("if: github.event_name == 'push' || inputs.publish", candidate)
        self.assertEqual(workflow.count("needs: candidate"), 5)
        self.assertEqual(workflow.count("ref: ${{ needs.candidate.outputs.sha }}"), 6)


if __name__ == "__main__":
    unittest.main()

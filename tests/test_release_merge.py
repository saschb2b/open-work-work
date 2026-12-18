"""Run the release workflow's candidate and promotion scripts against local Git repositories."""
import os
from pathlib import Path
import subprocess
import tempfile
import textwrap
import unittest

ROOT = Path(__file__).resolve().parents[1]
WORKFLOW = (ROOT / ".github/workflows/release.yml").read_text(encoding="utf-8")


class ReleaseMerge(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.repo = Path(folder.name)
        self.git("init", "-q", "-b", "main")
        self.git("config", "user.name", "Release tests")
        self.git("config", "user.email", "test@example.org")
        self.commit("0.1.0")
        self.git("clone", "--bare", ".", "remote.git")
        self.git("remote", "add", "origin", "remote.git")
        self.git("switch", "-c", "dev")
        self.commit("0.2.0")
        self.sha = self.git("rev-parse", "HEAD")
        self.git("push", "origin", "dev")
        self.git("fetch", "origin")

    def git(self, *args):
        return subprocess.check_output(["git", *args], cwd=self.repo, text=True, stderr=subprocess.PIPE).strip()

    def commit(self, version):
        notes = self.repo / "docs/releases" / f"v{version}.md"
        notes.parent.mkdir(parents=True, exist_ok=True)
        notes.write_text(f"# Open Work Work {version}\n", encoding="utf-8")
        (self.repo / "CHANGELOG.md").write_text(f"## {version} (2026-12-16)\n", encoding="utf-8")
        self.git("add", "CHANGELOG.md", "docs")
        self.git("commit", "-m", "Release " + version)

    def step(self, name, **overrides):
        self.assertIn("      - name: " + name + "\n", WORKFLOW)
        block = WORKFLOW.split("      - name: " + name + "\n")[1].split("        run: |\n")[1]
        script = textwrap.dedent(block.split("\n      - ")[0].split("\n\n  ")[0])
        env = dict(os.environ, GITHUB_SHA=self.sha, MERGE_SHA=self.sha, BRANCH="release/0.2.0",
                   TITLE="Release 0.2.0", TAG="v0.2.0", GITHUB_OUTPUT=str(self.repo / "output"))
        return subprocess.run(["bash", "-eo", "pipefail", "-c", script], cwd=self.repo,
                              env={**env, **overrides}, text=True, capture_output=True)

    def test_release_identity_and_notes_must_agree(self):
        self.assertEqual(self.step("Check release PR").returncode, 0)
        self.assertEqual((self.repo / "output").read_text(encoding="utf-8"), f"tag=v0.2.0\nsha={self.sha}\n")
        for field in ({"TITLE": "Release 0.3.0"}, {"BRANCH": "release/dev"}, {"MERGE_SHA": "a" * 40},
                      {"BRANCH": "release/0.1.0", "TITLE": "Release 0.1.0"}):
            self.assertNotEqual(self.step("Check release PR", **field).returncode, 0)
        (self.repo / "docs/releases/v0.2.0.md").unlink()
        self.assertNotEqual(self.step("Check release PR").returncode, 0)

    def test_later_dev_merge_is_excluded_and_retry_is_safe(self):
        self.commit("0.3.0")
        self.git("push", "origin", "dev")
        for _ in range(2):
            result = self.step("Promote tested commit")
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(self.git("--git-dir=remote.git", "rev-parse", "main"), self.sha)
            self.assertEqual(self.git("--git-dir=remote.git", "rev-parse", "v0.2.0^{}"), self.sha)
            self.assertEqual(self.git("--git-dir=remote.git", "cat-file", "-t", "v0.2.0"), "tag")

    def test_unreviewed_fragments_block_publication(self):
        fragment = self.repo / "changelog.d/fixes/late.md"
        fragment.parent.mkdir(parents=True)
        fragment.write_text("- **Late fix.**\n", encoding="utf-8")
        self.git("add", "changelog.d")
        self.assertNotEqual(self.step("Check release PR").returncode, 0)

    def test_conflicting_tag_cannot_move_main(self):
        previous = self.git("rev-parse", "main")
        self.git("tag", "v0.2.0", previous)
        self.git("push", "origin", "v0.2.0")
        self.assertNotEqual(self.step("Promote tested commit").returncode, 0)
        self.assertEqual(self.git("--git-dir=remote.git", "rev-parse", "main"), previous)

    def test_only_merged_local_release_prs_can_publish_tested_artifacts(self):
        candidate, publish = WORKFLOW.split("\n  publish:\n")
        for gate in ("branches: [dev]", "types: [closed]", "github.event.pull_request.merged",
                     "github.event.pull_request.head.repo.full_name == github.repository",
                     "startsWith(github.head_ref, 'release/')", "gh api graphql --paginate --slurp",
                     "make test-site", "release_checks: true", "test-windows", "test-macos"):
            self.assertIn(gate, candidate)
        for job in ("candidate", "quality", "linux", "windows", "macos", "android", "portmaster"):
            self.assertIn(f"needs.{job}.result == 'success'", publish)
        self.assertLess(publish.index("Promote tested commit"), publish.index("gh workflow run docs.yml --ref main"))
        self.assertLess(publish.index("SHA256SUMS.txt"), publish.index("Promote tested commit"))
        ci = (ROOT / ".github/workflows/ci.yml").read_text(encoding="utf-8")
        self.assertIn("needs: [changes, scripts, lint, docs, browser, test, sanitizers]", ci)
        self.assertIn('all(. == "success")', ci)
        self.assertIn("inputs.release_checks && 'release' || github.event_name", ci)
        for job in ("release-linux", "windows", "macos", "android", "portmaster"):
            self.assertIn("&& !inputs.release_checks", ci.split(f"\n  {job}:")[1].split("    runs-on:")[0])


if __name__ == "__main__":
    unittest.main()

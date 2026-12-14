#!/usr/bin/env python3
"""tools/oww_clean.py: `oww.py clean` lists and removes only what finished sessions left, in a made-up repository
with worktrees of each kind, a made-up temp folder and scratch root, and a process list given through its seam.
make test-oww-clean runs this."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import oww_clean  # noqa: E402

IDENTITY = {"GIT_AUTHOR_NAME": "Test", "GIT_AUTHOR_EMAIL": "test@example.invalid",
            "GIT_COMMITTER_NAME": "Test", "GIT_COMMITTER_EMAIL": "test@example.invalid",
            "GIT_CONFIG_GLOBAL": os.devnull, "GIT_CONFIG_NOSYSTEM": "1"}
DEAD_PID = 1073741823  # above every pid_max: no process has it
OLD = 3 * 24 * 3600  # seconds back: older than every limit of oww_clean


def git(*args, cwd):
    return subprocess.run(["git", *args], cwd=cwd, check=True, capture_output=True, text=True).stdout.strip()


def age(path: Path, seconds: float = OLD) -> None:
    """Set back the modification time of path and of everything in it."""
    stamp = time.time() - seconds
    for top, dirs, files in os.walk(path) if path.is_dir() else []:
        for name in dirs + files:
            os.utime(os.path.join(top, name), (stamp, stamp))
    os.utime(path, (stamp, stamp))


class CleanTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dir = Path(tmp.name).resolve()
        patcher = mock.patch.dict(os.environ, IDENTITY)
        patcher.start()
        self.addCleanup(patcher.stop)
        origin, self.main = self.dir / "origin.git", self.dir / "main"
        git("init", "--quiet", "--bare", str(origin), cwd=self.dir)
        git("init", "--quiet", "-b", "dev", str(self.main), cwd=self.dir)
        (self.main / "README").write_text("x\n")
        (self.main / ".gitignore").write_text("build/\n")  # as the repository's: nested worktrees live in build/
        git("add", "README", ".gitignore", cwd=self.main)
        git("commit", "--quiet", "-m", "seed", cwd=self.main)
        git("remote", "add", "origin", str(origin), cwd=self.main)
        git("push", "--quiet", "origin", "dev", cwd=self.main)
        git("fetch", "--quiet", "origin", cwd=self.main)
        self.home, self.temp = self.dir / "home", self.dir / "temp"
        self.apps = self.home / ".t3" / "worktrees"
        self.temp.mkdir()
        self.cwds, self.prs = [], {}
        self.current = self.add("current", "current")
        self.env = oww_clean.Env(main=self.main, current=self.current, temp=self.temp, home=self.home,
                                 scratch=self.temp / "claude-1000", cwds=lambda: self.cwds, prs=lambda: self.prs,
                                 now=time.time() + 3 * 3600)  # every worktree's HEAD moved over two hours ago

    def add(self, name: str, branch: str = "", at: Path | None = None, commit: bool = False) -> Path:
        """A worktree at origin/dev (on a branch, else detached) under the app folder or at; commit adds one."""
        path = at or self.apps / name
        args = ["-b", branch] if branch else ["--detach"]
        git("worktree", "add", "--quiet", *args, str(path), "origin/dev", cwd=self.main)
        if commit:
            (path / f"{name}.txt").write_text(name)
            git("add", ".", cwd=path)
            git("commit", "--quiet", "-m", name, cwd=path)
        return path

    def plan(self):
        remove, keep = oww_clean.plan_worktrees(self.env)
        return [r.path for r in remove], {k.path: k.reason for k in keep}

    def test_worktrees_of_each_kind(self):
        merged = self.add("merged", "merged")
        dirty = self.add("dirty", "dirty")
        (dirty / "notes.txt").write_text("untracked counts")
        unmerged = self.add("unmerged", "unmerged", commit=True)
        busy = self.add("busy", "busy")
        (busy / "src").mkdir()
        self.cwds = [(4242, busy / "src")]
        outside = self.add("outside", "outside", at=self.dir / "elsewhere")
        merged_pr = self.add("merged-pr", "merged-pr", commit=True)
        closed_pr = self.add("closed-pr", "closed-pr", commit=True)
        self.prs = {"merged-pr": {"number": 7, "state": "MERGED", "headRefOid": git("rev-parse", "HEAD", cwd=merged_pr)},
                    "closed-pr": {"number": 8, "state": "CLOSED", "headRefOid": "0" * 40}}
        remove, keep = self.plan()
        self.assertEqual(set(remove), {merged, merged_pr})
        self.assertIn("uncommitted changes (1 files)", keep[dirty])
        self.assertIn("work not in origin/dev", keep[unmerged])
        self.assertIn("work not in origin/dev", keep[closed_pr], "a closed PR whose head is not HEAD")
        self.assertEqual(keep[busy], "process 4242 works in it")
        self.assertIn("not under a folder", keep[outside])
        self.assertEqual(keep[self.current], "this session's checkout")
        self.assertNotIn(self.main, keep)

    def test_no_process_list_keeps_every_worktree(self):
        merged = self.add("merged", "merged")
        self.env.cwds = lambda: None
        remove, keep = self.plan()
        self.assertEqual(remove, [])
        self.assertIn("cannot tell which processes", keep[merged])

    def test_a_session_that_just_started_stays(self):
        fresh = self.add("fresh", "fresh")
        self.env.now = time.time()
        remove, keep = self.plan()
        self.assertEqual(remove, [])
        self.assertEqual(keep[fresh], "its HEAD moved in the last 2 hours")

    def test_nested_worktrees_go_deepest_first_and_count_once(self):
        parent = self.add("parent", "parent")
        nested = self.add("", at=parent / "build" / "pr-media-upload")
        (nested / "build").mkdir()
        (nested / "build" / "big.bin").write_bytes(b"\0" * 200000)  # ignored, as a build tree is
        holder = self.add("holder", "holder")
        kept = self.add("kept", at=holder / "build" / "baseline" / "src", commit=True)
        remove, kept_items = oww_clean.plan_worktrees(self.env)
        keep = {k.path: k.reason for k in kept_items}
        self.assertEqual([r.path for r in remove], [nested, parent])
        self.assertIn("work not in", keep[kept])
        self.assertEqual(keep[holder], f"{kept} inside it stays")
        self.assertEqual(sum(r.size for r in remove), oww_clean.size_of(parent))

    def test_yes_removes_worktrees_keeps_branches_and_prunes(self):
        merged = self.add("merged", "merged")
        nested = self.add("", at=merged / "build" / "pr-media-upload")
        gone = self.add("gone", "gone")
        shutil.rmtree(gone)  # its folder went by hand: only the entry is left
        ok, text = oww_clean.clean(self.env, yes=True)
        self.assertTrue(ok, text)
        self.assertFalse(merged.exists() or nested.exists(), text)
        self.assertTrue(self.current.exists())
        listed = git("worktree", "list", "--porcelain", cwd=self.main)
        self.assertNotIn(str(merged), listed)
        self.assertNotIn(str(gone), listed, "pruned")
        self.assertEqual(git("branch", "--list", "merged", cwd=self.main), "merged", "branches stay")
        self.assertIn("clean: removed", text.splitlines()[0])

    def test_dry_run_removes_nothing(self):
        merged = self.add("merged", "merged")
        ok, text = oww_clean.clean(self.env)
        self.assertTrue(ok)
        self.assertTrue(merged.exists())
        self.assertIn("would remove 1 items", text.splitlines()[0])
        self.assertIn(str(merged), text)

    def test_temp_folders_and_gcc_files(self):
        def folder(name, owner=False, old=True):
            path = self.temp / name
            path.mkdir()
            (path / "data.bin").write_bytes(b"x")
            if owner:
                (path / ".owner").write_bytes(b"")
            if old:
                age(path)
            return path
        dead = folder(f"openwarcraft3-tests-{DEAD_PID}", owner=True, old=False)
        held = folder(f"openwarcraft3-tests-{DEAD_PID - 1}", owner=True)
        lockless_dead = folder(f"openwarcraft3-tests-{DEAD_PID - 2}")
        lockless_young = folder(f"openwarcraft3-tests-{DEAD_PID - 3}", old=False)
        lockless_live = folder(f"openwarcraft3-tests-{os.getppid()}")
        other = folder("openwarcraft3-tests-12x")
        for name in ("ccAbC123.o", "ccXyZ789.s", "cc.o", "notes.o"):
            (self.temp / name).write_bytes(b"x")
            age(self.temp / name)
        (self.temp / "ccNewer1.o").write_bytes(b"x")
        fd = os.open(held / ".owner", os.O_RDWR)
        self.addCleanup(os.close, fd)
        if os.name != "nt":
            import fcntl
            fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        found = {i.path: i.kind for i in oww_clean.plan_temp(self.env)}
        expected = {dead: "test-temp", lockless_dead: "test-temp",
                    self.temp / "ccAbC123.o": "gcc-temp", self.temp / "ccXyZ789.s": "gcc-temp"}
        if os.name == "nt":
            expected[held] = "test-temp"  # Windows locks by opening without sharing, which this test does not
        self.assertEqual(found, expected)
        for path in (lockless_young, lockless_live, other):
            self.assertNotIn(path, found)

    def test_scratch_sessions_idle_for_a_day(self):
        scratch = self.env.scratch
        old, new, busy = (scratch / "proj" / name for name in ("old-session", "new-session", "busy-session"))
        for path in (old, new, busy):
            (path / "scratchpad").mkdir(parents=True)
            (path / "scratchpad" / "out.txt").write_text("x")
        age(old)
        age(busy)
        age(new)
        (new / "scratchpad" / "fresh.txt").write_text("a file inside changed today")
        loose = scratch / "state.json"
        loose.write_text("{}")
        age(loose)
        self.cwds = [(77, busy / "scratchpad")]
        self.env.now = time.time()
        self.assertEqual({i.path for i in oww_clean.plan_scratch(self.env)}, {old, loose})
        ok, text = oww_clean.clean(self.env, yes=True)
        self.assertTrue(ok, text)
        self.assertFalse(old.exists() or loose.exists())
        self.assertTrue(new.exists() and busy.exists())

    def test_refuses_paths_outside_its_roots(self):
        victim = self.dir / "precious"
        victim.mkdir()
        for kind in ("test-temp", "gcc-temp", "scratch"):
            item = oww_clean.Item(kind, victim, "made up")
            error = oww_clean.remove_item(item, self.env, oww_clean.allowed_roots(item, self.env))
            self.assertTrue(error.startswith("refused"), error)
        item = oww_clean.Item("worktree", self.main, "made up")
        self.assertTrue(oww_clean.remove_item(item, self.env, oww_clean.worktree_roots(self.env, [])).startswith(
            "refused"))
        nested = self.temp / "deeper"
        (nested / f"openwarcraft3-tests-{DEAD_PID}").mkdir(parents=True)
        item = oww_clean.Item("test-temp", nested / f"openwarcraft3-tests-{DEAD_PID}", "made up")
        self.assertIn("not directly in", oww_clean.remove_item(item, self.env, [self.temp]))
        self.assertTrue(victim.exists() and self.main.exists())

    def test_doctor_warns_only_on_a_full_disk(self):
        usage = mock.Mock(total=100, free=5)
        with mock.patch.object(oww_clean.shutil, "disk_usage", return_value=usage):
            lines = oww_clean.doctor_lines(self.current)
        self.assertIn("95% full", lines[0])
        self.assertIn("tools/oww.py clean", lines[0])
        self.assertIn("2 git worktrees", lines[-1])
        with mock.patch.object(oww_clean.shutil, "disk_usage", return_value=mock.Mock(total=100, free=50)):
            self.assertEqual(oww_clean.doctor_lines(self.current), [])


if __name__ == "__main__":
    unittest.main()

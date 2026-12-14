#!/usr/bin/env python3
"""tools/oww_media.py: `oww.py media` puts pictures on pr-media and prints pinned URLs, against a local bare
repository standing in for origin (no network). make test-oww-media runs this."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import oww_media  # noqa: E402

try:
    from PIL import Image
except ImportError:  # CI installs python3-pil (tools/ci/apt-packages.txt)
    Image = None

GIF = bytes.fromhex("474946383961010001000000002c00000000010001000002024401003b")  # a 1x1 GIF
IDENTITY = {"GIT_AUTHOR_NAME": "Test", "GIT_AUTHOR_EMAIL": "test@example.invalid",
            "GIT_COMMITTER_NAME": "Test", "GIT_COMMITTER_EMAIL": "test@example.invalid",
            "GIT_CONFIG_GLOBAL": os.devnull, "GIT_CONFIG_NOSYSTEM": "1"}


def git(*args, cwd):
    return subprocess.run(["git", *args], cwd=cwd, check=True, capture_output=True, text=True).stdout.strip()


class NamingTests(unittest.TestCase):
    def test_default_labels(self):
        self.assertEqual(oww_media.default_labels(3), ["Before", "After", "Retail 1.29.2"])
        self.assertEqual(oww_media.default_labels(4), ["Before", "After"])
        self.assertEqual(oww_media.default_labels(1), ["Picture"])

    def test_names(self):
        labels = ["Before", "After"]
        self.assertEqual(oww_media.names_for([Path("x/a.png"), Path("y/b.png")], labels, None, ""), ["a", "b"])
        same = [Path("x/shot0000.jpg"), Path("y/shot0000.jpg")]
        self.assertEqual(oww_media.names_for(same, labels, None, "menu"), ["menu-before", "menu-after"])
        four = [Path(f"{d}/shot0000.jpg") for d in "abcd"]
        self.assertEqual(oww_media.names_for(four, labels, None, ""), ["1-before", "1-after", "2-before", "2-after"])
        self.assertEqual(oww_media.names_for(same, labels, ["p.jpg", "q"], ""), ["p", "q"])
        with self.assertRaises(SystemExit):
            oww_media.names_for(same, labels, ["p"], "")

    def test_table_rows(self):
        text = oww_media.table(["u1", "u2", "u3"], ["Before", "After"])
        self.assertEqual(text.splitlines(), ["| Before | After |", "| --- | --- |",
                                             "| ![before](u1) | ![after](u2) |", "| ![before](u3) |  |"])

    def test_repo_from_remote_url(self):
        for url in ("https://github.com/o/r.git", "git@github.com:o/r.git", "https://github.com/o/r"):
            self.assertEqual(oww_media.GITHUB.search(url).group(1), "o/r")


class UploadTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dir = Path(tmp.name)
        patcher = mock.patch.dict(os.environ, IDENTITY)
        patcher.start()
        self.addCleanup(patcher.stop)
        data = mock.patch.object(oww_media.oww, "data_dir", return_value=self.dir / "data")
        data.start()
        self.addCleanup(data.stop)
        (self.dir / "data").mkdir()
        self.origin = self.dir / "origin.git"
        git("init", "--quiet", "--bare", str(self.origin), cwd=self.dir)
        seed = self.dir / "seed"
        git("init", "--quiet", "-b", "pr-media", str(seed), cwd=self.dir)
        (seed / "README").write_text("pictures\n")
        git("add", "README", cwd=seed)
        git("commit", "--quiet", "-m", "seed", cwd=seed)
        git("push", "--quiet", str(self.origin), "pr-media", cwd=seed)
        self.root = self.dir / "checkout"
        git("clone", "--quiet", str(self.origin), str(self.root), cwd=self.dir)

    def gif(self, name: str, data: bytes = GIF) -> Path:
        path = self.dir / name
        path.write_bytes(data)
        return path

    def test_gif_goes_up_pinned_and_again_is_a_no_op(self):
        files = [self.gif("before.gif"), self.gif("after.gif")]
        urls, text = oww_media.media(7, files, root=self.root, repo="o/r")
        sha = git("rev-parse", "pr-media", cwd=self.origin)
        self.assertEqual(urls, [f"https://raw.githubusercontent.com/o/r/{sha}/pr-7/before.gif",
                                f"https://raw.githubusercontent.com/o/r/{sha}/pr-7/after.gif"])
        self.assertIn("| Before | After |", text)
        self.assertEqual(subprocess.run(["git", "show", f"{sha}:pr-7/after.gif"], cwd=self.origin, check=True,
                                        capture_output=True).stdout, GIF, "a GIF goes up as it is")
        self.assertEqual(git("ls-tree", "--name-only", sha, cwd=self.origin), "README\npr-7")
        again, _ = oww_media.media(7, files, root=self.root, repo="o/r")
        self.assertEqual(again, urls)
        self.assertEqual(git("rev-parse", "pr-media", cwd=self.origin), sha)
        self.assertEqual(git("branch", "--list", "pr-media", cwd=self.root), "", "no local pr-media branch")

    def test_a_push_that_lost_a_race_starts_from_the_new_tip(self):
        oww_media.media(7, [self.gif("one.gif")], root=self.root, repo="o/r")
        other = self.dir / "other"  # another session pushes in between
        git("clone", "--quiet", "-b", "pr-media", str(self.origin), str(other), cwd=self.dir)
        (other / "pr-8").mkdir()
        (other / "pr-8" / "x.gif").write_bytes(GIF)
        git("add", "pr-8", cwd=other)
        git("commit", "--quiet", "-m", "pr-8", cwd=other)
        git("push", "--quiet", "origin", "pr-media", cwd=other)
        urls, _ = oww_media.media(7, [self.gif("two.gif", GIF + b"\0")], root=self.root, repo="o/r")
        sha = git("rev-parse", "pr-media", cwd=self.origin)
        self.assertIn(sha, urls[0])
        self.assertEqual(git("ls-tree", "-r", "--name-only", sha, cwd=self.origin).splitlines(),
                         ["README", "pr-7/one.gif", "pr-7/two.gif", "pr-8/x.gif"])

    def test_every_worktree_shares_the_main_checkouts_upload_checkout(self):
        session = self.dir / "session"  # an agent's worktree of the checkout
        git("worktree", "add", "--quiet", "--detach", str(session), "origin/pr-media", cwd=self.root)
        oww_media.media(7, [self.gif("one.gif")], root=session, repo="o/r")
        oww_media.media(8, [self.gif("two.gif")], root=self.root, repo="o/r")
        shared = self.root / "build" / "pr-media-upload"
        self.assertTrue((shared / "pr-7" / "one.gif").exists() and (shared / "pr-8" / "two.gif").exists())
        self.assertFalse((session / "build").exists(), "nothing in the worktree's own build/")
        uploads = [line for line in git("worktree", "list", cwd=self.root).splitlines() if "pr-media-upload" in line]
        self.assertEqual(len(uploads), 1, uploads)
        self.assertTrue((self.root / "build" / "pr-media-upload.lock").exists())

    def test_refuses_archive_contents(self):
        for name in ("war3.blp", "unit.mdx"):
            with self.assertRaises(SystemExit):
                oww_media.media(7, [self.gif(name)], root=self.root, repo="o/r")
        inside = self.dir / "data" / "shot.gif"
        inside.write_bytes(GIF)
        with self.assertRaises(SystemExit):
            oww_media.media(7, [inside], root=self.root, repo="o/r")

    def test_repo_must_be_github_without_repo(self):
        with self.assertRaises(SystemExit):
            oww_media.media(7, [self.gif("a.gif")], root=self.root)

    @unittest.skipIf(Image is None, "Pillow is not installed")
    def test_wide_png_becomes_a_1280_jpeg(self):
        path = self.dir / "wide.png"
        Image.new("RGB", (1920, 1080), (10, 20, 30)).save(path)
        urls, _ = oww_media.media(9, [path], root=self.root, repo="o/r")
        self.assertTrue(urls[0].endswith("/pr-9/wide.jpg"))
        out = self.dir / "back.jpg"
        sha = git("rev-parse", "pr-media", cwd=self.origin)
        out.write_bytes(subprocess.run(["git", "show", f"{sha}:pr-9/wide.jpg"], cwd=self.origin, check=True,
                                       capture_output=True).stdout)
        with Image.open(out) as image:
            self.assertEqual((image.format, image.size), ("JPEG", (1280, 720)))


if __name__ == "__main__":
    unittest.main()

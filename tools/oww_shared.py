"""The main checkout's build/ folder, which every git worktree of the repository shares, and a lock for what is in it.

Each agent session works in a git worktree of its own. A checkout that a tool keeps between runs (`oww.py media`'s
pr-media checkout, `oww.py shot --base`'s baseline build) is kept once, in the main checkout's build/, not once per
worktree: by December 2026 twenty pr-media checkouts of 0.6 GB each had piled up in worktrees' build/ folders, and
every worktree paid the baseline's first full build. A lock file beside each one lets one session use it at a time;
another session waits for it. The system drops a lock when its process ends, however it ends.
"""

from __future__ import annotations

import contextlib
import os
import subprocess
import time
from pathlib import Path

POLL = 1.0  # seconds between tries for a lock another session holds (Windows has no blocking file lock)


def main_root(root: Path) -> Path:
    """The main checkout of the repository root belongs to (root itself when it is the main checkout)."""
    proc = subprocess.run(["git", "rev-parse", "--path-format=absolute", "--git-common-dir"], cwd=root,
                          capture_output=True, text=True, encoding="utf-8")
    common = Path(proc.stdout.strip()) if proc.returncode == 0 and proc.stdout.strip() else None
    return common.parent if common and common.name == ".git" else root


def shared_build(root: Path) -> Path:
    return main_root(root) / "build"


def _try_lock(fd: int) -> bool:
    try:
        if os.name == "nt":
            import msvcrt
            msvcrt.locking(fd, msvcrt.LK_NBLCK, 1)
        else:
            import fcntl
            fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        return True
    except OSError:
        return False


@contextlib.contextmanager
def locked(path: Path, what: str):
    """Hold the lock file path for the with block; say once that it waits when another session holds it."""
    path.parent.mkdir(parents=True, exist_ok=True)
    fd = os.open(path, os.O_RDWR | os.O_CREAT, 0o600)
    try:
        if not _try_lock(fd):
            print(f"waiting for {what}: another session holds {path}", flush=True)
            while not _try_lock(fd):
                time.sleep(POLL)
        yield
    finally:
        os.close(fd)  # closing the file drops the lock

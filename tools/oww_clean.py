"""tools/oww.py clean: list what finished agent sessions left behind, with sizes and reasons; remove it with --yes.

  tools/oww.py clean [--yes] [--no-fetch] [--no-gh]

The agent apps (T3 Code, Claude Code, Antigravity, Codex) make a git worktree of this repository for each session and
nothing removes it once its pull request merges: a session cannot remove the folder it runs in. On 2026-12-14 one
machine had 123 worktrees, 99 of them finished (36 GB), 171 test temp folders, gcc temp files of killed compiles and
11 GB of agent scratch folders, and its disk was 98% full. This lists each of those, and removes them only with --yes:

- A git worktree of this repository, not the main checkout and not this one, under a folder where the agent apps or
  this repository's tools make worktrees, whose work is in: its HEAD is an ancestor of origin/dev or origin/pr-media,
  or its branch's newest pull request is merged or closed with HEAD as its head commit (gh, when it is installed and
  signed in; --no-gh skips it). It stays when `git status --porcelain` lists anything (untracked files count), when
  it is locked, when a process works inside it (/proc on Linux, lsof on macOS; where neither can tell, it stays),
  when its HEAD moved in the last two hours (a session just started from origin/dev), and when a worktree
  nested in it stays. Removal is `git worktree remove --force --force`, deepest first, then `git worktree prune`.
  No branch is deleted.
- A test program's openwarcraft3-tests-<pid> folder whose run has ended: its .owner lock is free, or, without one
  (a build before the lock), its pid is gone and it is a day old (shared/test.c, Test_SweepStale).
- gcc's temp files (cc??????.o, .s, ...) in the temp folder, a day old.
- Agent scratch: a session folder under <temp>/claude-<uid>/<project>/, or a loose file there, in which no file or
  folder changed for a day and no process works.

It deletes nothing outside the roots it knows; any other path is refused. Before listing it fetches origin's dev and
pr-media (--no-fetch skips it), so the ancestry test sees what has merged.
"""

from __future__ import annotations

import argparse
import dataclasses
import os
import re
import shutil
import subprocess
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from typing import Callable

import oww
import oww_shared

DAY = 24 * 3600  # seconds; a test temp folder without a lock, a gcc temp file or a scratch folder this old is dead
RECENT = 2 * 3600  # seconds; a worktree whose HEAD moved this recently may be a session that just started
FULL = 0.90  # share of a disk in use from which doctor warns
DONE_REFS = ("origin/dev", "origin/pr-media")
TEST_TEMP = re.compile(r"^openwarcraft3-tests-(\d+)$")
GCC_TEMP = re.compile(r"^cc[A-Za-z0-9]{6}(\.[A-Za-z0-9]+)?$")


@dataclasses.dataclass
class Item:
    kind: str  # worktree, test-temp, gcc-temp, scratch
    path: Path
    reason: str
    size: int = 0


@dataclasses.dataclass
class Env:
    """What clean looks at; the tests replace each part."""
    main: Path
    current: Path
    temp: Path
    scratch: Path | None
    home: Path
    cwds: Callable[[], list[tuple[int, Path]] | None]
    prs: Callable[[], dict[str, dict] | None]
    now: float = dataclasses.field(default_factory=time.time)


def git(*args: str, cwd: Path) -> subprocess.CompletedProcess:
    return subprocess.run(["git", *args], cwd=cwd, capture_output=True, text=True, encoding="utf-8")


def inside(path: Path, root: Path) -> bool:
    """path is root or below it (no resolving: both come from the same listing)."""
    return path == root or root in path.parents


def under(path: Path, roots: list[Path]) -> bool:
    """path is strictly below one of roots, after resolving links: the guard before every deletion."""
    real = path.resolve()
    return any(real != r and r in real.parents for r in (root.resolve() for root in roots))


def process_cwds() -> list[tuple[int, Path]] | None:
    """(pid, working folder) of every process this user can see, or None where this platform cannot tell."""
    proc = Path("/proc")
    if (proc / "self" / "cwd").exists():
        if hasattr(os, "geteuid") and os.geteuid() != 0:
            try:  # the host's pid 1 is root's; one this user can read is a sandbox's, whose /proc hides the rest
                os.readlink(proc / "1" / "cwd")
                return None
            except OSError:
                pass
        found = []
        for entry in proc.iterdir():
            if entry.name.isdigit():
                try:
                    found.append((int(entry.name), Path(os.readlink(entry / "cwd"))))
                except OSError:
                    pass  # gone, or another user's
        return found
    if shutil.which("lsof"):  # macOS
        out = subprocess.run(["lsof", "-w", "-a", "-d", "cwd", "-Fpn"], capture_output=True, text=True).stdout
        found, pid = [], 0
        for line in out.splitlines():
            if line[:1] == "p":
                pid = int(line[1:])
            elif line[:1] == "n":
                found.append((pid, Path(line[1:])))
        return found
    return None


def pull_requests(main: Path) -> dict[str, dict] | None:
    """The newest pull request of each head branch (gh), or None without a working gh."""
    if not shutil.which("gh"):
        return None
    try:
        proc = subprocess.run(["gh", "pr", "list", "--state", "all", "--limit", "2000", "--json",
                               "number,state,headRefName,headRefOid"], cwd=main, capture_output=True, text=True,
                              encoding="utf-8", timeout=120)
    except subprocess.TimeoutExpired:
        return None
    if proc.returncode:
        return None
    import json
    newest: dict[str, dict] = {}
    for pr in json.loads(proc.stdout or "[]"):
        if pr["headRefName"] not in newest or pr["number"] > newest[pr["headRefName"]]["number"]:
            newest[pr["headRefName"]] = pr
    return newest


def worktrees(main: Path) -> list[dict]:
    """`git worktree list --porcelain` as one dict per worktree (worktree, HEAD, branch, locked, prunable, ...)."""
    found, cur = [], {}
    for line in git("worktree", "list", "--porcelain", cwd=main).stdout.splitlines() + [""]:
        if not line:
            if cur:
                found.append(cur)
            cur = {}
            continue
        key, _, value = line.partition(" ")
        cur[key] = value
    return found


def worktree_roots(env: Env, listed: list[Path]) -> list[Path]:
    """Where agent apps and this repository's tools make worktrees: only those are removed."""
    return [env.home / ".t3" / "worktrees", env.home / ".gemini" / "antigravity" / "worktrees",
            env.home / ".codex" / "worktrees", env.main / ".claude" / "worktrees",
            env.main.parent / f"{env.main.name}-codex", env.main / "build", *(p / "build" for p in listed)]


def size_of(path: Path) -> int:
    """Bytes on disk under path (du where there is one: it is much faster over a build tree)."""
    if shutil.which("du"):
        out = subprocess.run(["du", "-sk", str(path)], capture_output=True, text=True).stdout.split()
        if out and out[0].isdigit():
            return int(out[0]) * 1024
    total = 0
    for top, dirs, files in os.walk(path):
        for name in files:
            try:
                total += os.lstat(os.path.join(top, name)).st_size
            except OSError:
                pass
    return total


def newest(path: Path) -> float:
    """The newest modification time of path and of every file and folder in it."""
    try:
        latest = path.lstat().st_mtime
    except OSError:
        return 0.0
    if path.is_dir() and not path.is_symlink():
        for top, dirs, files in os.walk(path):
            for name in dirs + files:
                try:
                    latest = max(latest, os.lstat(os.path.join(top, name)).st_mtime)
                except OSError:
                    pass
    return latest


def busy(path: Path, cwds: list[tuple[int, Path]]) -> int:
    """The pid of a process working inside path, or 0."""
    return next((pid for pid, cwd in cwds if inside(cwd, path)), 0)


def work_is_in(wt: dict, env: Env) -> str:
    """Why a worktree's work is safe elsewhere, or "" when it is not known to be."""
    head = wt.get("HEAD", "")
    for ref in DONE_REFS:
        if git("merge-base", "--is-ancestor", head, ref, cwd=env.main).returncode == 0:
            return f"HEAD {head[:9]} is in {ref}"
    branch = wt.get("branch", "").removeprefix("refs/heads/")
    prs = env.prs() if branch else None
    pr = (prs or {}).get(branch)
    if pr and pr["state"] in ("MERGED", "CLOSED"):
        oid = pr["headRefOid"]
        if head == oid or git("merge-base", "--is-ancestor", head, oid, cwd=env.main).returncode == 0:
            return f"PR #{pr['number']} is {pr['state'].lower()} and HEAD {head[:9]} is its head"
    return ""


def admin_changed(path: Path) -> float:
    """When the worktree's HEAD last moved (checkout, commit, reset); 0 when unknown. Not its index: an app that
    polls `git status` rewrites the index of a worktree nobody works in."""
    marker = path / ".git"
    try:
        text = marker.read_text(encoding="utf-8")
    except OSError:
        return 0.0
    admin = Path(text.removeprefix("gitdir:").strip())
    stamps = [p.stat().st_mtime for p in (admin / "HEAD", admin / "logs" / "HEAD") if p.exists()]
    return max(stamps, default=0.0)


def why_kept(wt: dict, path: Path, env: Env, cwds: list[tuple[int, Path]] | None) -> str:
    """Why a finished worktree stays, or "" when it can go."""
    if "locked" in wt:
        return "locked"
    if env.now - admin_changed(path) < RECENT:
        return f"its HEAD moved in the last {RECENT // 3600} hours"
    if cwds is None:
        return "this platform cannot tell which processes work in it"
    pid = busy(path, cwds)
    if pid:
        return f"process {pid} works in it"
    status = git("--no-optional-locks", "status", "--porcelain", cwd=path)
    if status.returncode:
        return f"git status failed: {(status.stderr or status.stdout).strip()[:120]}"
    changes = status.stdout.splitlines()
    return f"uncommitted changes ({len(changes)} files)" if changes else ""


def plan_worktrees(env: Env) -> tuple[list[Item], list[Item]]:
    """(the worktrees to remove, deepest first, each sized without its nested ones; those that stay, with why)."""
    listed = [wt for wt in worktrees(env.main) if "bare" not in wt and Path(wt["worktree"]) != env.main]
    roots = worktree_roots(env, [Path(wt["worktree"]) for wt in listed])
    shared = {oww_shared.shared_build(env.main) / "pr-media-upload",
              oww_shared.shared_build(env.main) / "baseline" / "src"}
    cwds = env.cwds()
    remove, keep = [], [Item("worktree", env.main, "the main checkout")]
    for wt in listed:
        path = Path(wt["worktree"])
        if "prunable" in wt or not path.exists():
            continue  # its folder is gone: `git worktree prune` drops the entry
        why = ("this session's checkout" if inside(env.current, path) else
               "shared by oww.py media or shot --base" if path in shared else
               "not under a folder where agent apps make worktrees" if not under(path, roots) else "")
        done = "" if why else work_is_in(wt, env)
        why = why or ("" if done else "work not in " + " or ".join(DONE_REFS) + ", no merged or closed PR")
        why = why or why_kept(wt, path, env, cwds)
        (keep if why else remove).append(Item("worktree", path, why or done))
    while True:  # a worktree goes only with everything nested in it
        held = [r for r in remove if any(inside(k.path, r.path) for k in keep)]
        if not held:
            break
        for r in held:
            remove.remove(r)
            nested = next(k.path for k in keep if inside(k.path, r.path))
            keep.append(Item("worktree", r.path, f"{nested} inside it stays"))
    remove.sort(key=lambda item: len(item.path.parts), reverse=True)
    with ThreadPoolExecutor(max_workers=8) as pool:
        raw = dict(zip([r.path for r in remove], pool.map(size_of, [r.path for r in remove])))
    for item in remove:
        item.size = raw[item.path]
    for item in remove:  # du counts a nested worktree in its parent's size too: each counts once, in its own
        parents = [r for r in remove if r is not item and inside(item.path, r.path)]
        if parents:
            max(parents, key=lambda r: len(r.path.parts)).size -= raw[item.path]
    return remove, keep[1:]


def pid_alive(pid: int) -> bool:
    if os.name == "nt":
        import ctypes
        kernel = ctypes.windll.kernel32
        handle = kernel.OpenProcess(0x00100000, False, pid)  # SYNCHRONIZE
        if not handle:
            return False
        try:
            return kernel.WaitForSingleObject(handle, 0) == 0x102  # WAIT_TIMEOUT: still running
        finally:
            kernel.CloseHandle(handle)
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        return True
    return True


def owner_held(owner: Path) -> bool:
    """A live test program holds its folder's .owner (flock; on Windows an open without sharing)."""
    try:
        fd = os.open(owner, os.O_RDWR)
    except PermissionError:
        return True  # Windows: the owner keeps it open with no sharing
    except OSError:
        return False
    try:
        if os.name == "nt":
            return False
        import fcntl
        try:
            fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError:
            return True
        return False
    finally:
        os.close(fd)  # drops the lock this probe took


def run_ended(path: Path, pid: int, env: Env) -> bool:
    """shared/test.c's Test_OwnerLive, inverted: the same rule, so the two never disagree."""
    owner = path / ".owner"
    if owner.exists():
        return not owner_held(owner)
    try:
        young = env.now - path.stat().st_mtime < DAY
    except OSError:
        return False
    return not pid_alive(pid) and not young


def plan_temp(env: Env) -> list[Item]:
    """Ended test runs' folders and day-old gcc temp files in the temp folder."""
    found = []
    try:
        entries = sorted(env.temp.iterdir())
    except OSError:
        return found
    for entry in entries:
        test = TEST_TEMP.match(entry.name)
        pid = int(test.group(1)) if test else 0
        if entry.is_symlink():
            continue
        if test and entry.is_dir() and pid != os.getpid() and run_ended(entry, pid, env):
            found.append(Item("test-temp", entry, "its test run has ended", size_of(entry)))
        elif GCC_TEMP.match(entry.name) and entry.is_file() and env.now - entry.stat().st_mtime > DAY:
            if not hasattr(os, "getuid") or entry.stat().st_uid == os.getuid():
                found.append(Item("gcc-temp", entry, "a killed compile's, a day old", entry.stat().st_size))
    return found


def plan_scratch(env: Env) -> list[Item]:
    """Session scratch folders (and loose files) under the agent scratch root in which nothing changed for a day."""
    root = env.scratch
    if not root or not root.is_dir() or root.is_symlink():
        return []
    units = []
    for entry in sorted(root.iterdir()):
        if entry.is_symlink():
            continue
        units.extend(sorted(p for p in entry.iterdir() if not p.is_symlink()) if entry.is_dir() else [entry])
    cwds = env.cwds() or []
    return [Item("scratch", unit, "nothing in it changed for a day", size_of(unit)) for unit in units
            if env.now - newest(unit) > DAY and not busy(unit, cwds)]


def allowed_roots(item: Item, env: Env) -> list[Path]:
    if item.kind == "scratch":
        return [env.scratch] if env.scratch else []
    return [env.temp]


def remove_item(item: Item, env: Env, roots: list[Path]) -> str:
    """Delete one item; "" on success, else what went wrong. Refuses a path outside its roots."""
    if not under(item.path, roots):
        return f"refused: {item.path} is not under {', '.join(map(str, roots)) or 'a known root'}"
    if item.kind == "worktree":
        proc = git("worktree", "remove", "--force", "--force", str(item.path), cwd=env.main)
        return (proc.stderr or proc.stdout).strip() if proc.returncode else ""
    if item.kind != "scratch" and item.path.parent.resolve() != env.temp.resolve():
        return f"refused: {item.path} is not directly in {env.temp}"
    try:
        if item.path.is_dir() and not item.path.is_symlink():
            shutil.rmtree(item.path)
        else:
            item.path.unlink()
    except OSError as error:
        return str(error)
    return ""


def human(size: int) -> str:
    return f"{size / 1e9:.1f} GB" if size >= 1e8 else f"{size / 1e6:.1f} MB"


def report(groups: list[tuple[str, list[Item]]], kept: list[Item]) -> list[str]:
    lines = []
    for title, items in groups:
        if items:
            lines.append(f"{title} ({len(items)}, {human(sum(i.size for i in items))}):")
            lines += [f"  {human(i.size):>9}  {i.path}  ({i.reason})" for i in items]
    if kept:
        lines.append(f"worktrees that stay ({len(kept)}):")
        lines += [f"  {k.path}: {k.reason}" for k in sorted(kept, key=lambda k: str(k.path))]
    return lines


def default_env(gh: bool = True) -> Env:
    main = oww_shared.main_root(oww.ROOT)
    temp = Path(tempfile.gettempdir())
    return Env(main=main, current=oww.ROOT, temp=temp, home=Path.home(),
               scratch=temp / f"claude-{os.getuid()}" if hasattr(os, "getuid") else None,
               cwds=_once(process_cwds), prs=_once(lambda: pull_requests(main) if gh else None))


def _once(fn):
    cache = []
    return lambda: cache[0] if cache else (cache.append(fn()) or cache[0])


def clean(env: Env, yes: bool = False) -> tuple[bool, str]:
    """List (and with yes remove) what finished sessions left; answer success and the report."""
    remove, kept = plan_worktrees(env)
    temp = plan_temp(env)
    groups = [("worktrees", remove), ("test temp folders", [i for i in temp if i.kind == "test-temp"]),
              ("gcc temp files", [i for i in temp if i.kind == "gcc-temp"]), ("agent scratch", plan_scratch(env))]
    items = [i for _, group in groups for i in group]
    total = sum(i.size for i in items)
    lines = report(groups, kept)
    if not yes:
        lines.insert(0, f"clean: would remove {len(items)} items, {human(total)}" +
                     (" (again with --yes to remove them)" if items else ""))
        return True, "\n".join(lines)
    listed = [Path(wt["worktree"]) for wt in worktrees(env.main)]
    failed, freed = [], 0
    for item in items:
        roots = worktree_roots(env, listed) if item.kind == "worktree" else allowed_roots(item, env)
        error = remove_item(item, env, roots)
        if error:
            failed.append(f"  {item.path}: {error}")
        else:
            freed += item.size
    git("worktree", "prune", cwd=env.main)
    if env.scratch and env.scratch.is_dir():
        for entry in env.scratch.iterdir():  # project folders whose sessions all went
            if entry.is_dir() and not entry.is_symlink() and not any(entry.iterdir()):
                entry.rmdir()
    lines.insert(0, f"clean: removed {len(items) - len(failed)} of {len(items)} items, freed {human(freed)}")
    if failed:
        lines += ["could not remove:", *failed]
    return not failed, "\n".join(lines)


def doctor_lines(root: Path = oww.ROOT) -> list[str]:
    """A warning per disk (the checkout's, the temp folder's) at least FULL in use; cheap enough for doctor."""
    lines, seen = [], set()
    for path in (root, Path(tempfile.gettempdir())):
        try:
            dev, use = path.stat().st_dev, shutil.disk_usage(path)
        except OSError:
            continue
        if dev in seen or (use.total - use.free) < FULL * use.total:
            continue
        seen.add(dev)
        lines.append(f"disk: {path} is {(use.total - use.free) / use.total:.0%} full ({human(use.free)} free); "
                     "tools/oww.py clean lists what finished sessions left and its size")
    if lines:
        count = len(worktrees(oww_shared.main_root(root)))
        lines.append(f"disk: {count} git worktrees of this repository exist")
    return lines


def run(args: argparse.Namespace) -> int:
    env = default_env(gh=not args.no_gh)
    if not args.no_fetch and git("fetch", "--quiet", "origin", "dev", "pr-media", cwd=env.main).returncode:
        print("clean: could not fetch origin; the ancestry test uses the refs as they are")
    ok, text = clean(env, yes=args.yes)
    log = oww.keep_log("clean", text)
    print(f"{text}\nlog {log}")
    return 0 if ok else 1

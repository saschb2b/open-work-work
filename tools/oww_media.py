"""tools/oww.py media: put a pull request's pictures on the pr-media branch and print their pinned URLs.

  tools/oww.py media PR FILE... [--labels Before,After,Retail] [--as NAME,...] [--prefix TOPIC]

Each picture is shrunk to a JPEG 1280 px wide at most (quality 85); a GIF goes up as it is, so its motion stays.
They land in pr-PR/ on the orphan branch `pr-media`, committed in one private worktree that every worktree of the
repository shares (the main checkout's build/pr-media-upload, detached, so no local `pr-media` branch is needed or
touched; tools/oww_shared.py), under a lock so two sessions take turns, and pushed to origin. A push that loses a
race to another one starts again from the new tip. The answer is each picture's raw URL pinned to the
commit, so a later push never changes an old description, and a Markdown table to paste into the PR's `## Proof`.

Names: --as gives them; otherwise each file's own name, or, when two files share one (two shot0000.jpg), the
column's label (before.jpg, after.jpg; 2-before.jpg for the second row). --prefix TOPIC puts TOPIC- in front.
The table has one column per label (default Before, After, Retail 1.29.2 for three files, Before, After for two
or four) and as many rows as the files fill.

Only pictures of a running game (ours or retail's) go up, never files out of the game's archives: a file under the
data folder or of an archive or texture type is refused (AGENTS.md, Never).
"""

from __future__ import annotations

import argparse
import re
import shutil
import subprocess
import tempfile
from pathlib import Path

import oww
import oww_shared

BRANCH = "pr-media"
WIDTH = 1280
QUALITY = 85
PICTURES = {".jpg", ".jpeg", ".png", ".gif", ".webp", ".bmp"}
ATTEMPTS = 3
GITHUB = re.compile(r"github\.com[:/]+([^/\s]+/[^/\s]+?)(?:\.git)?/*$")


def git(*args: str, cwd: Path, check: bool = True) -> subprocess.CompletedProcess:
    proc = subprocess.run(["git", *args], cwd=cwd, capture_output=True, text=True, encoding="utf-8")
    if check and proc.returncode:
        raise SystemExit(f"git {' '.join(args)}: {(proc.stderr or proc.stdout).strip()}")
    return proc


def repo_slug(root: Path, remote: str) -> str:
    url = git("remote", "get-url", remote, cwd=root).stdout.strip()
    match = GITHUB.search(url)
    if not match:
        raise SystemExit(f"{remote} is {url}, not a GitHub repository: pass --repo OWNER/NAME")
    return match.group(1)


def default_labels(count: int) -> list[str]:
    if count % 3 == 0:
        return ["Before", "After", "Retail 1.29.2"]
    if count % 2 == 0:
        return ["Before", "After"]
    return ["Picture"] if count == 1 else [f"Picture {i + 1}" for i in range(count)]


def slug(text: str) -> str:
    return re.sub(r"[^a-z0-9]+", "-", text.lower()).strip("-") or "picture"


def names_for(files: list[Path], labels: list[str], given: list[str] | None, prefix: str) -> list[str]:
    """The names in pr-N/ (no extension): --as, else the files' own, else the columns' labels."""
    if given:
        if len(given) != len(files):
            raise SystemExit(f"--as has {len(given)} names for {len(files)} files")
        names = [Path(n).stem for n in given]
    else:
        stems = [f.stem for f in files]
        if len(set(stems)) == len(stems):
            names = stems
        else:
            rows = len(files) > len(labels)
            names = [(f"{i // len(labels) + 1}-" if rows else "") + slug(labels[i % len(labels)].split()[0])
                     for i in range(len(files))]
        names = [f"{prefix}-{n}" if prefix else n for n in names]
    if len(set(names)) != len(names):
        raise SystemExit(f"two pictures would have one name: {', '.join(names)}")
    return names


def refuse_game_files(files: list[Path]) -> None:
    try:
        data = oww.data_dir().resolve()
    except SystemExit:  # no data folder on this machine: nothing can come from it
        data = None
    for path in files:
        if not path.is_file():
            raise SystemExit(f"{path}: no such file")
        if path.suffix.lower() not in PICTURES:
            raise SystemExit(f"{path}: not a picture ({', '.join(sorted(PICTURES))}); archive contents never go up")
        if data and data in path.resolve().parents:
            raise SystemExit(f"{path} is in the game's data folder; only pictures of a running game go up")


def prepare(files: list[Path], names: list[str], out: Path) -> list[Path]:
    """Copies of files in out: JPEG at most WIDTH wide, or the GIF as it is."""
    staged = []
    for path, name in zip(files, names):
        if path.suffix.lower() == ".gif":
            target = out / f"{name}.gif"
            shutil.copyfile(path, target)
        else:
            try:
                from PIL import Image
            except ImportError:
                raise SystemExit("media needs Pillow to shrink pictures: python3 -m pip install Pillow "
                                 "(or the python3-pil package)") from None
            target = out / f"{name}.jpg"
            with Image.open(path) as image:
                picture = image.convert("RGB")
            if picture.width > WIDTH:
                picture = picture.resize((WIDTH, round(picture.height * WIDTH / picture.width)), Image.LANCZOS)
            picture.save(target, "JPEG", quality=QUALITY, optimize=True)
        staged.append(target)
    return staged


def worktree(root: Path, remote: str) -> Path:
    """The main checkout's build/pr-media-upload, detached at the remote's pr-media tip and clean. One per worktree
    used to pile up (0.6 GB each); the caller holds its lock."""
    git("fetch", "--quiet", remote, f"+refs/heads/{BRANCH}:refs/remotes/{remote}/{BRANCH}", cwd=root)
    tip = f"refs/remotes/{remote}/{BRANCH}"
    path = upload_dir(root)
    if (path / ".git").exists():
        git("checkout", "--detach", "--force", "--quiet", tip, cwd=path)
        git("clean", "-fdxq", cwd=path)
    else:
        git("worktree", "prune", cwd=root)
        path.parent.mkdir(parents=True, exist_ok=True)
        git("worktree", "add", "--detach", "--quiet", str(path), tip, cwd=root)
    return path


def upload_dir(root: Path) -> Path:
    return oww_shared.shared_build(root) / "pr-media-upload"


def upload(pr: int, staged: list[Path], root: Path = oww.ROOT, remote: str = "origin") -> str:
    """Commit staged into pr-N/ on pr-media and push it; answer the commit's SHA."""
    lock = upload_dir(root).with_name("pr-media-upload.lock")
    with oww_shared.locked(lock, "the shared pr-media checkout"):
        return push_pictures(pr, staged, root, remote)


def push_pictures(pr: int, staged: list[Path], root: Path, remote: str) -> str:
    folder = f"pr-{pr}"
    for attempt in range(1, ATTEMPTS + 1):
        path = worktree(root, remote)
        (path / folder).mkdir(exist_ok=True)
        for file in staged:
            shutil.copyfile(file, path / folder / file.name)
        git("add", "--", folder, cwd=path)
        if git("diff", "--cached", "--quiet", cwd=path, check=False).returncode == 0:
            return git("rev-parse", "HEAD", cwd=path).stdout.strip()  # already there, byte for byte
        message = f"{folder}: {', '.join(f.name for f in staged)}"
        git("commit", "--quiet", "--no-verify", "-m", message, cwd=path)
        if git("push", "--quiet", remote, f"HEAD:refs/heads/{BRANCH}", cwd=path, check=False).returncode == 0:
            return git("rev-parse", "HEAD", cwd=path).stdout.strip()
        print(f"push {attempt} of {ATTEMPTS} lost a race on {BRANCH}; starting again from its new tip")
    raise SystemExit(f"could not push to {remote} {BRANCH} in {ATTEMPTS} attempts")


def table(urls: list[str], labels: list[str]) -> str:
    cols = len(labels)
    lines = ["| " + " | ".join(labels) + " |", "| " + " | ".join("---" for _ in labels) + " |"]
    for start in range(0, len(urls), cols):
        cells = [f"![{slug(labels[i].split()[0])}]({url})" for i, url in enumerate(urls[start:start + cols])]
        lines.append("| " + " | ".join(cells + [""] * (cols - len(cells))) + " |")
    return "\n".join(lines)


def media(pr: int, files: list[Path], labels: list[str] | None = None, given: list[str] | None = None,
          prefix: str = "", root: Path = oww.ROOT, remote: str = "origin", repo: str = "") -> tuple[list[str], str]:
    """Upload files for pull request pr; answer their pinned raw URLs and the text to print."""
    if pr <= 0:
        raise SystemExit("PR is the pull request's number")
    if not files:
        raise SystemExit("media needs at least one picture")
    labels = labels or default_labels(len(files))
    refuse_game_files(files)
    repo = repo or repo_slug(root, remote)
    names = names_for(files, labels, given, prefix)
    with tempfile.TemporaryDirectory() as tmp:
        staged = prepare(files, names, Path(tmp))
        sha = upload(pr, staged, root, remote)
        urls = [f"https://raw.githubusercontent.com/{repo}/{sha}/pr-{pr}/{f.name}" for f in staged]
    text = "\n".join([f"pr-media {sha}: {len(urls)} pictures in pr-{pr}/", *urls, "", table(urls, labels)])
    return urls, text


def run(args: argparse.Namespace) -> int:
    labels = [s.strip() for s in args.labels.split(",")] if args.labels else None
    given = [s.strip() for s in getattr(args, "as").split(",")] if getattr(args, "as") else None
    _, text = media(args.pr, [Path(f) for f in args.files], labels, given, args.prefix, repo=args.repo,
                    remote=args.remote)
    print(text)
    return 0

#!/usr/bin/env python3
"""The changelog's unreleased entries, one file per pull request.

  python3 tools/changelog.py                    the unreleased entries, as CHANGELOG.md will show them
  python3 tools/changelog.py --check            name every malformed fragment (make lint runs this)
  python3 tools/changelog.py release X.Y.Z      fold them into CHANGELOG.md as `## X.Y.Z (date)`; delete the fragments

A pull request that changes what a player sees adds one file, changelog.d/<its-topic>.md, holding its entry: a
bold lead sentence, then a line or two for players (changelog.d/README.md). Nobody edits a shared list, so pull
requests no longer conflict over CHANGELOG.md, which only the release rewrites. Entries that were written under
`## Unreleased` in CHANGELOG.md before the fragments existed are released with them.
"""

from __future__ import annotations

import argparse
import datetime
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FRAGMENT_DIR = "changelog.d"
FRAGMENT_NAME = re.compile(r"^[a-z0-9][a-z0-9-]*\.md$")
LEAD = re.compile(r"^\*\*[^*\n]+[.!?]\*\*")  # a bold lead sentence, e.g. **Ships fire their cannons.**
UNRELEASED = re.compile(r"^## Unreleased[^\n]*\n(.*?)(?=^## |\Z)", re.M | re.S)
VERSION = re.compile(r"^\d+\.\d+\.\d+$")


def fragment_paths(root: Path = ROOT) -> list[Path]:
    folder = root / FRAGMENT_DIR
    return sorted(p for p in folder.glob("*.md") if p.name != "README.md") if folder.is_dir() else []


def entries_of(text: str) -> list[str]:
    """A fragment's entries: paragraphs separated by blank lines."""
    return [part.strip("\n") for part in re.split(r"\n\s*\n", text.replace("\r\n", "\n").strip("\n")) if part.strip()]


def problems(name: str, text: str) -> list[str]:
    """What is wrong with one fragment, as lint findings."""
    path = f"{FRAGMENT_DIR}/{name}"
    found = []
    if not FRAGMENT_NAME.match(name):
        found.append(f"{path}: name it in lower case with dashes, e.g. ships-fire-cannons.md")
    entries = entries_of(text)
    if not entries:
        found.append(f"{path}: empty; write the entry or delete the file")
    for entry in entries:
        first = entry.splitlines()[0]
        if first.startswith(("- ", "* ", "#")):
            found.append(f"{path}: write the entry itself, without a list marker or heading: {first[:40]!r}")
        elif not LEAD.match(first):
            found.append(f"{path}: an entry starts with a bold lead sentence, **Like this.**: {first[:40]!r}")
    return found


def check(root: Path = ROOT) -> list[str]:
    found = []
    for path in fragment_paths(root):
        found += problems(path.name, path.read_text(encoding="utf-8"))
    return found


def as_bullet(entry: str) -> str:
    lines = [line.strip() for line in entry.splitlines()]
    return "\n".join(["- " + lines[0], *("  " + line for line in lines[1:])])


def added_at(path: Path, root: Path) -> int:
    """When the fragment entered git, so the newest entry leads as it did under `## Unreleased`; 0 outside git."""
    proc = subprocess.run(["git", "log", "--diff-filter=A", "--format=%ct", "-1", "--", str(path.relative_to(root))],
                          cwd=root, capture_output=True, text=True)
    return int(proc.stdout.strip() or 0) if proc.returncode == 0 else 0


def fragment_bullets(root: Path = ROOT) -> list[str]:
    paths = sorted(fragment_paths(root), key=lambda p: (-added_at(p, root), p.name))
    return [as_bullet(entry) for path in paths for entry in entries_of(path.read_text(encoding="utf-8"))]


def unreleased(root: Path = ROOT) -> str:
    """Every unreleased entry: the fragments, then what CHANGELOG.md still holds under `## Unreleased`."""
    text = (root / "CHANGELOG.md").read_text(encoding="utf-8")
    m = UNRELEASED.search(text)
    return "\n".join([*fragment_bullets(root), *([m.group(1).strip()] if m and m.group(1).strip() else [])])


def release(version: str, date: str, root: Path = ROOT) -> int:
    """`## Unreleased` becomes empty, `## version (date)` below it takes every entry, and the fragments go."""
    if not VERSION.match(version):
        sys.exit(f"{version} is not a version X.Y.Z")
    bad = check(root)
    if bad:
        sys.exit("\n".join(bad))
    changelog = root / "CHANGELOG.md"
    text = changelog.read_text(encoding="utf-8")
    m = UNRELEASED.search(text)
    if not m:
        sys.exit("CHANGELOG.md has no `## Unreleased` section")
    if re.search(r"^## " + re.escape(version) + r"(?![\w.-])", text, re.M):
        sys.exit(f"CHANGELOG.md already has a section for {version}")
    body = unreleased(root)
    if not body:
        sys.exit("nothing to release: no fragments in changelog.d/ and `## Unreleased` is empty")
    section = f"## Unreleased\n\n## {version} ({date})\n\n{body}\n\n"
    changelog.write_text(text[:m.start()] + section + text[m.end():], encoding="utf-8", newline="\n")
    paths = fragment_paths(root)
    for path in paths:
        path.unlink()
    print(f"CHANGELOG.md: {version} ({date}) with {body.count(chr(10) + '- ') + 1} entries; "
          f"{len(paths)} fragment(s) removed from {FRAGMENT_DIR}/")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--check", action="store_true", help="name every malformed fragment and fail if there is one")
    sub = ap.add_subparsers(dest="cmd")
    r = sub.add_parser("release", help="fold the unreleased entries into CHANGELOG.md under a version")
    r.add_argument("version", help="X.Y.Z")
    r.add_argument("--date", default=datetime.date.today().isoformat(), help="YYYY-MM-DD (default: today)")
    args = ap.parse_args()
    if args.cmd == "release":
        return release(args.version, args.date)
    if args.check:
        bad = check()
        print("\n".join(bad) if bad else f"{FRAGMENT_DIR}: {len(fragment_paths())} fragment(s) ok")
        return 1 if bad else 0
    print(unreleased() or "no unreleased entries")
    return 0


if __name__ == "__main__":
    sys.exit(main())

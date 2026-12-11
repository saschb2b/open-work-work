#!/usr/bin/env python3
"""changelog.py: the unreleased entries, one file per pull request.

Every pull request writes its player-facing entry into its own file,
changelog.d/<topic>.md, instead of into CHANGELOG.md: two branches adding a
line at the same place of one file conflict with each other at every merge,
two files never do. A release folds the files into CHANGELOG.md.

  python3 tools/changelog.py                  # print what the next release holds
  python3 tools/changelog.py check            # exit 1 on a malformed entry file
  python3 tools/changelog.py release 0.3.0    # fold the files into CHANGELOG.md as "## 0.3.0 (today)"

An entry file is CHANGELOG.md's own form: "- **Bold lead sentence.** A line or
two for players.", continuation lines indented by two spaces, links written
from the repository's root as in CHANGELOG.md. A file may hold several entries.
"""
import datetime
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIR = "changelog.d"
UNRELEASED = "## Unreleased"


def fragments(root=ROOT):
    """[(repository path, text)] of every entry file, by name; README.md documents the folder."""
    folder = os.path.join(root, DIR)
    names = sorted(n for n in os.listdir(folder) if n.endswith(".md") and n != "README.md") if os.path.isdir(folder) else []
    found = []
    for name in names:
        with open(os.path.join(folder, name), encoding="utf-8") as f:
            found.append((f"{DIR}/{name}", f.read()))
    return found


def problems(root=ROOT):
    """One line per entry file that CHANGELOG.md could not take as it is."""
    for path, text in fragments(root):
        lines = text.rstrip("\n").split("\n")
        if not lines[0].startswith("- **"):
            yield f"{path}: must start with '- **Bold lead sentence.**'"
        for n, line in enumerate(lines[1:], 2):
            if line and not line.startswith(("- **", "  ")):
                yield f"{path}:{n}: continuation lines are indented by two spaces"
            elif not line:
                yield f"{path}:{n}: no blank lines inside an entry file"


def unreleased(root=ROOT):
    """The next release's entries: the files' first, then what CHANGELOG.md still holds under Unreleased."""
    with open(os.path.join(root, "CHANGELOG.md"), encoding="utf-8") as f:
        m = re.search(r"^" + UNRELEASED + r"\n(.*?)(?=^## |\Z)", f.read(), re.M | re.S)
    old = m.group(1).strip() if m else ""
    return "\n".join([text.strip("\n") for _, text in fragments(root)] + ([old] if old else []))


def release(version, root=ROOT, today=None):
    """Fold every entry file into CHANGELOG.md under "## VERSION (DATE)", leave a fresh empty Unreleased above it,
    and delete the files. Returns the paths it deleted."""
    bad = list(problems(root))
    if bad:
        raise SystemExit("\n".join(bad))
    path = os.path.join(root, "CHANGELOG.md")
    with open(path, encoding="utf-8") as f:
        text = f.read()
    if text.count("\n" + UNRELEASED + "\n") != 1:
        raise SystemExit(f"CHANGELOG.md needs exactly one '{UNRELEASED}' heading")
    entries = unreleased(root)
    if not entries:
        raise SystemExit(f"nothing to release: no files in {DIR}/ and nothing under '{UNRELEASED}'")
    head, rest = text.split("\n" + UNRELEASED + "\n", 1)
    m = re.search(r"^## ", rest, re.M)
    older = rest[m.start():] if m else ""
    heading = f"## {version} ({today or datetime.date.today().isoformat()})"
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(f"{head}\n{UNRELEASED}\n\n{heading}\n\n{entries}\n" + ("\n" + older if older else ""))
    gone = [p for p, _ in fragments(root)]
    for p in gone:
        os.remove(os.path.join(root, p))
    return gone


def main():
    args = sys.argv[1:]
    if not args:
        print(unreleased())
    elif args == ["check"]:
        bad = list(problems())
        print("\n".join(bad) if bad else f"{len(fragments())} entry files ok")
        sys.exit(1 if bad else 0)
    elif len(args) == 2 and args[0] == "release" and re.fullmatch(r"\d+\.\d+\.\d+", args[1]):
        gone = release(args[1])
        print(f"CHANGELOG.md: {args[1]} holds {len(gone)} entry files and what Unreleased held; "
              f"`git add -A CHANGELOG.md {DIR}` stages it")
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""changelog.py: the unreleased entries, one file per pull request.

Every pull request writes its player-facing entry into its own file,
changelog.d/<topic>.md, instead of into CHANGELOG.md: two branches adding a
line at the same place of one file conflict with each other at every merge,
two files never do. A release folds the files into CHANGELOG.md.

  python3 tools/changelog.py                  # print what the next release holds, by area
  python3 tools/changelog.py check            # exit 1 on a malformed entry file
  python3 tools/changelog.py release 0.3.0    # fold the files into CHANGELOG.md as "## 0.3.0 (today)"
  python3 tools/changelog.py notes 0.3.0 > docs/releases/v0.3.0.md   # the players' notes page to fill in

An entry file is CHANGELOG.md's own form: "- **Bold lead sentence.** A line or
two for players.", continuation lines indented by two spaces, links written
from the repository's root as in CHANGELOG.md. A file may hold several entries.
It lives in its area's folder, changelog.d/<area>/<topic>.md (AREAS), and the
release folds it under that area's "### " heading. A file directly in
changelog.d/ (one written before the areas) folds under "### Unsorted", which
the release sorts by hand.
"""
import datetime
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIR = "changelog.d"
UNRELEASED = "## Unreleased"
# changelog.d/<folder>/ -> the "### " heading its entries fold under, in the order a release lists them. The release
# notes page (docs/releases/overview.md) folds the same areas under its Highlights.
AREAS = [
    ("multiplayer", "LAN, internet and replays"),
    ("interface", "Interface, options and minimap"),
    ("ai", "Computer players and creeps"),
    ("gameplay", "Units, combat and sight"),
    ("maps", "Custom maps and scripts"),
    ("looks", "Looks and sound"),
    ("editor", "Map editor"),
    ("launcher", "Launcher and website"),
    ("fixes", "Fixes"),
]
UNSORTED = "Unsorted"


def fragments(root=ROOT):
    """[(repository path, text)] of every entry file: changelog.d/*.md, then each area's folder in AREAS order, by
    name; README.md documents the folder. A folder that is no area is listed too, so problems() can name it."""
    folder = os.path.join(root, DIR)
    if not os.path.isdir(folder):
        return []
    found = []
    subdirs = sorted(n for n in os.listdir(folder) if os.path.isdir(os.path.join(folder, n)))
    order = [a for a, _ in AREAS if a in subdirs] + [d for d in subdirs if d not in dict(AREAS)]
    for sub in [""] + order:
        here = os.path.join(folder, sub)
        for name in sorted(n for n in os.listdir(here) if n.endswith(".md") and (sub or n != "README.md")):
            with open(os.path.join(here, name), encoding="utf-8") as f:
                found.append(("/".join(p for p in (DIR, sub, name) if p), f.read()))
    return found


def area(path):
    """The area folder of an entry file's path, or "" for a file directly in changelog.d/."""
    parts = path.split("/")
    return parts[1] if len(parts) == 3 else ""


def problems(root=ROOT):
    """One line per entry file that CHANGELOG.md could not take as it is."""
    areas = dict(AREAS)
    for path, text in fragments(root):
        if area(path) and area(path) not in areas:
            yield f"{path}: '{area(path)}' is no area; use one of {', '.join(areas)}"
        lines = text.rstrip("\n").split("\n")
        if not lines[0].startswith("- **"):
            yield f"{path}: must start with '- **Bold lead sentence.**'"
        for n, line in enumerate(lines[1:], 2):
            if line and not line.startswith(("- **", "  ")):
                yield f"{path}:{n}: continuation lines are indented by two spaces"
            elif not line:
                yield f"{path}:{n}: no blank lines inside an entry file"


def unreleased(root=ROOT):
    """The next release's entries under one "### " heading per area, in AREAS order, then "### Unsorted" with the
    files directly in changelog.d/ and what CHANGELOG.md still holds under Unreleased."""
    with open(os.path.join(root, "CHANGELOG.md"), encoding="utf-8") as f:
        m = re.search(r"^" + UNRELEASED + r"\n(.*?)(?=^## |\Z)", f.read(), re.M | re.S)
    old = m.group(1).strip() if m else ""
    groups = {}
    for path, text in fragments(root):
        groups.setdefault(area(path) or UNSORTED, []).append(text.strip("\n"))
    if old:
        groups.setdefault(UNSORTED, []).append(old)
    titles = AREAS + [(UNSORTED, UNSORTED)]
    return "\n\n".join(f"### {title}\n\n" + "\n".join(groups[key]) for key, title in titles if key in groups)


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
        if area(p) and not os.listdir(os.path.dirname(os.path.join(root, p))):
            os.rmdir(os.path.dirname(os.path.join(root, p)))
    return gone


HIGHLIGHTS = "Highlights"
PICTURE = '<p align="center"><img src="../images/v{v}/TODO.jpg" width="640" alt="TODO: what is really in it"></p>'


def entries(body):
    """[(lead sentence, rest)] of a CHANGELOG section's "- **Lead.** Rest" entries, each joined onto one line."""
    joined = [" ".join(line.strip() for line in e.split("\n")) for e in re.findall(r"^- .*(?:\n  .*)*", body, re.M)]
    return [re.match(r"- \*\*(.+?)\*\*\s*(.*)", e).groups() for e in joined]


def page_links(text, version):
    """An entry's links, written from the repository's root, as docs/releases/ sees them: docs/X becomes ../X (the
    site's own page) and any other file its view at the release's tag."""
    text = re.sub(r"\]\(docs/", "](../", text)
    return re.sub(r"\]\((?!https?:|#|\.\./)([^)]+)\)",
                  lambda m: f"](https://github.com/saschb2b/open-work-work/blob/v{version}/{m.group(1)})", text)


def notes(version, root=ROOT):
    """A draft of docs/releases/vVERSION.md from the version's CHANGELOG section, laid out as
    docs/releases/overview.md says: the Highlights with a picture each, every other area folded with one line per
    entry, then the Fixes. Its TODOs are the lead picture, the title line and each Highlight's picture;
    tools/release_notes.py refuses a page that still holds one."""
    with open(os.path.join(root, "CHANGELOG.md"), encoding="utf-8") as f:
        m = re.search(r"^## " + re.escape(version) + r" \(.*?\)\n(.*?)(?=^## |\Z)", f.read(), re.M | re.S)
    if not m:
        raise SystemExit(f"CHANGELOG.md has no '## {version}' section")
    intro, *parts = re.split(r"^### (.+)\n", m.group(1), flags=re.M)
    sections = dict(zip(parts[::2], parts[1::2]))
    if HIGHLIGHTS not in sections:
        raise SystemExit(f"CHANGELOG.md's {version} has no '### {HIGHLIGHTS}': pick them first (release skill)")
    fixes = dict(AREAS)["fixes"]
    out = [f"# Open Work Work {version}", PICTURE.format(v=version), '<h2 align="center">TODO: one title line.</h2>',
           '<p align="center">' + " ".join(intro.split()) + "</p>",
           '<p align="center">Bugs and ideas go to <a href="https://github.com/saschb2b/open-work-work/issues">'
           "GitHub's issues</a>.</p>", "---", "## ✨ Highlights"]
    for lead, rest in entries(sections.pop(HIGHLIGHTS)):
        out += [f"### {lead}", PICTURE.format(v=version), page_links(rest, version)]
    out += ["## 🧭 Everything else", "Most of these bring the game closer to Warcraft III 1.29.2; the "
            "[parity report](https://saschb2b.github.io/open-work-work/parity/) shows what still differs, and the "
            f"[changelog](https://github.com/saschb2b/open-work-work/blob/v{version}/CHANGELOG.md) has every entry "
            "in full."]
    for title, body in sections.items():
        if title != fixes:
            lines = [f"- {lead}" for lead, _ in entries(body)]
            out.append(f"<details markdown>\n<summary><b>{title}</b> ({len(lines)})</summary>\n\n"
                       + "\n".join(lines) + "\n\n</details>")
    if fixes in sections:
        out += ["## 🔧 Fixes", "\n".join(f"- {lead}" for lead, _ in entries(sections[fixes]))]
    return "\n\n".join(out) + "\n"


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
        unsorted = [p for p in gone if not area(p)]
        if unsorted:
            print(f"{len(unsorted)} entry files had no area and sit under '### {UNSORTED}': move each entry under "
                  "its area's heading, then write the Highlights (docs/releases/overview.md)")
    elif len(args) == 2 and args[0] == "notes" and re.fullmatch(r"\d+\.\d+\.\d+", args[1]):
        sys.stdout.reconfigure(encoding="utf-8")
        print(notes(args[1]), end="")
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Repository lint with ratcheting baselines.

Usage:
  python3 tools/lint.py            # run every check (make lint)
  python3 tools/lint.py --update   # rewrite baselines after fixing findings (make lint-update)
  python3 tools/lint.py --only file-size,function-size

Each check yields findings as stable one-line keys. Checks with a baseline in
tests/lint/<check>.txt only ratchet down: a finding missing from the baseline
fails, and a baseline entry that no longer occurs also fails until `--update`
removes it, so the baseline only ever shrinks. Checks without a baseline must
report nothing.
"""

from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BASELINE_DIR = ROOT / "tests" / "lint"

C_FILE_LIMIT = 1000      # lines per .c file
H_FILE_LIMIT = 400       # lines per .h file
FUNCTION_LIMIT = 120     # lines per C function body
LARGE_FILE_BYTES = 1 << 20

# Retail game data must never enter git (see AGENTS.md, "Never").
BANNED_SUFFIXES = (".mpq", ".w3m", ".w3x", ".w3n", ".w3g", ".exe", ".dll", ".sav")
# Hand-written stand-ins for retail files (a few bytes each) are allowed under the
# fixture source tree; anything bigger there is treated as real game data.
BANNED_ALLOW = re.compile(r"^games/warcraft-3/tests/resources-src/")
FIXTURE_MAX_BYTES = 64 << 10

# The fork is Warcraft III only (owner decision 2026-12-01).
FOREIGN_GAME_PATTERNS = [
    (re.compile(r"^\s*#\s*(if|ifdef|ifndef|elif)\b.*\b(WOW|SC2|HAVE_CASC)\b"), "per-game WOW/SC2/CASC conditional"),
    (re.compile(r"\b(openwow|opensc2)\b"), "removed openwow/opensc2 target"),
    (re.compile(r"games/(world-of-warcraft|starcraft-2)\b"), "removed game directory"),
]
# Code and build files only: docs may keep dated history ("built openwow and opensc2 on ...").
FOREIGN_GAME_SKIP = re.compile(r"(^tools/lint\.py$|^tests/lint/|\.md$)")

TEXT_SUFFIXES = {
    ".c", ".h", ".inc", ".py", ".sh", ".md", ".txt", ".yml", ".yaml", ".json", ".mk",
    ".cfg", ".fdf", ".html", ".js", ".css", ".java", ".xml", ".ini", ".toml",
}
DOC_REF = re.compile(r"(?<![\w./-])((?:docs|architecture|games|tools|tests)/[A-Za-z0-9_./+-]*[A-Za-z0-9_/])")
MD_LINK = re.compile(r"\]\(([^)\s#]+)(?:#[^)]*)?\)")


def git_files() -> list[str]:
    # Tracked plus new, not ignored files: a check must see a file before its first commit.
    out = subprocess.run(["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"], cwd=ROOT,
                         check=True, capture_output=True).stdout
    return [p for p in out.decode().split("\0") if p and (ROOT / p).exists()]


def read_text(path: str) -> str | None:
    try:
        return (ROOT / path).read_text(encoding="utf-8")
    except (UnicodeDecodeError, OSError):
        return None


def is_text(path: str) -> bool:
    name = os.path.basename(path)
    return Path(path).suffix.lower() in TEXT_SUFFIXES or name in {"Makefile", "Dockerfile"}


# --------------------------------------------------------------------------- checks

def check_conflict_markers(files):
    for path in files:
        if not is_text(path):
            continue
        text = read_text(path)
        if text is None:
            continue
        for n, line in enumerate(text.splitlines(), 1):
            if line.startswith(("<<<<<<< ", ">>>>>>> ")) or line == "=======" and path.endswith((".c", ".h")):
                yield f"{path}:{n}: conflict marker"


def check_banned_files(files):
    for path in files:
        lower = path.lower()
        if not lower.endswith(BANNED_SUFFIXES):
            continue
        if BANNED_ALLOW.match(path) and (ROOT / path).stat().st_size <= FIXTURE_MAX_BYTES:
            continue
        yield f"{path}: retail data or binary type must not be committed"


def check_large_files(files):
    for path in files:
        if (ROOT / path).stat().st_size > LARGE_FILE_BYTES:
            yield f"{path}: larger than 1 MiB"


def check_foreign_games(files):
    for path in files:
        if FOREIGN_GAME_SKIP.search(path) or not is_text(path):
            continue
        text = read_text(path)
        if text is None:
            continue
        for n, line in enumerate(text.splitlines(), 1):
            for pattern, what in FOREIGN_GAME_PATTERNS:
                if pattern.search(line):
                    yield f"{path}:{n}: {what}"


def check_doc_paths(files):
    """Every repo path named in docs/agent files, and every relative Markdown link, must exist."""
    tracked = set(files)
    dirs = {str(Path(p).parent) for p in files}
    for path in files:
        if not path.endswith(".md") and path not in ("mkdocs.yml",):
            continue
        text = read_text(path)
        if text is None:
            continue
        # Changelog entry files are folded into CHANGELOG.md, so their links are written from the root.
        base = Path("") if path.startswith("changelog.d/") and path != "changelog.d/README.md" else Path(path).parent
        # mkdocs.yml names pages relative to its docs_dir.
        prefix = "docs/" if path == "mkdocs.yml" else ""
        seen = set()
        for n, line in enumerate(text.splitlines(), 1):
            for m in MD_LINK.finditer(line):
                target = m.group(1)
                if re.match(r"^[a-z]+:", target) or target.startswith(("/", "mailto:")):
                    continue
                resolved = os.path.normpath(base / target)
                if resolved in tracked or resolved in dirs or (ROOT / resolved).exists():
                    continue
                key = f"{path}: broken link {target}"
                if key not in seen:
                    seen.add(key)
                    yield key
            for m in DOC_REF.finditer(line):
                ref = m.group(1).rstrip("/.")
                if any(ch in ref for ch in "*<>{}$") or "..." in ref:
                    continue
                if prefix and (ROOT / prefix / ref).exists():
                    continue
                if (ROOT / base / ref).exists():  # written relative to the document itself
                    continue
                if ref in tracked or ref in dirs or (ROOT / ref).exists():
                    continue
                # Generated outputs and build products are named but not tracked.
                if ref.startswith(("tests/lint/", "build/")):
                    continue
                key = f"{path}: names missing path {ref}"
                if key not in seen:
                    seen.add(key)
                    yield key


def c_sources(files, suffixes=(".c", ".h")):
    return [p for p in files if p.endswith(suffixes) and not p.startswith(("vendor/", "renderer/stb/"))
            and "/stb_" not in p and not os.path.basename(p).startswith("stb_")]


def check_file_size(files):
    for path in c_sources(files):
        text = read_text(path)
        if text is None:
            continue
        lines = text.count("\n")
        limit = C_FILE_LIMIT if path.endswith(".c") else H_FILE_LIMIT
        if lines > limit:
            yield f"{path}: over {limit} lines"


FUNC_NAME = re.compile(r"([A-Za-z_]\w*)\s*\(")
NOT_FUNC = re.compile(r"^(typedef|struct|union|enum|#|//|/\*|\*|}|static const|const )|=")


def check_function_size(files):
    """Heuristic for this code base's style: a column-0 signature whose body opens with '{'
    at the end of the signature (or on its own column-0 line) and closes with a column-0 '}'."""
    for path in c_sources(files, (".c", ".inc")):
        text = read_text(path)
        if text is None:
            continue
        name, start, pending = None, None, None
        for n, line in enumerate(text.splitlines(), 1):
            stripped = line.rstrip()
            if start is None:
                at_col0 = bool(line) and not line[0].isspace()
                if at_col0 and "(" in line and not NOT_FUNC.match(line) and not stripped.endswith(";"):
                    m = FUNC_NAME.search(line)
                    pending = m.group(1) if m else None
                    if pending and pending.isupper():  # TEST(suite, name) and similar macros
                        inner = re.match(r"[^(]*\(([^)]*)\)", line)
                        pending = f"{pending}({inner.group(1).strip()})" if inner else pending
                if pending and (stripped.endswith("{") or line.startswith("{")):
                    if line.startswith("{") or at_col0 or line[:1].isspace():
                        name, start, pending = pending, n, None
                elif stripped.endswith(";"):
                    pending = None
            elif line.startswith("}"):
                if n - start - 1 > FUNCTION_LIMIT:
                    shown = name if "(" in name else f"{name}()"
                    yield f"{path}: {shown} over {FUNCTION_LIMIT} lines"
                name, start = None, None


def header_include_flags():
    flags = ["-I.", "-Ishared", "-Ishared/types", "-Igames/warcraft-3", "-Igames/warcraft-3/common",
             "-Igames/warcraft-3/game", "-Igames/warcraft-3/game/api", "-Igames/warcraft-3/game/skills",
             "-DWC3", "-DUSE_FOGOFWAR", '-DBZ_GAME="warcraft-3"']
    try:
        sdl = subprocess.run(["pkg-config", "--cflags", "sdl2"], capture_output=True, text=True, check=True).stdout.split()
        flags += sdl
    except (OSError, subprocess.CalledProcessError):
        pass
    return flags


def check_header_self_contained(files):
    """A header compiles on its own (it includes what it uses)."""
    headers = [p for p in c_sources(files, (".h",)) if not p.startswith(("port/", "packaging/"))]
    flags = header_include_flags()
    cc = os.environ.get("CC", "gcc")

    def compile_one(path):
        proc = subprocess.run([cc, "-fsyntax-only", "-x", "c", *flags, "-"], cwd=ROOT,
                              input=f'#include "{path}"\n', capture_output=True, text=True)
        return None if proc.returncode == 0 else f"{path}: does not compile on its own"

    with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as pool:
        for result in pool.map(compile_one, headers):
            if result:
                yield result


def check_python_compiles(files):
    for path in files:
        if not path.endswith(".py"):
            continue
        proc = subprocess.run([sys.executable, "-I", "-m", "py_compile", path], cwd=ROOT,
                              capture_output=True, text=True,
                              env={**os.environ, "PYTHONPYCACHEPREFIX": str(ROOT / "build" / "pycache")})
        if proc.returncode:
            yield f"{path}: python does not compile"


def check_changelog_entries(files):
    """Every changelog.d/ entry file has the form a release can fold into CHANGELOG.md (tools/changelog.py)."""
    sys.path.insert(0, str(ROOT / "tools"))
    import changelog
    yield from changelog.problems(str(ROOT))


CHECKS = {
    # name: (function, has_baseline)
    "conflict-markers": (check_conflict_markers, False),
    "banned-files": (check_banned_files, False),
    "foreign-games": (check_foreign_games, False),
    "python-compiles": (check_python_compiles, False),
    "changelog-entries": (check_changelog_entries, False),
    "large-files": (check_large_files, True),
    "doc-paths": (check_doc_paths, True),
    "file-size": (check_file_size, True),
    "function-size": (check_function_size, True),
    "headers": (check_header_self_contained, True),
}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--update", action="store_true", help="rewrite baselines to the current findings")
    ap.add_argument("--only", help="comma-separated check names")
    args = ap.parse_args()

    names = args.only.split(",") if args.only else list(CHECKS)
    unknown = [n for n in names if n not in CHECKS]
    if unknown:
        print(f"unknown check(s): {', '.join(unknown)}; known: {', '.join(CHECKS)}", file=sys.stderr)
        return 2

    files = git_files()
    failed = False
    for name in names:
        func, has_baseline = CHECKS[name]
        found = sorted(set(func(files)))
        baseline_path = BASELINE_DIR / f"{name}.txt"
        if has_baseline and args.update:
            BASELINE_DIR.mkdir(parents=True, exist_ok=True)
            header = f"# {name}: known findings; this list only shrinks. Rewrite with `make lint-update`.\n"
            baseline_path.write_text(header + "".join(f"{line}\n" for line in found))
            print(f"{name}: baseline holds {len(found)}")
            continue
        baseline = set()
        if has_baseline and baseline_path.exists():
            baseline = {l for l in baseline_path.read_text().splitlines() if l and not l.startswith("#")}
        new = [f for f in found if f not in baseline]
        fixed = sorted(baseline - set(found))
        if new:
            failed = True
            print(f"{name}: {len(new)} new finding(s)")
            for line in new:
                print(f"  {line}")
        if fixed:
            failed = True
            print(f"{name}: {len(fixed)} baseline entr{'y' if len(fixed) == 1 else 'ies'} fixed; run `make lint-update`")
            for line in fixed:
                print(f"  {line}")
        if not new and not fixed:
            suffix = f" ({len(baseline)} baselined)" if baseline else ""
            print(f"{name}: ok{suffix}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

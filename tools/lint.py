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
import functools
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # -I leaves the script's folder off sys.path
from winenv import add_tool_dirs  # noqa: E402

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
AGENTS_MAX_BYTES = 8_192  # UTF-8 bytes per guide or path rule. Keep reference material in the indexed docs.
RULES_DIR = ".claude/rules/"
AGY_RULES_DIR = ".agents/rules/"
SKILLS_DIR = ".claude/skills/"
# Skills kept verbatim from upstream (docs/vendored-dependencies.md): their links name files in the projects they
# scaffold, not in this repository, and editing them would break the upstream's signed file manifest.
VENDORED_SKILLS = (".claude/skills/game-design/",)
AGY_SKILLS_JSON = ".agents/skills.json"
RULE_PATHS = re.compile(r'\A---\npaths:\n((?:  - "[^"\n]+"\n)+)---\n')
AGY_RULE_HEAD = re.compile(r'\A---\ntrigger: glob\nglobs: "([^"\n]+)"\n---\n')
SKILL_HEAD = re.compile(r"\A---\n(.*?)\n---\n", re.DOTALL)
DOC_REF = re.compile(r"(?<![\w./-])((?:docs|architecture|games|tools|tests)/[A-Za-z0-9_./+-]*[A-Za-z0-9_/])")
MD_LINK = re.compile(r"\]\(([^)\s#]+)(?:#[^)]*)?\)")


def git_files() -> list[str]:
    # Tracked plus new, not ignored files: a check must see a file before its first commit.
    out = subprocess.run(["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"], cwd=ROOT,
                         check=True, capture_output=True).stdout
    return [p for p in out.decode().split("\0") if p and (ROOT / p).exists()]


@functools.lru_cache(maxsize=None)  # every check reads the same files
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
        if not path.endswith(".md") and path not in ("mkdocs.yml",) or path.startswith(VENDORED_SKILLS):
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
                # The match stops before a placeholder or a glob: `tests/t_<topic>.c`, `docs/editor/**`.
                if line[m.end():m.end() + 1] in ("<", "*", "{", "$"):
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
                elif stripped.endswith((";", "}")):  # a prototype, or a whole function on one line
                    pending = None
            elif line.startswith("}"):
                if n - start - 1 > FUNCTION_LIMIT:
                    shown = name if "(" in name else f"{name}()"
                    yield f"{path}: {shown} over {FUNCTION_LIMIT} lines"
                name, start = None, None


# The client's tables of pictures, models and fonts: read through this header, filled and freed by these sources.
CLIENT_TABLE_OWNERS = ("client/cl_tables.h", "client/cl_configstrings.c", "client/cl_main.c")
CLIENT_TABLE_READ = re.compile(r"\bcl\.(?:pics|models|portraits|fonts)\[(?!\d+\])")


def check_client_tables(files):
    """A number from the server reads the client's tables only through client/cl_tables.h, which checks it against the
    table's size: 69 places read them directly, about half without a check, and there a tampered host had the client draw
    what stands behind the table. A number written into the source, as the tests' are, needs no check."""
    for path in c_sources(files, (".c", ".h", ".inc")):
        if not path.startswith("client/") or path in CLIENT_TABLE_OWNERS or path.endswith("_test.inc"):
            continue
        for n, line in enumerate((read_text(path) or "").splitlines(), 1):
            if CLIENT_TABLE_READ.search(line):
                yield f"{path}:{n}: reads one of the client's tables without a check of the number"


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
    # CC may be a command with arguments: `ccache gcc`, or tools/ccache_cc.py when tools/oww.py runs make.
    # A Windows path's backslashes are not shell escapes, and oww.py puts no wrapper in CC there.
    value = os.environ.get("CC", "gcc")
    cc = (shlex.split(value) if os.name != "nt" else [value]) or ["gcc"]
    if not shutil.which(cc[0]):
        # Say so instead of a traceback: on Windows the compiler lives in MSYS2 (tools/oww.py build lint finds it).
        yield f"no C compiler ({cc[0]}) on PATH: the header check did not run"
        return

    def compile_one(path):
        proc = subprocess.run([*cc, "-fsyntax-only", "-x", "c", *flags, "-"], cwd=ROOT,
                              input=f'#include "{path}"\n', capture_output=True, text=True)
        return None if proc.returncode == 0 else f"{path}: does not compile on its own"

    with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as pool:
        for result in pool.map(compile_one, headers):
            if result:
                yield result


def check_python_compiles(files):
    # In this process: one interpreter start per file took 50 s on Windows.
    for path in files:
        if not path.endswith(".py"):
            continue
        text = read_text(path)
        try:
            compile(text or "", path, "exec", dont_inherit=True)
        except (SyntaxError, ValueError) as exc:
            yield f"{path}: python does not compile ({exc.__class__.__name__}, line {getattr(exc, 'lineno', '?')})"


def check_docs_links(files):
    """A page of the docs site links only inside docs/: `mkdocs build --strict` (CI's docs job) refuses a relative
    link that leaves it, which doc-paths accepts because the file exists."""
    for path in files:
        if not (path.startswith("docs/") and path.endswith(".md")):
            continue
        text = read_text(path)
        if text is None:
            continue
        seen = set()
        for m in MD_LINK.finditer(text):
            target = m.group(1)
            if re.match(r"^[a-z]+:", target) or target.startswith("/"):
                continue
            resolved = os.path.normpath(os.path.join(os.path.dirname(path), target)).replace(os.sep, "/")
            if not resolved.startswith("docs/") and target not in seen:
                seen.add(target)
                yield f"{path}: link leaves docs/: {target}"


def glob_regex(pattern: str) -> re.Pattern:
    """A rules file's glob as a regex over repository paths: `**` crosses folders, `*` and `?` stay inside one."""
    out = ""
    for part in re.split(r"(\*\*/|\*\*|\*|\?)", pattern):
        out += {"**/": "(?:.*/)?", "**": ".*", "*": "[^/]*", "?": "[^/]"}.get(part, re.escape(part))
    return re.compile(out + r"\Z")


def agy_glob(pattern: str) -> str:
    # Antigravity evaluates globs against absolute paths, so workspace-relative patterns need a leading `**/`.
    return pattern if pattern.startswith("**/") else f"**/{pattern}"


def check_agent_rules(files):
    """AGENTS.md is loaded into every agent session, so it stays an index; the rules for one part of the tree live in
    .claude/rules/, each loaded only when a file its `paths:` name is opened. Matching .agents/rules/ wrappers and
    .agents/skills.json expose the same rules and skills to Antigravity without duplicating their text."""
    file_set = set(files)
    agents = read_text("AGENTS.md") or ""
    size = len(agents.encode("utf-8"))
    if size > AGENTS_MAX_BYTES:
        yield f"AGENTS.md: {size} bytes, over {AGENTS_MAX_BYTES}"
    claude_names = set()
    for path in files:
        if not (path.startswith(RULES_DIR) and path.endswith(".md")):
            continue
        name = path[len(RULES_DIR):]
        claude_names.add(name)
        text = read_text(path) or ""
        rsize = len(text.encode("utf-8"))
        if rsize > AGENTS_MAX_BYTES:
            yield f"{path}: {rsize} bytes, over {AGENTS_MAX_BYTES}"
        m = RULE_PATHS.match(text)
        if not m:
            yield f"{path}: no `paths:` list at its top (without one it loads into every session)"
            continue
        patterns = re.findall(r'"([^"\n]+)"', m.group(1))
        for pattern in patterns:
            if not any(glob_regex(pattern).match(f) for f in files):
                yield f"{path}: `paths:` entry matches no file: {pattern}"
        if f"({path})" not in agents:
            yield f"{path}: not linked from AGENTS.md (Rules by path)"
        agy_path = f"{AGY_RULES_DIR}{name}"
        if agy_path not in file_set:
            yield f"{agy_path}: missing Antigravity wrapper for {path}"
            continue
        agy_text = read_text(agy_path) or ""
        am = AGY_RULE_HEAD.match(agy_text)
        expected_globs = ", ".join(agy_glob(p) for p in patterns)
        if not am:
            yield f"{agy_path}: expected `trigger: glob` and `globs: \"{expected_globs}\"` frontmatter"
        elif am.group(1) != expected_globs:
            yield f"{agy_path}: `globs:` is {am.group(1)!r}, expected {expected_globs!r}"
        if not re.search(rf"@\[[^\]\n]+\]\(\.\./\.\./{re.escape(path)}\)", agy_text):
            yield f"{agy_path}: missing `@[label](../../{path})` include"
    for path in files:
        if path.startswith(AGY_RULES_DIR) and path.endswith(".md"):
            name = path[len(AGY_RULES_DIR):]
            if name not in claude_names:
                yield f"{path}: no matching {RULES_DIR}{name}"
    skills = [p for p in files if p.startswith(SKILLS_DIR) and p.endswith("/SKILL.md")]
    if skills:
        if AGY_SKILLS_JSON not in file_set:
            yield f"{AGY_SKILLS_JSON}: missing Antigravity skills registry for {SKILLS_DIR}"
        else:
            try:
                cfg = json.loads(read_text(AGY_SKILLS_JSON) or "")
            except json.JSONDecodeError as exc:
                yield f"{AGY_SKILLS_JSON}: invalid JSON ({exc.msg})"
            else:
                entries = cfg.get("entries") if isinstance(cfg, dict) else None
                want = SKILLS_DIR.rstrip("/")
                if not isinstance(entries, list) or not any(
                        isinstance(e, dict) and str(e.get("path", "")).rstrip("/") == want for e in entries):
                    yield f"{AGY_SKILLS_JSON}: entries must include `{want}`"
        for sp in skills:
            folder = Path(sp).parent.name
            sm = SKILL_HEAD.match(read_text(sp) or "")
            if not sm:
                yield f"{sp}: missing YAML frontmatter (`name` and `description` required by Antigravity)"
                continue
            head = sm.group(1)
            nm = re.search(r"^name:\s*(.+?)\s*$", head, re.MULTILINE)
            if not nm or nm.group(1).strip("\"'") != folder:
                yield f"{sp}: frontmatter `name` must match folder `{folder}`"
            dm = re.search(r"^description:\s*(.+?)\s*$", head, re.MULTILINE)
            if not dm or dm.group(1) in (">-", ">", "|", "|-") and not re.search(
                    r"^description:\s*[>|]-?\n(?:  .*\S.*\n?)+", head, re.MULTILINE):
                yield f"{sp}: frontmatter `description` must be non-empty"


GAME_DIR = "games/warcraft-3/game/"
GAME_LAYOUT_DOC = "docs/games/warcraft-3/game-module-layout.md"
GAME_LAYOUT_ROW = re.compile(r"^\| `(\w+)/` \|")


def check_game_layout(files):
    """The game module's domain map (docs/games/warcraft-3/game-module-layout.md): no new top-level source, and a
    moved source sits in the folder its row names."""
    text = read_text(GAME_LAYOUT_DOC) or ""
    folder_of = {}
    for line in text.splitlines():
        row = GAME_LAYOUT_ROW.match(line)
        if row:
            for name in re.findall(r"`([\w]+\.c)`", line):
                folder_of[name] = row.group(1)
    if not folder_of:
        yield f"{GAME_LAYOUT_DOC}: no domain rows found"
        return
    for path in files:
        if not path.startswith(GAME_DIR) or not path.endswith(".c"):
            continue
        rest = path[len(GAME_DIR):]
        name = os.path.basename(rest)
        folder = os.path.dirname(rest)
        if not folder and name not in folder_of:
            yield f"{path}: new top-level source; put it in its domain folder"
        elif folder and name in folder_of and folder != folder_of[name]:
            yield f"{path}: the domain map puts {name} in {folder_of[name]}/"


def check_changelog_entries(files):
    """Every changelog.d/ entry file has the form a release can fold into CHANGELOG.md (tools/changelog.py)."""
    sys.path.insert(0, str(ROOT / "tools"))
    import changelog
    yield from changelog.problems(str(ROOT))


def check_design_system(files):
    """docs/design/ says what the code does: names, colors, sizes and the table of settings (tools/design_system.py)."""
    import design_system
    yield from design_system.problems(ROOT)


CHECKS = {
    # name: (function, has_baseline)
    "conflict-markers": (check_conflict_markers, False),
    "banned-files": (check_banned_files, False),
    "foreign-games": (check_foreign_games, False),
    "python-compiles": (check_python_compiles, False),
    "changelog-entries": (check_changelog_entries, False),
    "docs-links": (check_docs_links, False),
    "design-system": (check_design_system, False),
    "agent-rules": (check_agent_rules, False),
    "game-layout": (check_game_layout, False),
    "client-tables": (check_client_tables, False),
    "large-files": (check_large_files, True),
    "doc-paths": (check_doc_paths, True),
    "file-size": (check_file_size, True),
    "function-size": (check_function_size, True),
    "headers": (check_header_self_contained, True),
}

# What to do about a new finding, printed under it: the answer every worker otherwise looks up.
HINTS = {
    "conflict-markers": "finish the merge: keep the wanted lines and delete the markers.",
    "banned-files": "retail data and binaries never enter git; generate test fixtures from "
                    "games/warcraft-3/tests/resources-src/.",
    "changelog-entries": "see changelog.d/README.md.",
    "docs-links": "link a file outside docs/ by its GitHub URL "
                  "(https://github.com/saschb2b/open-work-work/blob/dev/<path>), as mkdocs --strict requires.",
    "design-system": "change the page with the code (docs/design/index.md, \"How it is kept\"), then run "
                     "`python3 tools/oww.py design --write`.",
    "agent-rules": "AGENTS.md is read at the start of every session: move the rule into the .claude/rules/ file for "
                   "its paths, or into a doc, and leave one line. A rules file starts with `---`, `paths:`, one "
                   "`  - \"glob\"` per line, `---`, is linked from AGENTS.md's Rules by path, and has a matching "
                   ".agents/rules/ wrapper (`trigger: glob`, `globs:`, `@[label](../../.claude/rules/<name>.md)`). "
                   "Skills under .claude/skills/ need frontmatter `name`/`description` and .agents/skills.json.",
    "game-layout": "see docs/games/warcraft-3/game-module-layout.md: a new source goes into its domain folder, a "
                   "moved one into the folder its row names; a new domain adds a row there.",
    "client-tables": "read it with CL_Pic(), CL_Model(), CL_Portrait() or CL_Font() (client/cl_tables.h): the number is "
                     "the server's, and the host of a joined game can send any.",
    "large-files": "keep tracked files under 1 MiB: shrink the picture (JPEG, 1280 px wide) or generate the data.",
    "doc-paths": "fix the path or link; a path that is only an example needs a <placeholder> in it.",
    "file-size": "put the new code in a new file beside this one (a new test file, a new ed_<feature>.c/.h); sources "
                 "are found by wildcard. Do not pack or delete lines to fit. A file already in the baseline may grow.",
    "function-size": "split the function; a function already in the baseline may grow.",
    "headers": "include what the header uses, so it compiles on its own.",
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

    add_tool_dirs()  # Windows: git and gcc live in different places (tools/winenv.py)
    files = git_files()
    failed = False
    for name in names:
        func, has_baseline = CHECKS[name]
        found = sorted(set(func(files)))
        baseline_path = BASELINE_DIR / f"{name}.txt"
        if has_baseline and args.update:
            BASELINE_DIR.mkdir(parents=True, exist_ok=True)
            header = f"# {name}: known findings; this list only shrinks. Rewrite with `make lint-update`.\n"
            # newline: Windows Python would write CR LF and show every baseline as changed.
            baseline_path.write_text(header + "".join(f"{line}\n" for line in found), encoding="utf-8", newline="\n")
            print(f"{name}: baseline holds {len(found)}")
            continue
        baseline = set()
        if has_baseline and baseline_path.exists():
            baseline = {l for l in baseline_path.read_text(encoding="utf-8").splitlines() if l and not l.startswith("#")}
        new = [f for f in found if f not in baseline]
        fixed = sorted(baseline - set(found))
        if new:
            failed = True
            print(f"{name}: {len(new)} new finding(s)")
            for line in new:
                print(f"  {line}")
            print(f"  -> {HINTS[name]}")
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

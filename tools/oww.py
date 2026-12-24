#!/usr/bin/env python3
"""Agent and shell front end for Open Work Work: build, check and look at the game.

  tools/oww.py doctor                               what this machine has: toolchain, game data, what is built
  tools/oww.py build [build|check|test|lint|release]  run make; print only the complaints
  tools/oww.py build TARGET|VAR=VALUE ...           any other make arguments, e.g. `build test-commands test-menu`
  tools/oww.py test SUITE [PATTERN] [--roc]         build one suite and run it (or its tests matching PATTERN)
  tools/oww.py test SUITE [PATTERN] --asan          the same with AddressSanitizer and UBSan (docs/sanitizers.md)
  tools/oww.py trace SUITE [PATTERN] --at FILE:LINE [FORMAT] EXPR ...  print values at a line under gdb (oww_trace.py)
  tools/oww.py linux [TARGET|VAR=VALUE ...]         the same make in CI's Linux image (Docker); --reset drops its tree
  tools/oww.py docs                                 CI's strict docs build (mkdocs, or a Python container without it)
  tools/oww.py design [--write]                     docs/design/ against the code; --write what is made from it
  tools/oww.py shot [START] [--roc] [--frame N] [--size WxH] [-- extra engine args]
  tools/oww.py shot [START] --do "wait 2; click 640 400; key Escape; shot a"  an input script; its shots by name
  tools/oww.py shot [START] ... --base [REF]        also the same scene with REF's build (oww_compare.py)
  tools/oww.py compare A B [C] [--crop x,y,w,h] [--zoom N]  labelled panels, A vs B and both vs C
  tools/oww.py media PR FILE... [--labels L,L,L]    pictures onto pr-media; pinned URLs and the PR table
  tools/oww.py clean [--yes]                        what finished agent sessions left; removed with --yes (oww_clean.py)
  tools/oww.py tick MAP [--ticks N] [--runs N] [--budget-ms MS]  server tick per tick against a budget (oww_tick.py)
  tools/oww.py match MAP A B [--games N]            computer against computer without a window; wins of each (oww_match.py)
  tools/oww.py roundtrip [MAP ...]                  maptool -roundtrip over maps; print the ones that fail
  tools/oww.py melee [MAP ...]                      maptool -melee over maps; print the ones its rule does not predict
  tools/oww.py jassgen [MAP ...]                    maptool -jassgen over maps; count what the generated script parts match
  tools/oww.py misc [MAP ...]                       maptool -misc over maps; sum their gameplay constants and interface
  tools/oww.py editor [--bridge DIR] [--shot] CMD   send live AI bridge commands to the running map editor
  tools/oww.py retail MAP [--result NAME] [--driver CMD] [--clicks NAME] [--timeout S]  retail 1.29.2 under Wine
  tools/oww.py retail MAP --do "wait 30; click 512 384; shot a"  the same input script against retail
  tools/oww.py retail MAP --menu --do-file FILE     from the main menu, for what only a lobby sets (a computer's level)
  tools/oww.py retail [MAP] --lan --driver CMD      a host and a guest on one LAN, both at the main menu
  tools/oww.py retail MAP --video F.mkv --audio F.wav  record its screen (ffmpeg) and its sound (PipeWire)
  tools/oww.py retail --cleanup                     stop what ended retail runs left behind
  tools/oww.py parity PROBE [--ensure|--record]     compare a probe by name or path with retail
  tools/oww.py tower-bench [--ensure|--record]      compare engine combat rules on an isolated tower range
  tools/oww.py loop [PATTERN [PROBE]]               check, test, optionally replay. No arguments repeats the selection
  tools/oww.py loop 'wc3_current_order_idle.*' current-order  after parity current-order --ensure
  tools/oww.py queue [--claim AREA | --release]     coordinate parity and bug work across worktrees
  tools/oww.py data cat|ls|find|grep|slk|str|img ...  read retail files as the engine loads them (tools/oww_data.py)

It runs from any shell on any platform (`python tools/oww.py ...` where there is no `python3`). On Windows it
finds MSYS2 by itself ($MSYS2_ROOT, else C:/msys64), runs make in its MINGW64 environment and starts the built
programs with their DLLs on PATH, so PowerShell and Git Bash need no setup. Every run's whole output is kept in
build/logs/; the answer is the complaints and the log's path.

`build check` runs every module through the compiler's front end only (`check-game`, `check-editor`, ... for one):
errors and warnings in seconds, where a build takes minutes. `build release` is CI's release build
(BUILD=release FFMPEG=1 WERROR=1) in a tree of its own, build/release/, so the debug tree stays as it is.

`linux` runs make in CI's Linux image for the suites that need Linux (test-menu, test-wc3-engine, the renderer
suites) on a Windows or macOS machine. The sources go into a Docker volume that belongs to this checkout, so
those builds are incremental too and nothing is written here; its log lands in build/logs/ like any other.

`test` takes a suite of `make test-<suite>` (commands, core, menu, server-net, wc3-engine, ...). With a PATTERN
(`'editor.*'`, `'wc3_save.rejects*'`) it builds that suite's program and runs only the matching tests; the engine
suite runs them in The Frozen Throne's data unless --roc.

START is `menu` (the default), any `menu_<scene>` command such as `menu_options`
or `menu_single_player_campaign`, or a map path such as `Maps/(4)LostTemple.w3m`
or `Maps/Campaign/Human01.w3m`. The game captures frame N with the engine's
`screenshot` command, quits, and prints the picture's path plus the log lines
worth reading. The window is hidden and edge scrolling is off: with the mouse outside
the window the camera would otherwise scroll into the fog of war and the world looks black.

`roundtrip` reads each map through the map-file codecs, writes every file back and
saves a copy (docs/editor.md). Without MAP it takes every map of the data folder:
the .w3m/.w3x files under Maps/ and the maps inside War3.mpq, War3x.mpq,
War3Local.mpq and War3xLocal.mpq (a Battle.net install keeps the campaigns in the
Local archives). It prints the report of each map that does not round-trip.

`melee` asks of the same maps whether World Editor's melee rule (docs/editor/melee.md) predicts war3map.w3i's
melee flag, and prints each map it does not.

`jassgen` writes each part of war3map.j from the same maps' files and triggers and counts the parts that stand in
the map's own script as generated (docs/editor/map-script.md, docs/editor/triggers.md); every line is in
build/logs/jassgen.log.

`misc` reads the same maps' war3mapMisc.txt and war3mapSkin.txt with World Editor's metadata
(docs/editor/gameplay-constants.md), sums their keys and prints each map with a key the editor's text edit would lose.

Retail data is never in the repository. The data directory comes from $WC3DATA, else the first line of the
git-ignored file `.wc3data` at the root of this checkout, else the same file in the repository's main checkout
(so one file serves every git worktree). It is the folder holding War3.mpq and War3x.mpq.
"""

from __future__ import annotations

import argparse
from collections import Counter
import difflib
import hashlib
import io
import os
import re
import shlex
import shutil
import signal
import subprocess
import sys
import tarfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # -I leaves the script's folder off sys.path
from winenv import MSYS_PREFIX, add_tool_dirs, msys_bin, msys_root, msys_system  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
EXE = ".exe" if os.name == "nt" else ""  # the MSYS2 build names its programs openwarcraft3.exe and so on
BINARY = ROOT / "build" / "bin" / f"openwarcraft3{EXE}"
MAPTOOL = ROOT / "build" / "bin" / f"maptool{EXE}"
MPQTOOL = ROOT / "build" / "bin" / f"mpqtool{EXE}"
MAP_ARCHIVES = ("War3.mpq", "War3x.mpq", "War3Local.mpq", "War3xLocal.mpq")
SHOTS = ROOT / "build" / "shots"
LOGS = ROOT / "build" / "logs"
COMPLAINT = re.compile(r"(error|warning:|\bFAIL\b|\*\*\*|new finding|fixed; run|undefined reference|No rule)", re.I)
# shared/test.c ends every run with "=== N/M assertions passed in K test(s) ===": no such line means a crash.
TEST_SUMMARY = re.compile(r"=== \d+/\d+ assertions passed")
PASSED = re.compile(r"^=== (\d+)/\1 assertions passed in ([1-9]\d*) test\(s\)(?!, \d+ failed)(?: in \d+ ms)?(?: ===)?")
FAILURE = re.compile(r"^\s*FAIL\b|\bFAILED\b|\bFAIL$|:\d+.*error:|\*\*\* \[|"
                     r"undefined reference|No rule|^Traceback|^=== |^ERROR: \w+ \(", re.I)
MAX_COMPLAINTS = 60  # lines; a broken header repeats one error per includer, and the log has the rest
NOISE = re.compile(r"^(GL_EXTENSIONS|Can't add archive|WC3: map data overlay missing)")
LOG_KEEP = re.compile(r"(error|fail|warn|assert|crash|Video mode applied|MSAA:|UI_SetScreen|Wrote screenshots|"
                      r"Server initialization|JASS runtime)", re.I)

# common/video_modes.h, in index order (vid_mode N).
VIDEO_MODES = ["640x480", "800x600", "1024x768", "1152x864", "1280x720", "1280x960", "1280x1024", "1366x768",
               "1600x900", "1600x1200", "1920x1080", "1920x1200", "2560x1440", "1280x800"]

# `release` is CI's release build (-O2 warns where -O0 does not, warnings are errors) in a tree of its own: make
# does not notice a changed flag, so sharing build/bin with the debug build would need a `make clean` each way.
# The programs find share/ beside bin/ (common/main.c), so each tree installs its own (install-share). Without it a
# game started outside the repository, as `match` starts them, has neither our config.cfg nor our scripts.
RELEASE_TREE = ["BUILD=release", "FFMPEG=1", "WERROR=1", "BIN_DIR=build/release/bin", "LIB_DIR=build/release/lib",
                "SHARE_INSTALL=build/release/share"]
# `test --asan` builds with AddressSanitizer and UndefinedBehaviorSanitizer in a tree of its own (docs/sanitizers.md).
# Each report is printed and the run goes on, so one run names every finding of the tests it ran.
ASAN_TREE = ["SANITIZE=1", "BIN_DIR=build/asan/bin", "LIB_DIR=build/asan/lib", "SHARE_INSTALL=build/asan/share"]
SANITIZER_ENV = {"ASAN_OPTIONS": "halt_on_error=0:detect_leaks=0:detect_odr_violation=0",
                 "UBSAN_OPTIONS": "print_stacktrace=1:halt_on_error=0"}
MAKE_TARGETS = {
    "build": ["build"],
    "check": ["check"],
    "test": ["-k", "test"],
    "lint": ["lint"],
    "release": [*RELEASE_TREE, "build"],
}

# Every compile through make goes through one ccache, shared by all worktrees of the repository, when ccache is
# installed (docs/build-and-renderer-platforms.md#compiler-cache); OWW_CCACHE=0 builds without it.
CCACHE_WRAPPER = ROOT / "tools" / "ccache_cc.py"
CCACHE_HIT = {"direct_cache_hit", "preprocessed_cache_hit"}

# `test SUITE PATTERN`: the program a suite builds (its make target is that path) and how it takes a pattern.
# Suites outside this table run whole, through `make test-<suite>`.
ENGINE_TESTS = "openwarcraft3-tests"
LINUX_IMAGE = "open-work-work-ci"  # tools/ci/Dockerfile; `linux` builds it when it is missing
TEST_PROGRAMS = {
    "core": "test_openwarcraft3",
    "commands": "test_commands",
    "menu": "test_openwarcraft3_ui",
    "server-net": "test_server_net",
    "update": "test_update",
    "lan-share": "test_lan_share",
    "mapsite": "test_mapsite",
    "mpq-compression": "test_mpq_compression",
    "sound": "test_sound",
    "renderer-model": "test_renderer_model",
    "renderer-frame": "test_renderer_frame",
    "renderer-view": "test_renderer_view",
    "renderer-font": "test_renderer_font",
    "mdx-ui": "test_mdx_ui",
    "mdx-geoset": "test_mdx_geoset",
    "mdx-texture": "test_mdx_texture",
    "ui-canvas": "test_ui_canvas",
    "gl-shader": "test_gl_shader",
    "wc3-engine": ENGINE_TESTS,
}


def main_checkout() -> Path | None:
    """The repository's main checkout when this is one of its git worktrees, else None."""
    proc = subprocess.run(["git", "rev-parse", "--path-format=absolute", "--git-common-dir"], cwd=ROOT,
                          capture_output=True, text=True)
    common = Path(proc.stdout.strip()) if proc.returncode == 0 and proc.stdout.strip() else None
    return common.parent if common and common.name == ".git" and common.parent != ROOT else None


def data_marker() -> tuple[str, str]:
    """(path, where it was named): $WC3DATA, this checkout's .wc3data, then the main checkout's."""
    value = os.environ.get("WC3DATA", "").strip()
    if value:
        return value, "$WC3DATA"
    main = main_checkout()
    for marker in (ROOT / ".wc3data", *([main / ".wc3data"] if main else [])):
        lines = marker.read_text(encoding="utf-8").splitlines() if marker.exists() else []
        if lines and lines[0].strip():
            return lines[0].strip(), str(marker)
    return "", ""


def make_data_args(args: list[str], marker=data_marker) -> list[str]:
    """WC3DATA=<the folder data_marker names> for make, unless `args` name one. game.mk sets its own default, the
    checkout's data/Warcraft III, which beats $WC3DATA from the environment, so make test-render-golden, run and the
    audits read nothing when the folder was named in .wc3data (#2320). Spaces, parentheses and quotes are escaped
    with a backslash as that default is: game.mk's recipes use the value unquoted (-data $(WC3DATA)) and quoted with
    every backslash removed ("$(subst \\,,$(WC3DATA))"), so Windows separators become forward slashes first."""
    value, _ = marker()
    if not value or any(arg.startswith("WC3DATA=") for arg in args):
        return []
    return ["WC3DATA=" + re.sub(r"""([ ()&;'"])""", r"\\\1", os.path.expanduser(value).replace("\\", "/"))]


def data_dir() -> Path:
    value, _ = data_marker()
    if not value:
        main = main_checkout()
        shared = f" (or into {main / '.wc3data'}, which every worktree reads)" if main else ""
        raise SystemExit(f"No game data: set WC3DATA or write the data folder's path into .wc3data{shared}")
    path = Path(os.path.expanduser(value))
    if not (path / "War3.mpq").exists():
        raise SystemExit(f"{path} holds no War3.mpq")
    return path


def make_command(args: list[str]) -> tuple[list[str], dict[str, str]]:
    """make and its environment. A Windows shell without make (PowerShell, Git Bash) goes through MSYS2's bash."""
    env = dict(os.environ)
    if os.name != "nt" or shutil.which("make"):
        return ["make", *args], env
    root = msys_root()
    if not root:
        raise SystemExit("No make on PATH and no MSYS2 in C:\\msys64: install it (docs/windows-build.md) or set "
                         "MSYS2_ROOT")
    # OS=Windows_NT is how the Makefile knows Windows. Not a login shell: that would move to $HOME and run the
    # user's own profile, whose output lands in every answer; the two PATH entries are all the build needs of it.
    env.update(MSYSTEM=msys_system(), OS="Windows_NT")
    script = f'export PATH=/{MSYS_PREFIX[msys_system()]}/bin:/usr/bin:$PATH; exec make "$@"'
    return [str(root / "usr" / "bin" / "bash.exe"), "-c", script, "make", *args], env


def tool_env() -> dict[str, str]:
    """The environment a built program starts in. Windows has no RPATH: it finds the engine's DLLs (build/lib)
    and MSYS2's (SDL2, zlib, ...) through PATH. Its sound goes to SDL's dummy driver, which keeps the mixer's clock
    but plays nothing, so a game started in the background is silent; a set SDL_AUDIODRIVER wins."""
    dirs = [str(ROOT / "build" / "lib"), *([str(msys_bin())] if os.name == "nt" and msys_bin() else [])]
    return {**os.environ, "PATH": os.pathsep.join([*dirs, os.environ.get("PATH", "")]),
            "SDL_AUDIODRIVER": os.environ.get("SDL_AUDIODRIVER", "dummy")}


def ccache_make_args(python: str, ccache: str, wrapper: str, compiler: str = "gcc") -> list[str]:
    """make's CC: tools/ccache_cc.py, which turns the Makefile's unity builds (standard input) and compile-and-link
    calls into the one-source compiles ccache caches. CCACHE= keeps commands.mk from putting ccache in front of it."""
    return [f"CC={shlex.join([python, '-I', '-S', wrapper, ccache, compiler])}", "CCACHE="]


def ccache_setup(which=shutil.which, os_name: str = os.name, platform: str = sys.platform,
                 environ=os.environ, root: Path = ROOT) -> tuple[list[str], dict[str, str]]:
    """The make arguments and environment that put ccache under every compile: nothing without ccache, with
    OWW_CCACHE=0, or on Windows (MSYS2's make and a native Python disagree on paths). CCACHE_BASEDIR at the checkout
    makes its paths relative, so every worktree hashes the same and a fresh one is a cache hit. `root` is the checkout
    make runs in."""
    ccache = which("ccache")
    if not ccache or os_name == "nt" or environ.get("OWW_CCACHE", "1") == "0":
        return [], {}
    compiler = "clang" if platform.startswith("openbsd") else "gcc"  # the Makefile's own choice of CC
    return ccache_make_args(sys.executable, ccache, str(CCACHE_WRAPPER), compiler), {"CCACHE_BASEDIR": str(root)}


def ccache_summary(stats: Path) -> str:
    """'; ccache H hits, M misses' from a CCACHE_STATSLOG file (one line per counter per compile), then deleted."""
    if not stats.exists():
        return ""
    lines = stats.read_text(encoding="utf-8", errors="replace").splitlines()
    stats.unlink()
    hits, misses = sum(line in CCACHE_HIT for line in lines), lines.count("cache_miss")
    return f"; ccache {hits} hits, {misses} misses" if hits or misses else ""


class Stopped(BaseException):
    """SIGTERM or SIGHUP reached the tool (a closed terminal or agent session, a killed `timeout`). It unwinds like
    Ctrl-C, so run_owned stops the tool's children on the way out; a caller catching SystemExit does not catch it."""


def stop_on_signals() -> None:
    """Without this, SIGTERM and SIGHUP end Python at once: no `finally` runs and the children run on."""
    def stop(signum, _frame):
        raise Stopped(signum)
    for name in ("SIGTERM", "SIGHUP"):
        if hasattr(signal, name):  # Windows has no SIGHUP
            signal.signal(getattr(signal, name), stop)


def stop_child(proc: subprocess.Popen, grace: float = 5.0) -> None:
    """End a child and what it started: its process group on POSIX (run_owned starts it in one of its own: make's
    test programs, the game), the process tree on Windows. SIGTERM first, so a game shuts down; SIGKILL to what is
    left of the group after grace, even when the child itself ended: a grandchild may ignore SIGTERM (#422)."""
    if proc.poll() is not None:
        return
    deadline = time.monotonic() + grace
    try:
        if os.name == "nt":
            subprocess.run(["taskkill", "/T", "/F", "/PID", str(proc.pid)], capture_output=True)
        else:
            os.killpg(proc.pid, signal.SIGTERM)
        proc.wait(timeout=grace)
    except (subprocess.TimeoutExpired, ProcessLookupError):  # the latter: it ended between the poll and the signal
        pass
    if os.name != "nt":
        try:  # the group outlives its leader while a member runs, and its id is not reused until it is empty
            while time.monotonic() < deadline:
                os.killpg(proc.pid, 0)
                time.sleep(0.05)
            os.killpg(proc.pid, signal.SIGKILL)
        except ProcessLookupError:  # the group is empty
            pass
    proc.kill()  # a no-op for an ended child; Windows, when taskkill could not end it
    proc.wait()


def run_owned(cmd: list[str], timeout: float | None = None, **kwargs) -> subprocess.CompletedProcess:
    """subprocess.run for a child this tool owns, its output captured as text: on every way out of the tool (a
    timeout, an exception, Ctrl-C, Stopped) the child and everything it started are stopped, so no game or test
    program outlives the tool. See .claude/rules/tools.md."""
    with subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, encoding="utf-8",
                          errors="replace", start_new_session=os.name != "nt", **kwargs) as proc:
        try:
            out, err = proc.communicate(timeout=timeout)
        except BaseException:
            stop_child(proc)
            raise
    return subprocess.CompletedProcess(cmd, proc.returncode, out, err)


def keep_log(name: str, text: str) -> Path:
    LOGS.mkdir(parents=True, exist_ok=True)
    path = LOGS / f"{name}.log"
    path.write_text(text, encoding="utf-8", newline="\n")
    return path


def display_path(path: Path) -> str:
    path = Path(path)
    cwd = Path.cwd()
    return str(path.relative_to(cwd) if path.is_relative_to(cwd) else path)


def test_diagnostics(found: list[str], failed: bool) -> tuple[list[str], int]:
    """Keep failures ahead of warnings and repetitive output from negative tests."""
    diagnostics, passes = [], []
    for line in found:
        # Another shard can write before a summary or between its count and closing delimiter.
        match = TEST_SUMMARY.search(line)
        if match and match.start():
            prefix, line = line[:match.start()], line[match.start():]
            if COMPLAINT.search(prefix):
                diagnostics.append(prefix)
        if passed := PASSED.match(line):
            passes.append(passed)
            if trailing := line[passed.end():].strip():
                diagnostics.append(trailing)
        else:
            diagnostics.append(line)
    summaries = [m[0] for m in passes]
    if len(passes) > 1:
        assertions, tests = (sum(int(m[i]) for m in passes) for i in (1, 2))
        summaries = [f"=== {assertions}/{assertions} assertions passed in {tests} test(s) ({len(passes)} runs) ==="]
    errors, warnings, other = [], [], []
    for line in diagnostics:
        if FAILURE.search(line):
            errors.append(line)
        elif "warning:" in line.lower():
            warnings.append(line)
        else:
            other.append(line)
    priority = errors + summaries + warnings
    limit = MAX_COMPLAINTS if failed else min(MAX_COMPLAINTS, len(set(priority)) + 3)
    return priority + other, limit


def complaints_of(lines: list[str], kind: str = "", failed: bool = False) -> list[str]:
    if kind == "lint":
        found = [line for line in lines if not line.endswith(": ok") and " ok (" not in line]
    else:
        found = [line for line in lines if (COMPLAINT.search(line) or TEST_SUMMARY.search(line)
                                            or line.startswith(("Traceback", "FAILED")))
                 and "JASS runtime error" not in line]
    limit = MAX_COMPLAINTS
    if kind == "test" or kind.startswith("test-"):
        found, limit = test_diagnostics(found, failed)
    # A test that logs the same warning on every load, or a header's warning in every includer, says it once.
    times = Counter(found)
    found = [line + (f"  [x{count}]" if count > 1 else "") for line, count in times.items()]
    return found[:limit] + ([f"... {len(found) - limit} more in log"] if len(found) > limit else [])


def run_make(kind: str = "build", *more: str) -> tuple[bool, str]:
    """`kind` is one of MAKE_TARGETS, or the first of any other make arguments (targets, VAR=VALUE)."""
    args = [*MAKE_TARGETS[kind], *more] if kind in MAKE_TARGETS else [kind, *more]
    # The umbrella `test` runs its suites through its own parallel sub-make.
    jobs = [] if kind == "test" else [f"-j{os.cpu_count() or 4}"]
    cc_args, cc_env = ccache_setup()
    cmd, env = make_command([*jobs, *cc_args, *args, *make_data_args(args)])
    stats = LOGS / f"ccache-{os.getpid()}.log"
    if cc_args:
        LOGS.mkdir(parents=True, exist_ok=True)
        stats.unlink(missing_ok=True)
        env.update(cc_env, CCACHE_STATSLOG=str(stats))
    started = time.time()
    proc = run_owned(cmd, cwd=ROOT, env=env)
    out = proc.stdout + proc.stderr
    log = keep_log("make-" + re.sub(r"[^A-Za-z0-9_.=-]+", "_", "_".join(args)).strip("_")[:80], out)
    head = f"make {' '.join(args)}: {'ok' if proc.returncode == 0 else f'exit {proc.returncode}'} " \
           f"in {time.time() - started:.0f}s{ccache_summary(stats)}; log {display_path(log)}"
    return proc.returncode == 0, "\n".join([head, *complaints_of(out.splitlines(), kind, proc.returncode != 0)])


def test_suites() -> list[str]:
    """The suite of every TEST(suite, name) in the test folders."""
    found: set[str] = set()
    for folder in ("tests", "games/warcraft-3/tests", "games/warcraft-3/game/tests"):
        for path in (ROOT / folder).glob("*.c"):
            found.update(re.findall(r"^TEST\((\w+),", path.read_text(encoding="utf-8", errors="replace"), re.M))
    return sorted(found)


def make_prerequisites(target: str, tree: list[str] | None = None) -> list[str]:
    """What make builds before it runs `target`, read from make's own database (`make -pq`): its prerequisites, with
    each shard (a prerequisite named `target-*`, which runs tests itself) replaced by the shard's own. `tree` holds
    the VAR=VALUE arguments of another build tree (ASAN_TREE)."""
    cmd, env = make_command(["-pq", *(tree or []), target])
    proc = subprocess.run(cmd, cwd=ROOT, env=env, capture_output=True, text=True, encoding="utf-8", errors="replace")
    rules: dict[str, list[str]] = {}
    for line in proc.stdout.splitlines():
        rule = re.match(r"([^\s:#=$]+):(?![:=])(.*)", line)
        if rule and "$" not in rule[2]:  # the variables section prints unexpanded recipes; the files section, rules
            rules.setdefault(rule[1], rule[2].split("|")[0].split())  # what follows | is order-only
    if target not in rules:
        raise SystemExit(f"make -pq {target} names no rule for {target}:\n{proc.stderr.strip()}")
    found: list[str] = []
    for name in rules[target]:
        for dep in rules.get(name, []) if name.startswith(f"{target}-") else [name]:
            if dep not in found:
                found.append(dep)
    return found


def run_test(suite: str, pattern: str = "", roc: bool = False, asan: bool = False, *,
             check: bool = False) -> tuple[bool, str]:
    """One suite of `make test-<suite>`; with a pattern, only its matching tests. With `asan`, the suite's program
    built with the sanitizers (ASAN_TREE), and each sanitizer finding counts as a failure."""
    suite = suite.removeprefix("test-")
    if not pattern and not asan:
        return run_make(f"test-{suite}")
    program = TEST_PROGRAMS.get(suite)
    if not program:
        raise SystemExit(f"{suite} takes no pattern (it is not one test program): run it whole, or one of "
                         f"{', '.join(sorted(TEST_PROGRAMS))}")
    tree = ASAN_TREE if asan else []
    if asan:  # the fixture tools make runs (mpqtool, ...) are instrumented too
        os.environ.update(SANITIZER_ENV)
    binary = f"build/{'asan/' if asan else ''}bin/{program}{EXE}"
    # Share one make invocation between the loop's compiler checks and the test program, fixtures and tools.
    targets = make_prerequisites(f"test-{suite}", tree)
    if check:
        targets.insert(0, "check")
    ok, text = run_make(*tree, *(["install-share"] if asan else []), *targets)
    if not ok:
        return False, text
    pattern = pattern or "*"
    cmd = [str(ROOT / binary), pattern]
    if program == ENGINE_TESTS:
        cmd = [str(ROOT / binary), "-data", "build/tests", *([] if roc else ["-tft"]), "+dedicated", "1", "+test", pattern]
    started = time.time()
    proc = run_owned(cmd, cwd=ROOT, env={**tool_env(), **(SANITIZER_ENV if asan else {})})
    lines = (proc.stdout + proc.stderr).splitlines()
    log = keep_log(f"test-{suite}{'-asan' if asan else ''}", "\n".join(lines) + "\n")
    found = complaints_of(lines, "test", proc.returncode != 0)
    if asan:
        import sanitizer_report
        sanitized = sorted(f for f in sanitizer_report.findings("\n".join(lines)) if not f.startswith("test-failure"))
        found += [f"sanitizer: {f}" for f in sanitized]
        if sanitized:
            proc.returncode = proc.returncode or 1
    # Only parallel make output can have a summary after another shard's text.
    ran = any(TEST_SUMMARY.match(line) for line in lines)
    if not ran:  # a crash prints no summary: show where the output stopped
        found += ["no summary line: the program stopped early (a crash?). Last lines:", *lines[-8:]]
    elif any(" in 0 test(s)" in line for line in lines):  # a typo in the pattern must not read as a pass
        near = difflib.get_close_matches(pattern.split(".")[0].strip("*"), test_suites(), n=8, cutoff=0.5)
        found, ran = [f"no test matches {pattern!r} (suite.test, with * wildcards)"
                      + (f"; suites with a name like it: {', '.join(near)}" if near else "")], False
    state = "ok" if proc.returncode == 0 and ran else f"exit {proc.returncode}" if proc.returncode else "no test ran"
    head = f"{suite} {pattern!r}: {state} in {time.time() - started:.0f}s; log {display_path(log)}"
    if "\n" in text:  # Keep compiler diagnostics and the build log path even on a successful build.
        head = f"{text}\n{head}"
    elif check:
        head = f"make check: ok, {head}"
    return proc.returncode == 0 and ran, "\n".join([head, *found])


def linux_volume() -> str:
    """This checkout's Linux build tree: a Docker volume of its own, so builds there stay incremental between runs
    and never touch this machine's build/."""
    return "oww-linux-" + hashlib.sha1(str(ROOT).lower().encode()).hexdigest()[:10]


DOC_PICTURES = re.compile(r"^docs/.*\.(jpe?g|png|gif)$", re.I)


def source_tar(out, pictures: bool = True) -> int:
    """Write the checkout's tracked and new files to `out` as a tar stream, with git's executable bits, which a
    Windows file system does not keep. `.oww-files` lists them, so the receiver can delete what is gone from the
    checkout."""
    def git(*args):
        return subprocess.run(["git", *args], cwd=ROOT, check=True, capture_output=True).stdout.decode().split("\0")
    executable = {entry.split("\t", 1)[1] for entry in git("ls-files", "-s", "-z") if entry.startswith("100755")}
    names = [n for n in git("ls-files", "-z", "--cached", "--others", "--exclude-standard")
             if n and (ROOT / n).is_file() and (pictures or not DOC_PICTURES.match(n))]
    with tarfile.open(fileobj=out, mode="w|") as tar:
        listing = "".join(f"./{name}\n" for name in names).encode()
        info = tarfile.TarInfo(".oww-files")
        info.size, info.mtime = len(listing), time.time()
        tar.addfile(info, io.BytesIO(listing))
        for name in names:
            info = tar.gettarinfo(str(ROOT / name), arcname=name)
            info.mode, info.uid, info.gid, info.uname, info.gname = (0o755 if name in executable else 0o644), 0, 0, "", ""
            with open(ROOT / name, "rb") as f:
                tar.addfile(info, f)
    return len(names)


# Runs in the container: bring the last run's tree up to the checkout, drop files the checkout no longer has (build/
# is the Linux build's own), then make. A file is written only when its content changed, and then with the
# container's own time: unchanged files keep theirs, so make rebuilds only what changed, and a changed file is newer
# than everything the last run built. The checkout's own times would not do: a file edited while a run was still
# compiling is older than the object that run made from its old content, and make would keep the stale program.
# The umbrella `test` runs its suites through its own parallel sub-make. OWW_CCACHE_CC, when set, is the CC that puts
# the volume oww-ccache's cache under every compile, one cache for every checkout's volume (each has its tree at /src).
LINUX_SCRIPT = r"""set -e
mkdir -p /tmp/in /src
tar -xf - -C /tmp/in
cd /tmp/in
find . -type f ! -name .oww-files -print0 | while IFS= read -r -d '' f; do
    cmp -s "$f" "/src/$f" || { mkdir -p "/src/${f%/*}"; cp "$f" "/src/$f"; }
done
find . -type f -perm -u+x -print0 | (cd /src && xargs -0 -r chmod 755)
find . -type f ! -perm -u+x ! -name .oww-files -print0 | (cd /src && xargs -0 -r chmod 644)
cd /src
find . -path ./build -prune -o -type f -print | sort > /tmp/have
sort /tmp/in/.oww-files > /tmp/want
comm -23 /tmp/have /tmp/want | xargs -r -d '\n' rm -f
if [ -n "${OWW_CCACHE_CC:-}" ]; then
    if command -v ccache >/dev/null; then set -- "CC=$OWW_CCACHE_CC" CCACHE= "$@"
    else echo "warning: the image has no ccache (built before tools/ci/apt-packages.txt named it); compiling without" \
        "the cache. docker rmi open-work-work-ci rebuilds it on the next run"; fi
fi
case " $* " in *" test "*) exec make "$@" ;; *) exec make -j"$(nproc)" "$@" ;; esac
"""

# The docs build where mkdocs is not installed: CI's docs job installs requirements-docs.txt the same way.
DOCS_IMAGE = "python:3.12-slim"
DOCS_SCRIPT = r"""set -e
mkdir -p /src && cd /src && tar -xf -
pip install -q --root-user-action=ignore --disable-pip-version-check -r requirements-docs.txt
exec mkdocs build --strict --site-dir /tmp/site
"""
DOCS_COMPLAINT = re.compile(r"^(WARNING|ERROR)\b|^Aborted|Traceback|Error:")


def docker(*args: str, **kwargs) -> subprocess.CompletedProcess:
    if not shutil.which("docker"):
        raise SystemExit("No docker on PATH: `linux` runs make in CI's Linux image and needs Docker")
    # An MSYS2 Python would rewrite /src and the script's paths into Windows paths on the way to docker.exe.
    env = {**os.environ, "MSYS_NO_PATHCONV": "1", "MSYS2_ARG_CONV_EXCL": "*"}
    return subprocess.run(["docker", *args], cwd=ROOT, env=env, **kwargs)


def run_linux(kind: str = "build", *more: str, reset: bool = False) -> tuple[bool, str]:
    """make in CI's Linux image (tools/ci/Dockerfile, Ubuntu 24.04 with CI's packages), for the suites that need
    Linux (`test-menu`, `test-wc3-engine`, the renderer suites) and CI's own debug build on a Windows or macOS
    machine. The sources are copied into a Docker volume that belongs to this checkout; nothing is written here."""
    volume = linux_volume()
    if reset:
        gone = docker("volume", "rm", "-f", volume, capture_output=True, text=True)
        return gone.returncode == 0, f"linux: volume {volume} removed" if gone.returncode == 0 else gone.stderr.strip()
    if docker("image", "inspect", LINUX_IMAGE, capture_output=True).returncode:
        if docker("info", capture_output=True).returncode:
            raise SystemExit("Docker is installed but not running: start it and run this again")
        print(f"building the image {LINUX_IMAGE} from tools/ci/Dockerfile (once, a few minutes)", file=sys.stderr)
        context = io.BytesIO()
        with tarfile.open(fileobj=context, mode="w") as tar:
            for name in ("tools/ci/Dockerfile", "tools/ci/apt-packages.txt"):
                tar.add(str(ROOT / name), arcname=name)
        built = docker("build", "-t", LINUX_IMAGE, "-f", "tools/ci/Dockerfile", "-", input=context.getvalue(),
                       capture_output=True)
        if built.returncode:
            return False, "docker build failed:\n" + built.stderr.decode(errors="replace")[-2000:]
    args = [*MAKE_TARGETS[kind], *more] if kind in MAKE_TARGETS else [kind, *more]
    started = time.time()
    cache = [] if os.environ.get("OWW_CCACHE", "1") == "0" else [
        "-v", "oww-ccache:/ccache", "-e", "CCACHE_DIR=/ccache", "-e", "CCACHE_BASEDIR=/src",
        "-e", "OWW_CCACHE_CC=" + ccache_make_args("python3", "ccache", "/src/tools/ccache_cc.py")[0].removeprefix("CC=")]
    code, out = in_container(LINUX_IMAGE, LINUX_SCRIPT, *args,
                             options=["-v", f"{volume}:/src", "--tmpfs", "/tmp/in", *cache],
                             pictures=any(arg in ("test", "test-site") for arg in args))
    log = keep_log("linux-" + re.sub(r"[^A-Za-z0-9_.=-]+", "_", "_".join(args)).strip("_")[:80], out)
    head = f"linux make {' '.join(args)}: {'ok' if code == 0 else f'exit {code}'} in {time.time() - started:.0f}s; " \
           f"log {display_path(log)} (the build tree is the Docker volume {volume})"
    return code == 0, "\n".join([head, *complaints_of(out.splitlines(), kind, code != 0)])


def in_container(image: str, script: str, *args: str, options: list[str], pictures: bool = True) -> tuple[int, str]:
    """Run `script` in a container of `image`, with the checkout's files as a tar stream on its standard input."""
    proc = subprocess.Popen(["docker", "run", "--rm", "-i", *options, image, "bash", "-c", script, "oww", *args],
                            cwd=ROOT, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            env={**os.environ, "MSYS_NO_PATHCONV": "1", "MSYS2_ARG_CONV_EXCL": "*"})
    reader = ThreadPoolExecutor(max_workers=1).submit(proc.stdout.read)  # read while writing, or both sides block
    try:
        source_tar(proc.stdin, pictures)
        proc.stdin.close()
    except (BrokenPipeError, OSError):
        pass  # the container stopped early; its output says why
    out = reader.result().decode("utf-8", errors="replace")
    return proc.wait(), out


def run_docs() -> tuple[bool, str]:
    """CI's docs job, `mkdocs build --strict`: a link to a page or a heading that is not there fails it, and so does
    a page's link that leaves docs/. mkdocs comes from PATH or, where it is not installed, from requirements-docs.txt
    in a Python container (the files as they are in the checkout, committed or not)."""
    started = time.time()
    if shutil.which("mkdocs"):
        proc = subprocess.run(["mkdocs", "build", "--strict", "--site-dir", str(ROOT / "build" / "site")], cwd=ROOT,
                              capture_output=True, text=True, encoding="utf-8", errors="replace")
        code, out, where = proc.returncode, proc.stdout + proc.stderr, "mkdocs"
    elif shutil.which("docker"):
        code, out = in_container(DOCS_IMAGE, DOCS_SCRIPT, options=["-v", "oww-pip-cache:/root/.cache/pip"])
        where = f"mkdocs in the Docker image {DOCS_IMAGE}"
    else:
        raise SystemExit("No mkdocs and no docker on PATH: `pip install -r requirements-docs.txt`, or install Docker")
    log = keep_log("docs", out)
    found = [line for line in out.splitlines() if DOCS_COMPLAINT.search(line)]
    head = f"{where} build --strict: {'ok' if code == 0 else f'exit {code}'} in {time.time() - started:.0f}s; log {display_path(log)}"
    return code == 0, "\n".join([head, *found[:MAX_COMPLAINTS]])


def doctor() -> tuple[bool, str]:
    """What an agent would otherwise find out with a dozen probes."""
    lines, ok = [f"checkout {ROOT}"], True
    main = main_checkout()
    if main:
        lines.append(f"main checkout {main} (this is a git worktree)")
    if os.name == "nt" and not shutil.which("make"):
        root = msys_root()
        ok = ok and bool(root)
        lines.append(f"make: through MSYS2 {msys_system()} in {root}" if root else
                     "make: MISSING. Install MSYS2 (docs/windows-build.md) or set MSYS2_ROOT")
    else:
        make = shutil.which("make")
        ok = ok and bool(make)
        lines.append(f"make: {make}" if make else "make: MISSING")
    lines.append(ccache_line())
    value, source = data_marker()
    if not value:
        lines.append("game data: none named. Shots and retail checks need $WC3DATA or .wc3data (tests do not)")
    else:
        found = (Path(os.path.expanduser(value)) / "War3.mpq").exists()
        lines.append(f"game data: {value} (from {source})" + ("" if found else ": NO War3.mpq THERE"))
    built = [name for name in ("openwarcraft3", ENGINE_TESTS, "test_commands", "maptool", "mpqtool")
             if (ROOT / "build" / "bin" / f"{name}{EXE}").exists()]
    lines.append("built: " + (", ".join(built) if built else "nothing yet (tools/oww.py build)"))
    if os.name == "nt" or sys.platform == "darwin":  # the suites that need Linux run in CI's image
        if not shutil.which("docker"):
            lines.append("linux suites: no Docker on PATH (tools/oww.py linux needs it)")
        elif docker("image", "inspect", LINUX_IMAGE, capture_output=True).returncode:
            lines.append(f"linux suites: Docker, the image {LINUX_IMAGE} is built on the first tools/oww.py linux run")
        else:
            lines.append(f"linux suites: tools/oww.py linux test-<suite> (Docker image {LINUX_IMAGE}, "
                         f"volume {linux_volume()})")
    import oww_retail
    lines.append(oww_retail.doctor_line())
    import oww_clean
    lines.extend(oww_clean.doctor_lines())
    lines.append(f"logs: {LOGS}; shots: {SHOTS}")
    return ok, "\n".join(lines)


def ccache_line(which=shutil.which, os_name: str = os.name, environ=os.environ) -> str:
    """doctor's line: whether builds go through ccache and where its cache lives."""
    if not ccache_setup(which, os_name, environ=environ)[0]:
        why = ("not installed" if not which("ccache") else "not used on Windows" if os_name == "nt"
               else "off (OWW_CCACHE=0)")
        return f"ccache: {why}; every worktree compiles from scratch"
    ccache = which("ccache")
    where = subprocess.run([ccache, "-k", "cache_dir"], capture_output=True, text=True).stdout.strip() or "?"
    return f"ccache: {ccache}, one cache for every worktree in {where} (OWW_CCACHE=0 builds without it)"


def start_args(start: str) -> list[str]:
    start = (start or "menu").strip()
    if start == "menu":
        return ["+menu_main"]
    if start.startswith("menu_"):
        return [f"+{start}"]
    if start.lower().startswith("editor:"):  # the map editor on a map (a copy: it saves in place, docs/editor.md)
        return ["-editor", start[len("editor:"):]]
    if start.lower().endswith((".w3m", ".w3x")):
        return ["+map", start]
    raise SystemExit(f"unknown start {start!r}: use menu, menu_<scene>, a Maps/... path or editor:<Maps/... path>")


def shot(start: str = "menu", roc: bool = False, frame: int = 0, size: str = "1920x1080",
         extra: list[str] | None = None, hidden: bool | None = None,
         home: str | None = None, binary: Path = BINARY, do: str = "") -> tuple[Path | None, str]:
    if not binary.exists():
        ok, text = run_make("build")
        if not ok:
            return None, text
    data = data_dir()
    is_map = start.lower().endswith((".w3m", ".w3x"))
    frame = frame or (900 if is_map else 360)
    hidden = True if hidden is None else hidden
    if size.lower() not in VIDEO_MODES:
        raise SystemExit(f"size {size} is not a video mode: {', '.join(VIDEO_MODES)}")
    out_dir = SHOTS / time.strftime("%Y%m%d-%H%M%S")
    out_dir.mkdir(parents=True, exist_ok=True)
    cmd = [str(binary), "-data", str(data), "-roc" if roc else "-tft",
           "+set", "vid_hidden", "1" if hidden else "0", "+set", "vid_native", "0", "+set", "vid_fullscreen", "0",
           "+set", "vid_mode", str(VIDEO_MODES.index(size.lower())),
           "+set", "com_maxfps", "60", "+set", "r_vsync", "0",  # 60 frames ≈ one second
           "+set", "cl_camera_edge_scroll", "0",
           *start_args(start), *(extra or [])]
    started = time.time()
    # --home: the game's user folder is <home>/warcraft-3 (maps in its Maps/), not the player's own.
    root = str(Path(home).resolve()) if home else ""
    env = {**tool_env(), **({"XDG_DATA_HOME": root, "APPDATA": root} if home else {})}
    env["PATH"] = os.pathsep.join([str(binary.parent.parent / "lib"), env["PATH"]])  # --base: its own DLLs
    if do:  # an input script (tools/oww_input.py) instead of one frame
        import oww_input
        return oww_input.shot(do, cmd, out_dir, env, f"{start} ({'RoC' if roc else 'TFT'})")
    cmd += ["+screenshot", str(frame), "+com_frame_limit", str(frame + 20)]
    proc = run_owned(cmd, timeout=600, cwd=out_dir, env=env)
    log = (proc.stdout + proc.stderr).splitlines()
    (out_dir / "log.txt").write_text("\n".join(log) + "\n")
    shots = sorted((out_dir / "screenshots").glob("shot*.jpg"))
    picture = shots[-1] if shots else None
    keep = [line for line in log if LOG_KEEP.search(line) and not NOISE.search(line)][:40]
    head = (f"{start} ({'RoC' if roc else 'TFT'}), frame {frame}: exit {proc.returncode} "
            f"in {time.time() - started:.0f}s; " + (f"picture {picture}" if picture else "no picture"))
    return picture, "\n".join([head, f"log {out_dir / 'log.txt'}", *keep])


def data_maps() -> list[list[str]]:
    data = data_dir()
    jobs = [[str(path)] for path in sorted((data / "Maps").rglob("*")) if path.suffix.lower() in (".w3m", ".w3x")]
    for archive in MAP_ARCHIVES:
        if not (data / archive).exists():
            continue
        listing = subprocess.run([str(MPQTOOL), "-mpq", str(data / archive), "cat", "(listfile)"],
                                 capture_output=True, text=True, env=tool_env()).stdout.splitlines()
        names = sorted({line.strip() for line in listing if line.strip().lower().endswith((".w3m", ".w3x"))})
        jobs += [[name, "-mpq", str(data / archive)] for name in names]
    return jobs


def roundtrip(maps: list[str] | None = None) -> tuple[bool, str]:
    if not MAPTOOL.exists() and not MAPTOOL.with_suffix(".exe").exists():
        ok, text = run_make("build")
        if not ok:
            return False, text
    jobs = [[m] for m in maps] if maps else data_maps()
    failed, lines = [], []
    for job in jobs:
        # UI\TriggerData.txt of the map's edition reads its war3map.wtg and war3map.wct as triggers
        tft = job[0].lower().endswith(".w3x")
        tables = [arg for name in ("War3.mpq", "War3x.mpq")[:2 if tft else 1] for arg in ("-data", str(data_dir() / name))]
        proc = subprocess.run([str(MAPTOOL), "-roundtrip", *job, *tables], capture_output=True, text=True,
                              encoding="utf-8", errors="replace", env=tool_env())
        lines += [line for line in proc.stdout.splitlines() if ": triggers " in line]
        if proc.returncode:
            failed.append((proc.stdout + proc.stderr).strip() or f"roundtrip {' '.join(job)}: exit {proc.returncode}")
    keep_log("roundtrip-triggers", "\n".join(lines) + "\n")
    total = {key: sum(int(n) for line in lines for n in re.findall(rf"(\d+) {key}", line))
             for key in ("variables", "triggers", "functions", "parameters")}
    held = sum(": triggers ok" in line for line in lines)
    head = (f"roundtrip: {len(jobs)} maps, {len(failed)} do not round-trip; triggers of {held} maps read and written "
            f"back byte for byte, {sum(': triggers none' in line for line in lines)} maps without: "
            + ", ".join(f"{n} {key}" for key, n in total.items()))
    return not failed, "\n".join([head, *failed])


def melee(maps: list[str] | None = None) -> tuple[bool, str]:
    if not MAPTOOL.exists() and not MAPTOOL.with_suffix(".exe").exists():
        ok, text = run_make("build")
        if not ok:
            return False, text
    tables = [arg for name in ("War3.mpq", "War3x.mpq") for arg in ("-data", str(data_dir() / name))]
    jobs = [[m] for m in maps] if maps else data_maps()
    failed, flagged = [], 0
    for job in jobs:
        proc = subprocess.run([str(MAPTOOL), "-melee", *job, *tables], capture_output=True, text=True,
                              encoding="utf-8", errors="replace", env=tool_env())
        flagged += ": flag melee" in proc.stdout
        if proc.returncode:
            failed.append((proc.stdout + proc.stderr).strip() or f"melee {' '.join(job)}: exit {proc.returncode}")
    head = f"melee: {len(jobs)} maps, {flagged} with the melee flag, {len(failed)} the rule does not predict"
    return not failed, "\n".join([head, *failed])


def jassgen(maps: list[str] | None = None) -> tuple[bool, str]:
    if not MAPTOOL.exists() and not MAPTOOL.with_suffix(".exe").exists():
        ok, text = run_make("build")
        if not ok:
            return False, text
    jobs = [[m] for m in maps] if maps else data_maps()
    lines = []
    for job in jobs:
        tft = job[0].lower().endswith(".w3x")
        names = ("War3.mpq", "War3Local.mpq", "War3x.mpq", "War3xLocal.mpq")[:4 if tft else 2]
        tables = [arg for name in names if (data_dir() / name).exists() for arg in ("-data", str(data_dir() / name))]
        proc = subprocess.run([str(MAPTOOL), "-jassgen", *job, *tables, "-v"], capture_output=True, text=True,
                              encoding="utf-8", errors="replace", env=tool_env())
        lines += proc.stdout.splitlines()
    keep_log("jassgen", "\n".join(lines) + "\n")
    trig = [line.split(": triggers:", 1)[1] for line in lines if ": triggers:" in line]
    pieces = ("variables", "InitGlobals", "custom script", "InitCustomTriggers", "RunInitializationTriggers")
    parts = [f"{key} {sum(f' {key} ok,' in t for t in trig)} of {sum(f' {key} none,' not in t for t in trig)}"
             for key in pieces]
    for key, label in (("custom text", "custom-text triggers"), ("GUI", "GUI triggers")):
        held = [re.search(key + r" (\d+) of (\d+)", t) for t in trig]
        parts.append(f"{label} {sum(int(m[1]) for m in held if m)} of {sum(int(m[2]) for m in held if m)}")
    head = (f"jassgen: {len(jobs)} maps, {sum('rewrite byte-identical' in line for line in lines)} rewritten byte for "
            f"byte, {sum('whole script byte-identical' in line for line in lines)} whole scripts byte for byte; "
            f"triggers of {len(trig)} maps, pieces in the map's script as generated: " + ", ".join(parts))
    return True, head


MISC_LINE = re.compile(r"misc .*: (war3map\w+\.txt) \d+ bytes, (\d+) keys, (\d+) of no field, (\d+) of no value")


def misc(maps: list[str] | None = None) -> tuple[bool, str]:
    if not MAPTOOL.exists() and not MAPTOOL.with_suffix(".exe").exists():
        ok, text = run_make("build")
        if not ok:
            return False, text
    tables = [arg for name in MAP_ARCHIVES if (data_dir() / name).exists() for arg in ("-data", str(data_dir() / name))]
    jobs = [[m] for m in maps] if maps else data_maps()
    failed, totals = [], {}
    for job in jobs:
        proc = subprocess.run([str(MAPTOOL), "-misc", *job, *tables], capture_output=True, text=True,
                              encoding="utf-8", errors="replace", env=tool_env())
        for found in MISC_LINE.finditer(proc.stdout):
            sums = totals.setdefault(found.group(1), [0, 0, 0, 0])
            for i, add in enumerate((1, *map(int, found.groups()[1:]))):
                sums[i] += add
        if proc.returncode:
            failed.append((proc.stdout + proc.stderr).strip() or f"misc {' '.join(job)}: exit {proc.returncode}")
    head = [f"misc: {len(jobs)} maps, {len(failed)} with a key the text edit loses or an unresolved reference"]
    head += [f"  {name}: {n} files, {keys} keys, {unknown} of no field, {invalid} outside their field's limits"
             for name, (n, keys, unknown, invalid) in sorted(totals.items())]
    return not failed, "\n".join([*head, *failed])


def main() -> int:
    add_tool_dirs()
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0], formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--examples", action="version", version=__doc__, help="show usage examples and workflow notes")
    sub = ap.add_subparsers(dest="cmd", required=True, metavar="COMMAND")
    sub.add_parser("doctor", help="what this machine has: toolchain, game data, what is built")
    release = sub.add_parser("release-check", help="verify full CI on an exact dev commit")
    release.add_argument("sha", help="full release candidate commit SHA")
    release.add_argument("--promote", metavar="X.Y.Z", help="also fast-forward main and push the annotated tag")
    cast = sub.add_parser("broadcast", help="mirror a chosen observer window to a browser or OBS")
    cast.add_argument("--delay", type=int, default=30, help="seconds behind live play (0 to 120)")
    cast.add_argument("--port", type=int, default=8791)
    cast.add_argument("--lan", help="also accept viewers on this machine's private LAN IPv4 address")
    p = sub.add_parser("parity", help="compare a Probe_Start script with a local retail reference")
    p.add_argument("probe", type=Path, help="probe name (e.g. handicap) or path to a JASS file")
    bench = sub.add_parser("tower-bench", help="measure tower damage, targeting and effects on a generated flat map")
    bench.add_argument("--misc", type=Path, help="override gameplay constants with this local war3mapMisc.txt")
    for parser in (p, bench):
        recording = parser.add_mutually_exclusive_group()
        recording.add_argument("--record", action="store_true", help="measure twice on retail before comparing")
        recording.add_argument("--ensure", action="store_true", help="measure twice only if the reference is absent")
    loop = sub.add_parser("loop", help="repeat build check, a test pattern and optional native probe replay")
    loop.add_argument("pattern", nargs="?", help="test glob. Omit all arguments to repeat the previous selection")
    loop.add_argument("probe", nargs="?", type=Path, help="optional probe name or file. Requires a recorded reference")
    loop.add_argument("--suite", choices=sorted(TEST_PROGRAMS), default="wc3-engine", metavar="SUITE",
                      help="test program (default wc3-engine)")
    loop.add_argument("--roc", action="store_true", help="run test with ROC data (test only, probes are TFT)")
    for parser in (p, bench, loop):
        parser.add_argument("--timeout", type=float, default=120.0,
                            help="seconds each retail run may take, and the native replay past its own 360")
    for parser in (p, loop):
        parser.add_argument("--stock", default="Maps/(4)LostTemple.w3m",
                            help="stock map relative to WC3DATA, or the full path of a map under build/")
        parser.add_argument("--import", dest="imports", action="append", default=[], metavar="PATH=FILE",
                            help="also write FILE into the probe map as PATH, e.g. war3mapMisc.txt=misc.txt; repeatable")
    q = sub.add_parser("queue", help="list or claim a group of related GitHub issues")
    action = q.add_mutually_exclusive_group()
    action.add_argument("--claim", choices="auto ui jass ai gameplay measure network tools other".split())
    action.add_argument("--release", action="store_true", help="return this worktree's group")
    sub.add_parser("data", add_help=False, help="read retail files as the engine loads them: cat, ls, find, grep, slk, "
                   "str, img (tools/oww.py data -h)")
    b = sub.add_parser("build", help="run make and print only the complaints")
    b.add_argument("what", nargs="*", default=["build"],
                   help=f"one of {', '.join(sorted(MAKE_TARGETS))}, or any make arguments (targets, VAR=VALUE)")
    x = sub.add_parser("linux", help="run make in CI's Linux image (Docker), with a build tree of its own")
    x.add_argument("what", nargs="*", default=["build"], help="make arguments, as for build; --reset drops the tree")
    sub.add_parser("docs", help="CI's strict docs build: every link names a page and a heading that exist")
    ds = sub.add_parser("design", help="the design system (docs/design/) against the code it describes")
    ds.add_argument("--write", action="store_true", help="first write what is made from it: CSS variables, settings table")
    t = sub.add_parser("test", help="build one suite and run it, or its tests matching a pattern")
    t.add_argument("suite", help="a suite of make test-<suite>: " + ", ".join(sorted(TEST_PROGRAMS)) + ", ...")
    t.add_argument("pattern", nargs="?", default="", help="tests to run, e.g. 'editor.*' (default: the whole suite)")
    t.add_argument("--roc", action="store_true", help="engine tests in Reign of Chaos data instead of TFT")
    t.add_argument("--asan", action="store_true",
                   help="AddressSanitizer and UndefinedBehaviorSanitizer build in build/asan/; findings fail")
    import oww_trace
    oww_trace.add_arguments(sub.add_parser("trace", help="print values at source lines under gdb, no code edit"))
    s = sub.add_parser("shot", help="headless capture of a menu scene or map")
    s.add_argument("start", nargs="?", default="menu")
    s.add_argument("--roc", action="store_true", help="Reign of Chaos instead of The Frozen Throne")
    s.add_argument("--frame", type=int, default=0, help="frame to capture at 60 per second (menu 360, map 900)")
    s.add_argument("--size", default="1920x1080", help="window size, one of common/video_modes.h")
    s.add_argument("--visible", dest="hidden", action="store_false", default=None, help="show the window")
    s.add_argument("--home", help="scratch user folder: the game reads and writes HOME/warcraft-3, not yours")
    s.add_argument("--do", default="", help="input script instead of one frame: \"wait 2; click 640 400; shot a\" "
                                            "(tools/oww_input.py, docs/running-the-game.md#input-scripts)")
    s.add_argument("--do-file", default="", help="the input script from a file")
    s.add_argument("--base", nargs="?", const="", metavar="REF",
                   help="also shoot with REF's build (default: merge-base with origin/dev) in build/baseline/")
    cmp = sub.add_parser("compare", help="labelled panels, A vs B and both vs an optional reference")
    cmp.add_argument("pictures", nargs="+", help="A B [C]")
    cmp.add_argument("--labels", default="", help="comma-separated (default Before,After,Retail 1.29.2)")
    cmp.add_argument("--crop", default="", help="x,y,w,h in A's pixels, cut from every picture")
    cmp.add_argument("--zoom", type=int, default=1, help="enlarge the crop N times without smoothing")
    cmp.add_argument("--width", type=int, default=1280, help="largest width of the result")
    cmp.add_argument("--threshold", type=int, default=16, help="channel difference that counts as changed")
    cmp.add_argument("-o", "--out", default="", help="the JPEG to write (default build/shots/compare/)")
    med = sub.add_parser("media", help="pictures onto the pr-media branch; print pinned URLs and the PR table")
    med.add_argument("pr", type=int, help="pull request number")
    med.add_argument("files", nargs="+", help="pictures in table order (Before, After, Retail, ...)")
    med.add_argument("--labels", default="", help="the table's columns, comma-separated")
    med.add_argument("--as", default="", help="names in pr-N/, comma-separated (default: the files' own)")
    med.add_argument("--prefix", default="", help="TOPIC- in front of every default name")
    med.add_argument("--remote", default="origin")
    med.add_argument("--repo", default="", help="OWNER/NAME for the URLs (default: from the remote's URL)")
    cl = sub.add_parser("clean", help="what finished agent sessions left (worktrees, temp files), removed with --yes")
    cl.add_argument("--yes", action="store_true", help="remove what it lists (default: only list it)")
    cl.add_argument("--no-fetch", action="store_true", help="test ancestry against origin's refs as they are")
    cl.add_argument("--no-gh", action="store_true", help="ancestry only; do not ask gh which pull requests merged")
    k = sub.add_parser("tick", help="server tick per tick on one map (mean/p95/p99 by part) against a budget")
    k.add_argument("map", help="Maps/... path of a map in the data or user folder")
    k.add_argument("--ticks", type=int, default=3000, help="ticks measured after the warm-up (10 per game second)")
    k.add_argument("--warmup", type=int, default=300, help="ticks left out first")
    k.add_argument("--budget-ms", type=float, default=20.0, help="exit 1 when a run's p99 tick is over this")
    k.add_argument("--runs", type=int, default=1, help="repeat the run and print the spread")
    k.add_argument("--roc", action="store_true", help="Reign of Chaos instead of The Frozen Throne")
    k.add_argument("--debug", action="store_true", help="the debug build instead of build/release")
    k.add_argument("--home", help="scratch user folder: the game reads and writes HOME/warcraft-3, not yours")
    k.add_argument("--profile", action="store_true", help="also sample the tick's CPU by function (Linux, no perf)")
    k.add_argument("--hash", action="store_true", help="play at least two runs and name the first frame and edicts "
                                                       "where their per-tick state hashes differ")
    k.add_argument("--under", help="--profile: only stacks through one of these functions, comma-separated "
                                   "(default: the server tick's; '' for every thread)")
    k.add_argument("--top", type=int, default=20, help="--profile: functions printed of each ranking")
    k.add_argument("--profile-us", type=int, default=2000, help="--profile: microseconds of CPU between samples")
    a = sub.add_parser("match", help="two computers against each other without a window, and how often each wins")
    a.add_argument("map", help="melee map relative to WC3DATA, or the full path of one")
    for name in "ab":
        a.add_argument(name, metavar=name.upper(), help="RACE[:LEVEL], e.g. undead:normal; insane without a level")
    a.add_argument("--games", type=int, default=4, help="games to play, the sides in swapped slots every other one")
    a.add_argument("--minutes", type=float, default=60.0, help="game time after which a game is undecided")
    a.add_argument("--jobs", type=int, default=0, help="games at once (default: half the processors)")
    a.add_argument("--seed", type=int, help="the first game's seed, one more for each after it (default: the clock)")
    a.add_argument("--import", dest="imports", action="append", default=[], metavar="PATH=FILE",
                   help="write FILE into the map as PATH, e.g. Scripts/human.ai=mine.ai; repeatable")
    a.add_argument("--name", default="", help="folder in build/match/ (default: from the map and the sides)")
    a.add_argument("--timeout", type=float, default=3600.0, help="wall seconds one game may take")
    a.add_argument("--debug", action="store_true", help="the debug build instead of build/release")
    r = sub.add_parser("roundtrip", help="read and write maps through the map-file codecs")
    r.add_argument("maps", nargs="*", help="map files; default every map of the data folder")
    m = sub.add_parser("melee", help="World Editor's melee rule against the maps' melee flag")
    m.add_argument("maps", nargs="*", help="map files; default every map of the data folder")
    j = sub.add_parser("jassgen", help="the generated script parts against the maps' own scripts")
    j.add_argument("maps", nargs="*", help="map files; default every map of the data folder")
    c = sub.add_parser("misc", help="the maps' war3mapMisc.txt and war3mapSkin.txt against World Editor's metadata")
    c.add_argument("maps", nargs="*", help="map files; default every map of the data folder")
    e = sub.add_parser("editor", help="drive the live map editor over its AI bridge (docs/editor/ai-bridge.md)")
    e.add_argument("--bridge", help="bridge directory (default: user warcraft-3/editor-bridge)")
    e.add_argument("--launch", action="store_true", help="launch the map editor first if not already running")
    e.add_argument("--map", default="", help="map path to open when using --launch")
    e.add_argument("--roc", action="store_true", help="Reign of Chaos instead of TFT when using --launch")
    e.add_argument("--hidden", action="store_true", help="hidden window when using --launch")
    e.add_argument("--home", help="scratch user folder")
    e.add_argument("--shot", action="store_true", help="capture a live viewport screenshot after the commands")
    e.add_argument("--timeout", type=float, default=15.0, help="seconds to wait for the bridge response")
    e.add_argument("--no-batch", action="store_true",
                   help="each edit its own undo step instead of the whole request one (ed_begin/ed_end)")
    e.add_argument("--intent", default="",
                   help="what the request does, naming its undo step and Agent panel card (docs/editor/agent-panel.md)")
    e.add_argument("commands", nargs="*", help="editor commands (e.g. 'ed_info' 'ed_list units')")
    w = sub.add_parser("retail", help="retail 1.29.2 under Wine on an Xvfb of its own (docs/retail-measurement.md)")
    w.add_argument("map", nargs="?", help="map to load with -loadfile; extra game arguments follow --")
    w.add_argument("--result", default="", help="PreloadGenEnd file to wait for; copied to build/retail/NAME")
    w.add_argument("--out", default="", help="where to copy the result instead")
    w.add_argument("--do", default="", help="input script, the same verbs as shot --do; implies --fullscreen")
    w.add_argument("--do-file", default="", help="the input script from a file")
    w.add_argument("--driver", default="",
                   help="shell command run beside the game with DISPLAY and WINEPREFIX set (clicks, screenshots); "
                        "the run ends when it does")
    w.add_argument("--clicks", default="",
                   help="PreloadGenEnd file whose CLICK lines the run clicks (tools/oww_clicks.py; use --fullscreen)")
    w.add_argument("--timeout", type=float, default=120.0, help="seconds before the run is stopped")
    w.add_argument("--prefix", default="", help="Wine prefix (default build/retail/wine, one run at a time)")
    w.add_argument("--size", default="1024x768", help="the Xvfb screen")
    w.add_argument("--fullscreen", action="store_true", help="without -window: clicks land 1:1 on the screen")
    w.add_argument("--cleanup", action="store_true", help="only stop what ended retail runs left behind")
    w.add_argument("--menu", action="store_true",
                   help="start at the main menu, MAP in Maps/Download, for what a lobby sets (use --do or --driver)")
    w.add_argument("--lan", action="store_true",
                   help="a second instance, the guest, on a LAN with the host: both at the main menu with MAP in "
                        "Maps/Download; the driver gets OWW_RETAIL_GUEST_DISPLAY and OWW_RETAIL_GUEST_PREFIX")
    w.add_argument("--guest-prefix", default="", help="the guest's Wine prefix (default: the host's with -guest)")
    w.add_argument("--video", default="", help="record the (host's) screen to this file with ffmpeg; .mkv survives a kill")
    w.add_argument("--video-crop", default="", help="record only WxH+X+Y of the screen")
    w.add_argument("--video-fps", type=int, default=30, help="frames a second of --video")
    w.add_argument("--audio", default="",
                   help="record the (host's) game sound to this WAV file from a PipeWire sink of the run's own")
    argv = sys.argv[1:]
    if argv[:1] == ["data"]:  # its own parser: tools/oww_data.py
        import oww_data
        return oww_data.main(argv[1:])
    if argv[:1] in (["build"], ["linux"]) and not {"-h", "--help"} & set(argv):  # make's flags (-n, -k, -B) pass through
        more = [arg for arg in argv[1:] if arg != "--reset"] or ["build"]
        ok, text = run_make(*more) if argv[0] == "build" else run_linux(*more, reset="--reset" in argv)
        print(text)
        return 0 if ok else 1
    extra = argv[argv.index("--") + 1:] if "--" in argv else []
    args = ap.parse_args(argv[:argv.index("--")] if "--" in argv else argv)
    if args.cmd == "release-check":
        import oww_release
        if args.promote is None:
            oww_release.verify(args.sha)
        else:
            oww_release.promote(args.sha, args.promote)
        return 0
    if args.cmd == "broadcast":
        import oww_broadcast
        try:
            return oww_broadcast.run(args)
        except (ValueError, OSError) as exc:
            ap.error(str(exc))
    if args.cmd in ("doctor", "build", "test", "docs"):
        ok, text = (doctor() if args.cmd == "doctor" else run_make(*args.what) if args.cmd == "build"
                    else run_docs() if args.cmd == "docs" else run_test(args.suite, args.pattern, args.roc, args.asan))
        print(text)
        return 0 if ok else 1
    if args.cmd == "design":
        import design_system
        ok, text = design_system.run(args.write)
        log = keep_log("design", text)
        print("\n".join([*text.split("\n")[:MAX_COMPLAINTS], f"log {display_path(log)}"]))
        return 0 if ok else 1
    if args.cmd == "trace":
        ok, text = oww_trace.run(args, extra)
        print(text)
        return 0 if ok else 1
    if args.cmd == "tick":
        import oww_tick
        ok, text = oww_tick.run(args.map, args.ticks, args.warmup, args.budget_ms, args.runs, args.roc, args.debug,
                                args.home, extra, {"under": args.under, "top": args.top, "us": args.profile_us}
                                if args.profile else None, args.hash)
        print(text)
        return 0 if ok else 1
    if args.cmd == "match":
        import oww_match
        try:
            return oww_match.run(args)
        except (OSError, ValueError) as error:
            print(f"match: {error}", file=sys.stderr)
            return 2
    if args.cmd in ("roundtrip", "melee", "jassgen", "misc"):
        ok, text = {"roundtrip": roundtrip, "melee": melee, "jassgen": jassgen, "misc": misc}[args.cmd](args.maps)
        print(text)
        return 0 if ok else 1
    if args.cmd in ("parity", "loop", "queue", "tower-bench"):
        import sqlite3
        try:
            if args.cmd == "tower-bench":
                import oww_tower_bench
                return oww_tower_bench.run(args)
            if args.cmd != "queue":
                import oww_parity
                if args.cmd == "loop":
                    return oww_parity.loop(loop, args, argv[1:])
                return oww_parity.run(args, ensure=args.ensure)
            import oww_queue
            return oww_queue.run(args)
        except (OSError, ValueError, sqlite3.Error, subprocess.TimeoutExpired) as error:
            print(f"{args.cmd}: {error}", file=sys.stderr)
            return 2
    if args.cmd == "retail":
        import oww_retail
        if not args.cleanup and not args.map and not args.lan and not args.menu:
            ap.error("retail needs a MAP, --menu, --lan or --cleanup")
        import oww_input
        ok, text = oww_retail.cleanup_text() if args.cleanup else oww_retail.run(
            args.map or "", args.result, args.timeout, args.prefix, args.size, args.fullscreen, args.driver, extra,
            args.out, args.clicks, args.lan, args.guest_prefix,
            oww_retail.Capture(args.video, args.video_crop, args.video_fps, args.audio),
            oww_input.read_script(args.do, args.do_file), args.menu)
        print(text)
        return 0 if ok else 1
    if args.cmd == "editor":
        import oww_editor
        bdir = Path(args.bridge) if args.bridge else None
        home = Path(args.home) if args.home else None
        if args.launch:
            ok, msg, _ = oww_editor.launch(args.map, args.roc, args.hidden, bdir, home, timeout=args.timeout)
            print(msg)
            if not ok:
                return 1
        if not args.commands and not args.shot:
            sess = oww_editor.find_session(bdir or oww_editor.default_bridge_dir(home))
            print(f"live: {sess}" if sess else "no live editor session")
            return 0 if sess else 1
        ok, text, _ = oww_editor.run_commands(args.commands, bdir, capture=args.shot, home=home, timeout=args.timeout,
                                              batch=not args.no_batch, intent=args.intent)
        print(text)
        return 0 if ok else 1
    if args.cmd == "compare":
        import oww_compare
        return oww_compare.run(args)
    if args.cmd == "media":
        import oww_media
        return oww_media.run(args)
    if args.cmd == "clean":
        import oww_clean
        return oww_clean.run(args)
    if args.base is not None:
        import oww_compare
        return oww_compare.shot_with_base(args, extra)
    import oww_input
    picture, text = shot(args.start, args.roc, args.frame, args.size, extra, args.hidden, args.home,
                         do=oww_input.read_script(args.do, args.do_file))
    print(text)
    return 0 if picture else 1


if __name__ == "__main__":
    stop_on_signals()
    try:
        sys.exit(main())
    except (KeyboardInterrupt, Stopped) as stop:  # the children were stopped on the way here (run_owned)
        print(f"stopped by {'Ctrl-C' if isinstance(stop, KeyboardInterrupt) else signal.Signals(stop.args[0]).name}")
        sys.exit(130 if isinstance(stop, KeyboardInterrupt) else 128 + stop.args[0])

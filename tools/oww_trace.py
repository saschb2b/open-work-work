"""tools/oww.py trace: print values at source lines of a test or a game run, without editing or rebuilding code.

  tools/oww.py trace SUITE [PATTERN] --at LOC [FORMAT] [EXPR ...] [--at ...] [--max N] [--roc]
  tools/oww.py trace SUITE [PATTERN] --break LOC          backtrace, arguments and locals at LOC's first hit
  tools/oww.py trace SUITE [PATTERN] --watch EXPR [--watch-from LOC]   each change of EXPR, with where it changed
  tools/oww.py trace game [START] --at ... [--frames N] [-- extra engine args]   a bounded hidden game run

It runs the program `tools/oww.py test SUITE PATTERN` runs (the same suites, programs and arguments; `game` is the
game itself, started as `shot` starts it) under gdb in batch mode against the debug build (-O0 -g), so a trace costs
one run instead of the edit, rebuild, run and edit-again of a temporary fprintf.

LOC is anything gdb's `break` takes: `games/warcraft-3/game/session/g_save.c:120`, `g_save.c:120`, a function name, and
`LOC if COND` for a condition. With a FORMAT (it holds a `%`), each hit prints `printf FORMAT, EXPR...`; without one
each EXPR prints as `EXPR=value`, whatever its type (structs too). A LOC alone prints that it was hit. Each
location stops printing after --max hits (gdb disables it, so the rest of the run is not slowed). A line's probe
runs before that line does. --bt adds a short backtrace to each --at and --watch hit. A watch is set when
--watch-from LOC is first reached (default `main`), on the address EXPR has there, so a local stays watched after
its block; it is a hardware watchpoint where the CPU has one.

The answer is the hits, the test summary or the exit code, and a crash's backtrace; gdb's whole output is in
build/logs/trace-SUITE.log. gdb is required (Linux, MSYS2's gdb on Windows); lldb (macOS) is not supported.
"""

from __future__ import annotations

import argparse
import re
import shutil
import subprocess
import tempfile
import time
from dataclasses import dataclass, field
from pathlib import Path

import oww

DEFAULT_MAX = 10
BT_FRAMES = 8  # --bt on each --at hit
BREAK_FRAMES = 30  # --break's backtrace
CRASH_FRAMES = 25
BEGIN = re.compile(r"^OWWTRACE-BEGIN (at|break|watch|crash) ?(\d*)$")
EXIT = re.compile(r"^OWWTRACE-EXIT (.*)$")
INFO_LINE = re.compile(r'^Line (\d+) of "([^"]+)"')
# gdb's errors in the probes' own commands; a pending location (its library not loaded yet) is not one of them.
GDB_COMPLAINT = re.compile(r"^(No symbol |Cannot access memory|There is no member|Attempt to |A syntax error|"
                           r"Could not insert|Hardware watchpoint .*: Could not insert|warning: Error disabling)")
UNKNOWN_LOC = re.compile(r'^(?:No source file named (.+)\.|Function "(.+)" not defined\.)$')
# Signals the engine or its libraries take in normal running; any other signal stops the run as a crash.
PASS_SIGNALS = ("SIGPIPE", "SIGUSR1", "SIGUSR2", "SIGALRM", "SIGCHLD", "SIGWINCH")


@dataclass
class Probe:
    """One --at: a location, an optional printf format, and the expressions to print."""
    loc: str
    fmt: str = ""
    exprs: list[str] = field(default_factory=list)


@dataclass
class Plan:
    probes: list[Probe] = field(default_factory=list)
    breaks: list[str] = field(default_factory=list)
    watches: list[str] = field(default_factory=list)
    watch_from: str = "main"
    max_hits: int = DEFAULT_MAX
    bt: bool = False


@dataclass
class Result:
    hits: list[tuple[str, int, str]] = field(default_factory=list)  # (kind, index, text)
    unknown: set[str] = field(default_factory=set)  # files and functions gdb did not know when the probe was set
    exit: str = ""  # the inferior's exit code; empty when it did not exit (a crash, a timeout)
    crash: str = ""
    complaints: list[str] = field(default_factory=list)


def c_string(text: str) -> str:
    """text as a gdb (C) string literal's inside."""
    return text.replace("\\", "\\\\").replace('"', '\\"')


def plan_of(args: argparse.Namespace) -> Plan:
    probes = []
    for at in args.at or []:
        loc, rest = at[0], at[1:]
        fmt = rest.pop(0) if rest and "%" in rest[0] else ""
        probes.append(Probe(loc, fmt, rest))
    plan = Plan(probes, list(args.break_ or []), list(args.watch or []), args.watch_from or "main",
                max(1, args.max), args.bt)
    if not (plan.probes or plan.breaks or plan.watches):
        raise SystemExit("trace needs at least one --at, --break or --watch")
    return plan


def _counted(var: str, bp: str, max_hits: int) -> list[str]:
    """The tail of a breakpoint's commands: count the hit, disable the breakpoint after max_hits, run on."""
    return [f"if {var} >= {max_hits}", f"disable {bp}", "end", "continue", "end"]


def probe_commands(index: int, probe: Probe, plan: Plan) -> list[str]:
    n, bp = f"$oww_n{index}", f"$oww_b{index}"
    out = [f"set {n} = 0", f"break {probe.loc}", f"set {bp} = $bpnum", f"commands {bp}", "silent",
           f"set {n} = {n} + 1", f"echo \\nOWWTRACE-BEGIN at {index}\\n"]
    if probe.fmt:
        out.append(f'printf "{c_string(probe.fmt)}"' + "".join(f", {e}" for e in probe.exprs))
    for i, expr in enumerate(probe.exprs if not probe.fmt else []):
        label = c_string(("" if i == 0 else " ") + expr + "=").replace("%", "%%")
        out += [f'printf "{label}"', f"output {expr}"]
    out.append("echo \\n")
    if plan.bt:
        out.append(f"bt {BT_FRAMES}")
    out.append("echo OWWTRACE-END\\n")
    return out + _counted(n, bp, plan.max_hits)


def break_commands(index: int, loc: str) -> list[str]:
    return [f"tbreak {loc}", "commands", "silent", f"echo \\nOWWTRACE-BEGIN break {index}\\n", f"bt {BREAK_FRAMES}",
            "echo args:\\n", "info args", "echo locals:\\n", "info locals", "echo OWWTRACE-END\\n", "continue", "end"]


def watch_commands(index: int, expr: str, max_hits: int, bt: bool = False) -> list[str]:
    p, v, n, bp = f"$oww_w{index}p", f"$oww_w{index}v", f"$oww_wn{index}", f"$oww_wb{index}"
    out = [f"set {p} = &({expr})", f"set {v} = *{p}", f"watch -l *{p}", f"set {bp} = $bpnum", f"set {n} = 0",
           f"commands {bp}", "silent", f"set {n} = {n} + 1", f"echo \\nOWWTRACE-BEGIN watch {index}\\n",
           f"output {v}", 'printf " -> "', f"output *{p}", "echo \\n", "info line *$pc",
           *([f"bt {BT_FRAMES}"] if bt else []), "echo OWWTRACE-END\\n", f"set {v} = *{p}"]
    return out + _counted(n, bp, max_hits)


def gdb_script(plan: Plan) -> str:
    """The gdb command file: settings, the probes, the run, then the exit code or a crash's backtrace."""
    lines = ["set pagination off", "set confirm off", "set width 0", "set height 0", "set breakpoint pending on",
             "set print thread-events off", "set print inferior-events off",
             *(f"handle {sig} nostop noprint pass" for sig in PASS_SIGNALS)]
    for i, probe in enumerate(plan.probes):
        lines += probe_commands(i, probe, plan)
    for i, loc in enumerate(plan.breaks):
        lines += break_commands(i, loc)
    if plan.watches:
        # Watches are set where --watch-from is first reached: the libraries are loaded and a local is in scope.
        lines += [f"tbreak {plan.watch_from}", "run", "if $_isvoid($_exitcode)"]
        for i, expr in enumerate(plan.watches):
            lines += watch_commands(i, expr, plan.max_hits, plan.bt)
        lines += ["continue", "else", f'echo \\nOWWTRACE-NEVER {c_string(plan.watch_from)}\\n', "end"]
    else:
        lines.append("run")
    lines += ["if $_isvoid($_exitcode)", "echo \\nOWWTRACE-BEGIN crash\\n", f"bt {CRASH_FRAMES}",
              "echo OWWTRACE-END\\n", "else", 'printf "\\nOWWTRACE-EXIT %d\\n", $_exitcode', "end"]
    return "\n".join(lines) + "\n"


def parse(text: str) -> Result:
    """The hits, the exit code and a crash out of gdb's output; the program's own lines stay in the log."""
    result, block, current = Result(), [], None
    for line in text.splitlines():
        if current is not None:
            if line == "OWWTRACE-END":
                kind, index = current
                body = "\n".join(block).strip("\n")
                if kind == "crash":
                    result.crash = body
                else:
                    result.hits.append((kind, index, body))
                current, block = None, []
            else:
                block.append(line)
            continue
        begin, done = BEGIN.match(line), EXIT.match(line)
        if begin:
            current = (begin.group(1), int(begin.group(2) or 0))
        elif done:
            result.exit = done.group(1).strip()
        elif line.startswith("OWWTRACE-NEVER "):
            result.complaints.append(f"--watch-from {line[len('OWWTRACE-NEVER '):]} was never reached: no watch set")
        elif UNKNOWN_LOC.match(line):
            found = UNKNOWN_LOC.match(line)
            result.unknown.add(found.group(1) or found.group(2))
        elif GDB_COMPLAINT.match(line):
            result.complaints.append(line)
    if current is not None:  # the run was stopped (the timeout) inside a hit
        result.complaints.append(f"gdb stopped inside a {current[0]} hit")
    result.complaints = list(dict.fromkeys(result.complaints))
    return result


def source_line(loc: str) -> str:
    """`file:line` as the line's text, so a trace that hits nothing shows which line it asked for."""
    found = re.match(r"^([^\s:]+\.[ch]):(\d+)(\s|$)", loc)
    if not found:
        return ""
    path = Path(found.group(1))
    path = path if path.is_absolute() else oww.ROOT / path
    if not path.is_file():
        return ""
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    number = int(found.group(2))
    return lines[number - 1].strip() if 0 < number <= len(lines) else "(past the end of the file)"


def check_locations(plan: Plan) -> None:
    """A path that names a folder and does not exist is a typo: say so before a build and a run."""
    for loc in [p.loc for p in plan.probes] + plan.breaks + ([plan.watch_from] if plan.watches else []):
        found = re.match(r"^([^\s:]+/[^\s:]+):\d+", loc)
        if found and not (oww.ROOT / found.group(1)).is_file() and not Path(found.group(1)).is_file():
            raise SystemExit(f"{found.group(1)}: no such file (a path is relative to the repository root)")


def never_hit(loc: str, result: Result) -> str:
    """Why a location printed nothing: no code there, or the line did not run."""
    text = source_line(loc)
    where = re.split(r"[:\s]", loc, maxsplit=1)[0]
    unknown = where in result.unknown
    why = " (gdb did not find it at the start: a wrong name, or a library that never loaded)" if unknown else ""
    return f"{loc}: never hit{why}" + (f"; the line reads: {text}" if text else "")


def report(plan: Plan, result: Result) -> list[str]:
    out: list[str] = []
    counts: dict[tuple[str, int], int] = {}
    for kind, index, body in result.hits:
        counts[(kind, index)] = counts.get((kind, index), 0) + 1
        n = counts[(kind, index)]
        if kind == "at":
            out.append(f"{plan.probes[index].loc} #{n}: " + (body or "hit"))
        elif kind == "break":
            out += [f"{plan.breaks[index]}: first hit", *body.splitlines()]
        else:
            value, where, *trace = body.splitlines() + [""]
            line = INFO_LINE.match(where)
            out += [f"{plan.watches[index]} #{n}: {value}" + (f" at {line.group(2)}:{line.group(1)}" if line else ""),
                    *[t for t in trace if t]]
    for index, probe in enumerate(plan.probes):
        hits = counts.get(("at", index), 0)
        if hits >= plan.max_hits:
            out.append(f"{probe.loc}: stopped printing after {hits} hits (--max {plan.max_hits})")
        elif not hits:
            out.append(never_hit(probe.loc, result))
    for index, loc in enumerate(plan.breaks):
        if not counts.get(("break", index)):
            out.append(never_hit(loc, result))
    for index, expr in enumerate(plan.watches):
        if not counts.get(("watch", index)):
            out.append(f"{expr}: never changed")
    if result.crash:
        out += ["crash:", *result.crash.splitlines()]
    return out + result.complaints


def find_gdb() -> str:
    gdb = shutil.which("gdb")
    if gdb:
        return gdb
    hint = ("macOS: lldb is not supported; install gdb (brew install gdb, Intel Macs only) or trace on Linux"
            if shutil.which("lldb") else
            "install it: apt install gdb (Linux), pacman -S mingw-w64-x86_64-gdb (MSYS2)")
    raise SystemExit(f"trace needs gdb, which is not on PATH; {hint}")


def program(suite: str, pattern: str, roc: bool, frames: int, extra: list[str]) -> tuple[list[str], list[str], Path]:
    """(make arguments, the command, its folder): what `test SUITE PATTERN` runs, or a bounded hidden game run."""
    if suite == "game":
        start = pattern or "menu"
        is_map = start.lower().endswith((".w3m", ".w3x"))
        frames = frames or (900 if is_map else 360)
        cmd = [str(oww.BINARY), "-data", str(oww.data_dir()), "-roc" if roc else "-tft",
               "+set", "vid_hidden", "1", "+set", "vid_native", "0", "+set", "vid_fullscreen", "0",
               "+set", "com_maxfps", "60", "+set", "r_vsync", "0", "+set", "cl_camera_edge_scroll", "0",
               *oww.start_args(start), *extra, "+com_frame_limit", str(frames)]
        return ["build"], cmd, oww.ROOT
    suite = suite.removeprefix("test-")
    name = oww.TEST_PROGRAMS.get(suite)
    if not name:
        raise SystemExit(f"trace runs one test program or the game: game, {', '.join(sorted(oww.TEST_PROGRAMS))}")
    binary = f"build/bin/{name}{oww.EXE}"
    cmd = [str(oww.ROOT / binary), pattern or "*"]
    if name == oww.ENGINE_TESTS:
        cmd = [str(oww.ROOT / binary), "-data", "build/tests", *([] if roc else ["-tft"]), "+dedicated", "1",
               "+test", pattern or "*"]
    # test-assets packs build/tests/tests.mpq, the fixture archive most suites read; it is quick when current.
    return [binary, "test-assets"], cmd, oww.ROOT


def run_gdb(gdb: str, plan: Plan, cmd: list[str], cwd: Path, timeout: float) -> tuple[str, bool]:
    """gdb's whole output and whether the wall-clock limit stopped it (gdb and the program are stopped then)."""
    with tempfile.TemporaryDirectory() as tmp:
        script = Path(tmp) / "trace.gdb"
        script.write_text(gdb_script(plan), encoding="utf-8", newline="\n")
        # -nx: not the user's .gdbinit; -iex: an older gdb without debuginfod complains and goes on.
        full = [gdb, "-nx", "-batch", "-iex", "set debuginfod enabled off", "-x", str(script), "--args", *cmd]
        try:
            proc = oww.run_owned(full, timeout=timeout, cwd=cwd, env=oww.tool_env(), stdin=subprocess.DEVNULL)
        except subprocess.TimeoutExpired as stopped:
            out = stopped.stdout or b""
            return (out.decode("utf-8", "replace") if isinstance(out, bytes) else out), True
    return proc.stdout + proc.stderr, False


def run(args: argparse.Namespace, extra: list[str] | None = None) -> tuple[bool, str]:
    plan = plan_of(args)
    check_locations(plan)
    gdb = find_gdb()
    make_args, cmd, cwd = program(args.suite, args.pattern, args.roc, args.frames, extra or [])
    ok, text = oww.run_make(*make_args)  # always: a stale binary's lines do not match the source
    if not ok:
        return False, text
    started = time.time()
    out, timed_out = run_gdb(gdb, plan, cmd, cwd, args.timeout)
    name = args.suite.removeprefix("test-")
    log = oww.keep_log(f"trace-{name}", out)
    result = parse(out)
    lines = out.splitlines()
    summary = [line for line in oww.complaints_of(lines) if oww.TEST_SUMMARY.search(line) or "FAIL" in line]
    state = ("stopped after the --timeout" if timed_out else f"exit {result.exit}" if result.exit
             else "crashed" if result.crash else "no exit code")
    what = f"{name} {args.pattern!r}" if args.pattern else name
    hits = len(result.hits)
    head = f"trace {what}: {hits} hit{'' if hits == 1 else 's'}, {state} in {time.time() - started:.0f}s; log {log}"
    ran = args.suite == "game" or any(oww.TEST_SUMMARY.search(line) for line in lines)
    if not ran:
        summary.append("no test summary line: the program stopped early")
    elif any(" in 0 test(s)" in line for line in lines):  # a typo in the pattern must not read as a pass
        ran, summary = False, [f"no test matches {args.pattern!r} (suite.test, with * wildcards)"]
    passed = result.exit == "0" and not result.crash and not timed_out and ran
    return passed, "\n".join([head, *report(plan, result), *summary[:20]])


def add_arguments(p: argparse.ArgumentParser) -> None:
    p.add_argument("suite", help="a test suite of `test` (" + ", ".join(sorted(oww.TEST_PROGRAMS)) + ") or game")
    p.add_argument("pattern", nargs="?", default="",
                   help="tests to run, e.g. 'wc3_save.*' (default all); for game the start: menu, menu_<scene>, a map")
    p.add_argument("--at", nargs="+", action="append", metavar="LOC [FORMAT] EXPR",
                   help="print at each hit of LOC (file:line, a function, `LOC if COND`): printf FORMAT, EXPR... or "
                        "EXPR=value for each EXPR; repeatable")
    p.add_argument("--break", dest="break_", action="append", metavar="LOC",
                   help="backtrace, arguments and locals at LOC's first hit; repeatable")
    p.add_argument("--bt", action="store_true", help=f"a {BT_FRAMES}-frame backtrace with each --at and --watch hit")
    p.add_argument("--watch", action="append", metavar="EXPR", help="print each change of EXPR and where; repeatable")
    p.add_argument("--watch-from", metavar="LOC", help="where the watches are set (default main)")
    p.add_argument("--max", type=int, default=DEFAULT_MAX, help=f"hits printed per location (default {DEFAULT_MAX})")
    p.add_argument("--roc", action="store_true", help="Reign of Chaos data instead of The Frozen Throne")
    p.add_argument("--frames", type=int, default=0, help="game: frames to run (menu 360, map 900)")
    p.add_argument("--timeout", type=float, default=600.0, help="seconds before gdb and the program are stopped")

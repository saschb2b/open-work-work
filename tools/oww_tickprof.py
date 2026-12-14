#!/usr/bin/env python3
"""tools/oww.py tick MAP --profile: which functions the server tick spends its CPU in, without perf
(docs/diagnostic-tools.md#function-level-profile-of-the-server-tick).

  tools/oww.py tick 'Maps/FrozenThrone/(12)DivideAndConquer.w3x' --ticks 1200 --profile
  tools/oww.py tick 'Maps/(4)LostTemple.w3m' --profile --under G_RunEntities --top 25

tools/tickprof/tickprof.c, built here into build/tickprof/, is preloaded into the release game (LD_PRELOAD): it samples the
stack of whichever thread runs every --profile-us microseconds of CPU time and writes the samples and the mappings at
exit. This module resolves the addresses with addr2line (the symbol table: a release build has no debug lines, and
an inlined static function counts as the function it was inlined into) and prints each function's self share (the
sample's innermost function) and inclusive share (anywhere in the stack) of the samples under --under. The default,
UNDER, is the server tick: the game frame and the snapshots after it, on the server thread or, with no server thread
(-com_fast_forward runs serially), on the main one; the samples span the whole run, the warm-up and loading included.
Linux with glibc only; elsewhere it says so and nothing runs.
"""
from __future__ import annotations

import bisect
import shutil
import struct
import subprocess
import sys
from collections import Counter
from pathlib import Path

import oww

# in a folder of its own: make builds every tools/*.c as a program, and this one is a Linux-only preload library
SOURCE = oww.ROOT / "tools" / "tickprof" / "tickprof.c"
LIBRARY = oww.ROOT / "build" / "tickprof" / "libtickprof.so"
MAGIC = b"OWWPROF1"  # tickprof.c's TP_MAGIC
# the server tick's roots (server/sv_main.c): SV_FrameInternal under both entries; a release build inlines the entries
UNDER = "SV_FrameInternal,SV_Frame,SV_FrameWorker"
ET_EXEC = 2  # ELF e_type of a position-dependent executable, whose addresses need no load base
FULL_ROWS = 200  # functions of each ranking in the .profile.txt; the answer prints --top of them


def unsupported() -> str | None:
    """Why --profile cannot run here, or None."""
    if not sys.platform.startswith("linux"):
        return ("tick --profile preloads a sampler (LD_PRELOAD, glibc's backtrace): Linux only; "
                "on macOS use Instruments (make profile-map, docs/diagnostic-tools.md)")
    if not shutil.which("addr2line"):
        return "tick --profile resolves addresses with addr2line: install binutils"
    if not (shutil.which("cc") or shutil.which("gcc")):
        return "tick --profile builds tools/tickprof/tickprof.c: no cc or gcc on PATH"
    return None


def build(library: Path = LIBRARY) -> tuple[Path | None, str]:
    """tools/tickprof/tickprof.c as a preloadable library, rebuilt when the source is newer; (None, why) when it fails."""
    if library.exists() and library.stat().st_mtime >= SOURCE.stat().st_mtime:
        return library, ""
    library.parent.mkdir(parents=True, exist_ok=True)
    cc = shutil.which("cc") or shutil.which("gcc") or "cc"
    proc = subprocess.run([cc, "-shared", "-fPIC", "-O2", "-Wall", "-Wextra", "-o", str(library), str(SOURCE)],
                          capture_output=True, text=True, encoding="utf-8", errors="replace")
    if proc.returncode:
        return None, f"tick --profile: building {SOURCE.name} failed (glibc's execinfo.h is needed):\n{proc.stderr}"
    return library, ""


def read_samples(data: bytes) -> tuple[int, int, list[tuple[int, tuple[int, ...]]]]:
    """(interval in microseconds, samples dropped, [(thread id, stack leaf first)]) of tickprof.c's file."""
    if data[:8] != MAGIC:
        raise ValueError("not a tickprof sample file")
    interval, count, lost = struct.unpack_from("<3I", data, 8)
    at, out = 20, []
    for _ in range(count):
        tid, depth = struct.unpack_from("<2I", data, at)
        out.append((tid, struct.unpack_from(f"<{depth}Q", data, at + 8)))
        at += 8 + 8 * depth
    return interval, lost, out


def read_maps(text: str) -> list[tuple[int, int, str, int]]:
    """/proc/self/maps as (start, end, path, load base) for each executable mapping of a file. The load base is the
    start of the file's mapping at offset 0: a shared object's (or PIE's) addresses in the file are relative to it."""
    rows = []
    for line in text.splitlines():
        parts = line.split(maxsplit=5)
        if len(parts) == 6 and parts[5].startswith("/"):
            start, end = (int(x, 16) for x in parts[0].split("-"))
            rows.append((start, end, parts[1], int(parts[2], 16), parts[5]))
    base = {}
    for start, _, _, offset, path in rows:
        if offset == 0:
            base[path] = min(start, base.get(path, start))
    return sorted((start, end, path, base.get(path, start)) for start, end, perms, _, path in rows if "x" in perms)


def is_exec(path: str) -> bool:
    try:
        with open(path, "rb") as f:
            head = f.read(18)
    except OSError:
        return False
    return len(head) == 18 and head[:4] == b"\x7fELF" and int.from_bytes(head[16:18], "little") == ET_EXEC


def addr2line(path: str, addrs: list[int]) -> list[str]:
    """The function addr2line names for each file address of path ("??" where the symbol table has none)."""
    proc = subprocess.run(["addr2line", "-f", "-e", path], input="".join(f"{a:x}\n" for a in addrs),
                          capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=600)
    lines = proc.stdout.splitlines()
    return [lines[2 * i] if 2 * i < len(lines) else "??" for i in range(len(addrs))]


def resolve(addrs: set[int], maps: list[tuple[int, int, str, int]], names=addr2line) -> dict[int, str]:
    """Each address as "function" or, where the symbols do not say, "?? (module)"; one names() call per module."""
    starts, by_module, out = [m[0] for m in maps], {}, {}
    for addr in addrs:
        i = bisect.bisect_right(starts, addr) - 1
        if i < 0 or addr >= maps[i][1]:
            out[addr] = "[unmapped]"
            continue
        by_module.setdefault(maps[i][2], []).append((addr, maps[i][3]))
    for path, pairs in by_module.items():
        fixed = is_exec(path)
        for (addr, _), name in zip(pairs, names(path, [addr if fixed else addr - base for addr, base in pairs])):
            out[addr] = name if name and name != "??" else f"?? ({Path(path).name})"
    return out


def stacks(samples: list[tuple[int, tuple[int, ...]]], maps: list[tuple[int, int, str, int]],
           names=addr2line) -> list[list[str]]:
    """Each sample's functions, innermost first. A caller's frame holds a return address, the instruction after the
    call, which is past the function's end when the call was its last: one byte back lands inside the call."""
    look = [(pcs[0], *(pc - 1 for pc in pcs[1:])) if pcs else () for _, pcs in samples]
    named = resolve({pc for pcs in look for pc in pcs}, maps, names)
    return [[named[pc] for pc in pcs] for pcs in look]


def report(funcs: list[list[str]], interval_us: int, lost: int, under: str = UNDER, top: int = 20) -> tuple[bool, list[str]]:
    """Top functions by self and by inclusive share of the samples whose stack holds one of under's functions, each
    stack cut above its innermost root: main and the loop around the tick are 100% and would fill the ranking."""
    roots = {name for name in under.split(",") if name}
    cut = [next((f[:i + 1] for i, name in enumerate(f) if name in roots), None) for f in funcs]
    kept = [c for c in cut if c] if roots else funcs
    where = f"under {'|'.join(sorted(roots))}" if roots else "in all threads"
    head = (f"profile: {len(funcs)} samples of {interval_us / 1000:g} ms CPU ({len(funcs) * interval_us / 1e6:.1f} s), "
            f"{len(kept)} ({100 * len(kept) / max(1, len(funcs)):.1f}%) {where}"
            + (f"; {lost} past the buffer were dropped" if lost else ""))
    if not kept:
        return False, [head, f"no sample {where}: is the function inlined or named differently? "
                             f"most sampled: {', '.join(n for n, _ in Counter(f[0] for f in funcs if f).most_common(5))}"]
    self_n = Counter(f[0] for f in kept if f)
    incl_n = Counter(name for f in kept for name in dict.fromkeys(f))  # each once, in order: ties rank leaf first
    pct = lambda n: f"{100 * n / len(kept):6.1f}"  # noqa: E731
    lines = [head, f"by self time:      {'self%':>6} {'incl%':>6}  function"]
    lines += [f"{'':18} {pct(n)} {pct(incl_n[name])}  {name}" for name, n in self_n.most_common(top)]
    lines += [f"by inclusive time: {'self%':>6} {'incl%':>6}  function"]
    lines += [f"{'':18} {pct(self_n[name])} {pct(n)}  {name}" for name, n in incl_n.most_common(top)]
    return True, lines


def summarize(samples_path: Path, under: str = UNDER, top: int = 20) -> list[str]:
    """The samples tickprof.c wrote to samples_path (and its .maps): report()'s top rows for the answer, and
    FULL_ROWS of each in samples_path's .profile.txt. Without samples, a line that says why."""
    maps_path = samples_path.with_name(samples_path.name + ".maps")
    if not samples_path.exists() or not maps_path.exists():
        return [f"profile: no samples in {samples_path}: the game did not reach its normal exit (see the log)"]
    interval, lost, samples = read_samples(samples_path.read_bytes())
    funcs = stacks(samples, read_maps(maps_path.read_text(encoding="utf-8", errors="replace")))
    found, lines = report(funcs, interval, lost, under, top)
    if not found:
        return lines
    text = samples_path.with_suffix(".profile.txt")
    text.write_text("\n".join(report(funcs, interval, lost, under, FULL_ROWS)[1]) + "\n", encoding="utf-8", newline="\n")
    return [*lines, f"profile: {FULL_ROWS} rows of each in {text}; samples {samples_path}"]

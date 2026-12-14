#!/usr/bin/env python3
"""tools/oww.py tick MAP: the server tick of one map, per tick, against the budget (docs/games/warcraft-3/performance.md).

  tools/oww.py tick 'Maps/(4)FrenzyStress2000.w3m' --ticks 3000
  tools/oww.py tick 'Maps/epicwar/DotA v6.83c/dota683c.w3x' --runs 3 --budget-ms 20

Runs the release build (build/release/bin, `tools/oww.py build release`) in a hidden window with -com_fast_forward, so
every main-loop pass advances one 100 ms tick with no waiting: 3,000 ticks are five minutes of game time. Two lines a
tick come from the engine: `wc3_frame_profile` set below one tick prints the game frame's sections (scripts, ai,
clients, entities, path, ui, collide, frees, fow, select) and `jass`, the JASS VM's share wherever it ran; `com_profile 2` prints
`[SV_TICK]` with `send_ms`, the snapshots built and sent after the frame (`snapshots`), and `build_ms`, the
visibility scan inside it (`snap_build`). A tick is the frame plus its snapshots.

Prints mean, median, p95, p99 and max per part after --warmup ticks, keeps the log and a CSV of every tick in
build/logs/, and exits 1 when a run's p99 tick is over --budget-ms. The game, the map's AI and its triggers play by
themselves; nobody gives orders, so a map that waits for a player (a mode vote, a builder) measures that wait.
"""
from __future__ import annotations

import math
import os
import re
import subprocess
import time
from pathlib import Path

import oww
import oww_tickhash
import oww_tickprof

RELEASE_BINARY = oww.ROOT / "build" / "release" / "bin" / f"openwarcraft3{oww.EXE}"
FRAME = re.compile(r"WC3 frame profile: \S+ frames=(\d+) avg=([\d.]+)ms max=[\d.]+ms units=(\d+) edicts=(\d+)/\d+ "
                   r"\| jass ([\d.]+)/[\d.]+ \|(.*?)\| pools")
SECTION = re.compile(r"(\w+) ([\d.]+)/[\d.]+")
TICK = re.compile(r"\[SV_TICK\] frame=(\d+) game_ms=([\d.]+) send_ms=([\d.]+)(?: build_ms=([\d.]+))?")
PARTS = ["tick", "scripts", "ai", "clients", "entities", "path", "ui", "collide", "frees", "fow", "select", "jass",
         "snapshots", "snap_build"]
LOAD_LOOPS = 2000  # main-loop passes allowed for loading and signon before the ticks; com_frame_limit counts them too


def ticks_of(lines: list[str]) -> list[dict[str, float]]:
    """Pair each game frame line with the [SV_TICK] line its server tick prints after it. A tick without a frame line
    (the frame returned early: the level had not started) is left out; so is a frame line covering several frames."""
    out, frame = [], None
    for line in lines:
        if m := FRAME.search(line):
            frame = None if int(m[1]) != 1 else {
                "tick": float(m[2]), "units": float(m[3]), "edicts": float(m[4]), "jass": float(m[5]),
                **{name: float(ms) for name, ms in SECTION.findall(m[6])}}
        elif (m := TICK.search(line)) and frame:
            out.append({**frame, "frame": float(m[1]), "snapshots": float(m[3]), "snap_build": float(m[4] or 0),
                        "tick": frame["tick"] + float(m[3])})
            frame = None
    return out


def percentile(values: list[float], p: float) -> float:
    """Nearest rank: the smallest value with at least p percent of the values at or below it."""
    if not values:
        return 0.0
    ordered = sorted(values)
    return ordered[max(0, min(len(ordered) - 1, math.ceil(len(ordered) * p / 100) - 1))]


def summary(ticks: list[dict[str, float]]) -> dict[str, dict[str, float]]:
    """mean, p50, p95, p99 and max of every part over the ticks."""
    out = {}
    for part in PARTS:
        values = [t.get(part, 0.0) for t in ticks]
        out[part] = {"mean": sum(values) / max(1, len(values)), "p50": percentile(values, 50),
                     "p95": percentile(values, 95), "p99": percentile(values, 99), "max": max(values, default=0.0)}
    return out


def table(stats: dict[str, dict[str, float]]) -> list[str]:
    rows = [f"{'part':<10} {'mean':>8} {'p50':>8} {'p95':>8} {'p99':>8} {'max':>8}"]
    rows += [f"{part:<10} " + " ".join(f"{s[k]:8.2f}" for k in ("mean", "p50", "p95", "p99", "max"))
             for part, s in stats.items()]
    return rows


def write_csv(path: Path, ticks: list[dict[str, float]]) -> None:
    cols = ["frame", "units", "edicts", *PARTS]
    text = ",".join(cols) + "\n" + "".join(",".join(f"{t.get(c, 0.0):g}" for c in cols) + "\n" for t in ticks)
    path.write_text(text, encoding="utf-8", newline="\n")


def command(binary: Path, map_path: str, ticks: int, warmup: int, roc: bool, extra: list[str]) -> list[str]:
    return [str(binary), "-data", str(oww.data_dir()), "-roc" if roc else "-tft", "+set", "vid_hidden", "1",
            "+set", "com_maxfps", "0", "+set", "r_vsync", "0", "+set", "cl_camera_edge_scroll", "0",
            "+set", "com_profile", "2", "+set", "wc3_frame_profile", "0.000001", "-com_fast_forward",
            *extra, "+map", map_path, "+com_frame_limit", str(warmup + ticks + LOAD_LOOPS)]


def run(map_path: str, ticks: int = 3000, warmup: int = 300, budget: float = 20.0, runs: int = 1, roc: bool = False,
        debug: bool = False, home: str | None = None, extra: list[str] | None = None,
        profile: dict | None = None, same: bool = False) -> tuple[bool, str]:
    """profile ({"under", "top", "us"}, tools/oww_tickprof.py) adds each run's function-level CPU profile. same
    (--hash) plays at least two runs with wc3_state_hash 2 and compares each with the first (tools/oww_tickhash.py)."""
    binary = oww.BINARY if debug else RELEASE_BINARY
    if not binary.exists():
        return False, f"{binary} is not built: tools/oww.py {'build' if debug else 'build release'}"
    name = re.sub(r"[^A-Za-z0-9]+", "-", Path(map_path).stem).strip("-") or "map"
    root = str(Path(home).resolve()) if home else ""
    env = {**oww.tool_env(), **({"XDG_DATA_HOME": root, "APPDATA": root} if home else {})}
    if profile is not None:
        why = oww_tickprof.unsupported()
        library, failed = (None, why) if why else oww_tickprof.build()
        if not library:
            return False, failed
        env.update(LD_PRELOAD=str(library), OWW_PROF_US=str(profile.get("us", 2000)))
    lines, ok, p99s, p50s, hashed = [], True, [], [], []
    if same:
        runs, extra = max(runs, 2), [*(extra or []), "+set", "wc3_state_hash", "2"]
    for n in range(1, runs + 1):
        started = time.time()
        cmd = command(binary, map_path, ticks, warmup, roc, extra or [])
        samples = oww.LOGS / f"tick-{name}-{n}.prof"
        if profile is not None:
            oww.LOGS.mkdir(parents=True, exist_ok=True)
            samples.unlink(missing_ok=True), env.update(OWW_PROF_OUT=str(samples))
        try:  # a second a tick: 2,000 units on a loaded machine took 0.4 s a pass, drawing included
            proc = oww.run_owned(cmd, timeout=max(600.0, float(warmup + ticks)), cwd=oww.ROOT / "build", env=env)
        except subprocess.TimeoutExpired as expired:
            lines.append(f"{map_path} run {n}/{runs}: stopped after {expired.timeout:.0f}s; fewer --ticks")
            ok = False
            continue
        log = oww.keep_log(f"tick-{name}-{n}", proc.stdout + proc.stderr)
        all_ticks = ticks_of((proc.stdout + proc.stderr).splitlines())
        if same:
            hashed.append((n, oww_tickhash.parse((proc.stdout + proc.stderr).splitlines())))
        kept = all_ticks[warmup:warmup + ticks]
        csv = log.with_suffix(".csv")
        write_csv(csv, all_ticks)
        load = f", load {os.getloadavg()[0]:.1f} on {os.cpu_count()} cpus" if hasattr(os, "getloadavg") else ""
        head = f"{map_path} run {n}/{runs}: exit {proc.returncode} in {time.time() - started:.0f}s{load}, " \
               f"{len(kept)} ticks after {warmup} warm-up; log {log}; csv {csv}"
        if len(kept) < ticks // 2:
            lines += [head, f"too few ticks ({len(all_ticks)} in all): did the map load? see the log"]
            ok = False
            continue
        stats = summary(kept)
        units = [t["units"] for t in kept]
        p99s.append(stats["tick"]["p99"])
        p50s.append(stats["tick"]["p50"])
        over = stats["tick"]["p99"] > budget
        ok &= not over
        lines += [head, f"units mean {sum(units) / len(units):.0f} max {max(units):.0f}", *table(stats),
                  f"p99 tick {stats['tick']['p99']:.2f} ms {'OVER' if over else 'within'} the {budget:g} ms budget"]
        if profile is not None:
            under = profile.get("under")
            lines += oww_tickprof.summarize(samples, oww_tickprof.UNDER if under is None else under, profile.get("top", 20))
    for n, state in hashed[1:]:
        matched, report = oww_tickhash.compare(hashed[0][1], state, (f"run {hashed[0][0]}", f"run {n}"))
        ok &= matched
        lines += report
    if len(p99s) > 1:
        lines.append(f"spread over {len(p99s)} runs: p50 {min(p50s):.2f}-{max(p50s):.2f} ms, "
                     f"p99 {min(p99s):.2f}-{max(p99s):.2f} ms")
    return ok, "\n".join(lines)

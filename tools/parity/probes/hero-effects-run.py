#!/usr/bin/env python3
"""Hero-effect probe runner: python3 tools/parity/probes/hero-effects-run.py PROBE.j [--retail] [--native]

Packs PROBE.j (a whole war3map.j with config, e.g. hero-effects-undead.j) onto an empty new map made by maptool, runs
it on retail 1.29.2 (tools/oww_retail, its own Xvfb and Wine prefix) and/or natively (headless, fast forward, quit
once the trace says "done S end"), and writes build/parity/hero-effects/<stem>.retail.txt and <stem>.native.txt: the
PROBE rows only. Compare them with hero-effects-cmp.py.
"""
import argparse
import re
import shutil
import subprocess
import sys
import threading
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools"))
import oww  # noqa: E402
import oww_retail  # noqa: E402

HX = ROOT / "build" / "parity" / "hero-effects"


def rows(text):
    return re.findall(r'call Preload\(\s*"PROBE (.*?)"\s*\)', text)


def pack(probe, data):
    new = HX / "new.w3x"
    if not new.exists():
        subprocess.run([str(oww.MAPTOOL), "-newmap", "-data", str(data / "War3.mpq"), "-data", str(data / "War3x.mpq"),
                        "-data", str(data / "War3xLocal.mpq"), "-save", str(new)], check=True, capture_output=True)
    target = HX / (probe.stem + ".w3x")
    r = subprocess.run([str(oww.MAPTOOL), "-script", str(new), "-data", str(data / "War3.mpq"), "-data",
                        str(data / "War3x.mpq"), "-j", str(probe), "-save", str(target)], capture_output=True, text=True)
    if r.returncode:
        sys.exit("maptool: " + r.stdout + r.stderr)
    return target


def native(target, data, result, frames):
    work = HX / (target.stem + ".work")
    shutil.rmtree(work, ignore_errors=True)
    home = work / "warcraft-3"
    (home / "Maps").mkdir(parents=True)
    shutil.copy(target, home / "Maps")
    env = dict(oww.tool_env(), XDG_DATA_HOME=str(work), APPDATA=str(work), RECOMPLAUNCHER_DATA="")
    trace = home / "CustomMapData" / result
    commands = work / "commands.cfg"
    stopped = threading.Event()

    def finish():
        while not stopped.wait(0.1):
            if trace.exists() and "done S end" in trace.read_text(encoding="utf-8", errors="replace"):
                pending = work / "quit.tmp"
                pending.write_text("quit\n", encoding="utf-8")
                pending.replace(commands)
                return

    with ThreadPoolExecutor(max_workers=1) as pool:
        w = pool.submit(finish)
        try:
            run = oww.run_owned([str(oww.BINARY), "-data", str(data), "-tft", "-com_fast_forward", "+set", "vid_hidden",
                                 "1", "+set", "vid_native", "0", "+set", "vid_mode", "0", "+set", "com_cmdfile",
                                 str(commands), "+map", f"Maps/{target.name}", "+com_frame_limit", str(frames)],
                                timeout=900, env=env)
        finally:
            stopped.set()
        w.result()
    (HX / (target.stem + ".native.log")).write_text(run.stdout + run.stderr, encoding="utf-8", newline="\n")
    if not trace.exists():
        return None
    return rows(trace.read_text(encoding="utf-8", errors="replace"))


def main():
    HX.mkdir(parents=True, exist_ok=True)
    ap = argparse.ArgumentParser()
    ap.add_argument("probe", type=Path)
    ap.add_argument("--retail", action="store_true")
    ap.add_argument("--native", action="store_true")
    ap.add_argument("--frames", type=int, default=12000)
    ap.add_argument("--timeout", type=float, default=900)
    a = ap.parse_args()
    oww.stop_on_signals()
    data = oww.data_dir().resolve()
    text = a.probe.read_text(encoding="utf-8")
    result = re.findall(r'(?:PreloadGenEnd|Flush)\("([\w-]+\.txt)"\)', text)[-1]
    target = pack(a.probe, data)
    if a.retail:
        out = HX / (a.probe.stem + ".retail.raw")
        ok, msg = oww_retail.run(str(target), result=result, out=str(out), timeout=a.timeout)
        print("retail:", ok, msg)
        if ok:
            found = rows(out.read_text(encoding="utf-8", errors="replace"))
            (HX / (a.probe.stem + ".retail.txt")).write_text("\n".join(found) + "\n", encoding="utf-8", newline="\n")
    if a.native:
        r = native(target, data, result, a.frames)
        print("native:", "ok" if r is not None else "no trace")
        if r is not None:
            (HX / (a.probe.stem + ".native.txt")).write_text("\n".join(r) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()

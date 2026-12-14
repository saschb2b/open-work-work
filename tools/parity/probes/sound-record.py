#!/usr/bin/env python3
"""Run one sound probe on both engines and record what each plays, for sound-cut.py.

  python3 tools/parity/probes/sound-record.py tools/parity/probes/sound-audio-mono.j --audio \\
      --native-arg +set --native-arg s_ambientvolume --native-arg 0

Retail runs through tools/oww_retail.py (Xvfb, Wine, a PipeWire sink of its own, `--audio` records it); ours plays in
real time with SDL's disk audio driver writing raw 44.1 kHz stereo S16 to a file. The probe is packed onto a stock map
as tools/oww.py parity does it, its `PROBE` rows are kept side by side, and the recordings are in
build/sound-probes/<probe>/: retail.wav, native.raw, retail-<result>, native-<result> and side-by-side.txt.

Ours needs +set s_ambientvolume 0 (or the neutral units removed, as the probes do) for its one-shots to be told apart
from the creeps' loops (docs: the issue on 24 creep loops holding the mixer's channels).
"""
import argparse
import re
import shutil
import sys
import threading
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools"))
import oww  # noqa: E402
import oww_parity  # noqa: E402
import oww_retail  # noqa: E402


def rows(path):
    return re.findall(r'call Preload\(\s*"PROBE (.*?)"\s*\)', path.read_text(encoding="utf-8", errors="replace"))


def native(work, data, target, result, audio, frames, seconds, extra):
    """Ours, in real time, until the probe's result file exists; its sound goes to the file `audio` names."""
    home = work / "warcraft-3"
    (home / "Maps").mkdir(parents=True, exist_ok=True)
    shutil.copy(target, home / "Maps")
    env = dict(oww.tool_env(), XDG_DATA_HOME=str(work), APPDATA=str(work), RECOMPLAUNCHER_DATA="")
    if audio:
        env.update(SDL_AUDIODRIVER="disk", SDL_DISKAUDIOFILE=str(audio))
    trace, commands, stopped = home / "CustomMapData" / result, work / "commands.cfg", threading.Event()

    def finish():
        while not stopped.wait(0.1):
            if trace.exists():
                pending = work / "quit.tmp"
                pending.write_text("quit\n", encoding="utf-8", newline="\n")
                pending.replace(commands)
                return

    cmd = [oww.BINARY, "-data", data, "-tft", "+set", "vid_hidden", "1", "+set", "vid_native", "0", "+set", "vid_mode", "0",
           "+set", "com_cmdfile", commands, *extra, "+map", f"Maps/{target.name}", "+com_frame_limit", str(frames)]
    with ThreadPoolExecutor(max_workers=1) as pool:
        watcher = pool.submit(finish)
        try:
            run = oww.run_owned([str(a) for a in cmd], timeout=seconds, env=env)
            oww.keep_log("sound-record-native", run.stdout + run.stderr)
        finally:
            stopped.set()
        watcher.result()
    if not trace.exists():
        print(f"native: no {result}, see {oww.LOGS / 'sound-record-native.log'}")
        return []
    shutil.copy(trace, work.parent / f"native-{result}")
    return rows(trace)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("probe", type=Path)
    ap.add_argument("--stock", default="Maps/(4)LostTemple.w3m", help="the stock map the probe is packed onto")
    ap.add_argument("--no-retail", action="store_true")
    ap.add_argument("--no-native", action="store_true")
    ap.add_argument("--audio", action="store_true", help="record both engines' sound")
    ap.add_argument("--timeout", type=float, default=400)
    ap.add_argument("--frames", type=int, default=30000, help="ours: stop after this many main-loop frames")
    ap.add_argument("--native-arg", action="append", default=[], help="one argument for our command line, repeatable")
    args = ap.parse_args()
    data = oww.data_dir().resolve()
    probe = args.probe.read_text(encoding="utf-8")
    result = re.findall(r'call PreloadGenEnd\("([\w-]+\.txt)"\)', probe)[0]
    out = ROOT / "build" / "sound-probes" / args.probe.stem
    out.mkdir(parents=True, exist_ok=True)
    work = out / "work"
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir()
    target = oww_parity.prepare(work, data, (data / args.stock).resolve(), probe)
    retail_rows, native_rows = [], []
    if not args.no_retail:
        path = out / f"retail-{result}"
        path.unlink(missing_ok=True)
        capture = oww_retail.Capture(audio=str(out / "retail.wav")) if args.audio else None
        ok, message = oww_retail.run(str(target), result=result, out=str(path), timeout=args.timeout, capture=capture)
        print("retail:", ok, message)
        retail_rows = rows(path) if path.exists() else []
    if not args.no_native:
        native_rows = native(work, data, target, result, out / "native.raw" if args.audio else None, args.frames,
                             args.timeout, args.native_arg)
    with (out / "side-by-side.txt").open("w", encoding="utf-8") as f:
        for i in range(max(len(retail_rows), len(native_rows))):
            r = retail_rows[i] if i < len(retail_rows) else ""
            o = native_rows[i] if i < len(native_rows) else ""
            f.write(f"{'  ' if r == o else '!!'} R: {r}\n   O: {o}\n")
    print(f"{len(retail_rows)} retail rows, {len(native_rows)} native rows -> {out / 'side-by-side.txt'}")


if __name__ == "__main__":
    main()

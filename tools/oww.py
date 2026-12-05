#!/usr/bin/env python3
"""Agent and shell front end for Open Work Work: build, check and look at the game.

  tools/oww.py build [build|test|lint|release]   run make; print only the complaints
  tools/oww.py shot [START] [--roc] [--frame N] [--size WxH] [-- extra engine args]
  tools/oww.py roundtrip [MAP ...]               maptool -roundtrip over maps; print the ones that fail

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

Retail data is never in the repository. The data directory comes from $WC3DATA
or, failing that, the first line of the git-ignored file `.wc3data` at the
repository root (the folder holding War3.mpq and War3x.mpq).

tools/oww_mcp.py serves the same two commands as MCP tools (.mcp.json).
"""

from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXE = ".exe" if os.name == "nt" else ""  # the MSYS2 build names its programs openwarcraft3.exe and so on
BINARY = ROOT / "build" / "bin" / f"openwarcraft3{EXE}"
MAPTOOL = ROOT / "build" / "bin" / f"maptool{EXE}"
MPQTOOL = ROOT / "build" / "bin" / f"mpqtool{EXE}"
MAP_ARCHIVES = ("War3.mpq", "War3x.mpq", "War3Local.mpq", "War3xLocal.mpq")
SHOTS = ROOT / "build" / "shots"
COMPLAINT = re.compile(r"(error|warning:|\bFAIL\b|\*\*\*|new finding|fixed; run|undefined reference|No rule)", re.I)
NOISE = re.compile(r"^(GL_EXTENSIONS|Can't add archive|WC3: map data overlay missing)")
LOG_KEEP = re.compile(r"(error|fail|warn|assert|crash|Video mode applied|MSAA:|UI_SetScreen|Wrote screenshots|"
                      r"Server initialization|JASS runtime)", re.I)

# common/video_modes.h, in index order (vid_mode N).
VIDEO_MODES = ["640x480", "800x600", "1024x768", "1152x864", "1280x720", "1280x960", "1280x1024", "1366x768",
               "1600x900", "1600x1200", "1920x1080", "1920x1200", "2560x1440", "1280x800"]

MAKE_TARGETS = {
    "build": ["build"],
    "test": ["-k", "test"],
    "lint": ["lint"],
    "release": ["BUILD=release", "FFMPEG=1", "build"],
}


def data_dir() -> Path:
    value = os.environ.get("WC3DATA", "").strip()
    if not value:
        marker = ROOT / ".wc3data"
        if marker.exists():
            value = marker.read_text().splitlines()[0].strip() if marker.read_text().strip() else ""
    if not value:
        raise SystemExit("No game data: set WC3DATA or write the data folder's path into .wc3data")
    path = Path(os.path.expanduser(value))
    if not (path / "War3.mpq").exists():
        raise SystemExit(f"{path} holds no War3.mpq")
    return path


def run_make(kind: str = "build") -> tuple[bool, str]:
    args = MAKE_TARGETS[kind]
    jobs = [] if kind == "test" else [f"-j{os.cpu_count() or 4}"]
    started = time.time()
    proc = subprocess.run(["make", *jobs, *args], cwd=ROOT, capture_output=True, text=True)
    out = (proc.stdout + proc.stderr).splitlines()
    complaints = [line for line in out if COMPLAINT.search(line) and "JASS runtime error" not in line]
    if kind == "lint":
        complaints = [line for line in out if not line.endswith(": ok") and " ok (" not in line]
    head = f"make {' '.join(args)}: {'ok' if proc.returncode == 0 else f'exit {proc.returncode}'} " \
           f"in {time.time() - started:.0f}s"
    body = complaints[:60]
    if len(complaints) > 60:
        body.append(f"... {len(complaints) - 60} more")
    return proc.returncode == 0, "\n".join([head, *body])


def start_args(start: str) -> list[str]:
    start = (start or "menu").strip()
    if start == "menu":
        return ["+menu_main"]
    if start.startswith("menu_"):
        return [f"+{start}"]
    if start.lower().endswith((".w3m", ".w3x")):
        return ["+map", start]
    raise SystemExit(f"unknown start {start!r}: use menu, menu_<scene> or a Maps/... path")


def shot(start: str = "menu", roc: bool = False, frame: int = 0, size: str = "1920x1080",
         extra: list[str] | None = None, hidden: bool | None = None,
         home: str | None = None) -> tuple[Path | None, str]:
    if not BINARY.exists():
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
    cmd = [str(BINARY), "-data", str(data), "-roc" if roc else "-tft",
           "+set", "vid_hidden", "1" if hidden else "0", "+set", "vid_native", "0", "+set", "vid_fullscreen", "0",
           "+set", "vid_mode", str(VIDEO_MODES.index(size.lower())),
           "+set", "com_maxfps", "60", "+set", "r_vsync", "0",  # 60 frames ≈ one second
           "+set", "cl_camera_edge_scroll", "0",
           *start_args(start), *(extra or []),
           "+screenshot", str(frame), "+com_frame_limit", str(frame + 20)]
    started = time.time()
    # --home: the game's user folder is <home>/warcraft-3 (maps in its Maps/), not the player's own.
    root = str(Path(home).resolve()) if home else ""
    env = {**tool_env(), **({"XDG_DATA_HOME": root, "APPDATA": root} if home else {})}
    proc = subprocess.run(cmd, cwd=out_dir, capture_output=True, text=True, timeout=600, env=env)
    log = (proc.stdout + proc.stderr).splitlines()
    (out_dir / "log.txt").write_text("\n".join(log) + "\n")
    shots = sorted((out_dir / "screenshots").glob("shot*.jpg"))
    picture = shots[-1] if shots else None
    keep = [line for line in log if LOG_KEEP.search(line) and not NOISE.search(line)][:40]
    head = (f"{start} ({'RoC' if roc else 'TFT'}), frame {frame}: exit {proc.returncode} "
            f"in {time.time() - started:.0f}s; " + (f"picture {picture}" if picture else "no picture"))
    return picture, "\n".join([head, f"log {out_dir / 'log.txt'}", *keep])


def tool_env() -> dict[str, str]:
    # Windows finds the tools' DLLs (libshared, librenderer, ...) through PATH.
    return {**os.environ, "PATH": str(ROOT / "build" / "lib") + os.pathsep + os.environ.get("PATH", "")}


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
    failed = []
    for job in jobs:
        proc = subprocess.run([str(MAPTOOL), "-roundtrip", *job], capture_output=True, text=True, env=tool_env())
        if proc.returncode:
            failed.append((proc.stdout + proc.stderr).strip() or f"roundtrip {' '.join(job)}: exit {proc.returncode}")
    head = f"roundtrip: {len(jobs)} maps, {len(failed)} do not round-trip"
    return not failed, "\n".join([head, *failed])


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("build", help="run make and print only the complaints")
    b.add_argument("kind", nargs="?", default="build", choices=sorted(MAKE_TARGETS))
    s = sub.add_parser("shot", help="headless capture of a menu scene or map")
    s.add_argument("start", nargs="?", default="menu")
    s.add_argument("--roc", action="store_true", help="Reign of Chaos instead of The Frozen Throne")
    s.add_argument("--frame", type=int, default=0, help="frame to capture at 60 per second (menu 360, map 900)")
    s.add_argument("--size", default="1920x1080", help="window size, one of common/video_modes.h")
    s.add_argument("--visible", dest="hidden", action="store_false", default=None, help="show the window")
    s.add_argument("--home", help="scratch user folder: the game reads and writes HOME/warcraft-3, not yours")
    r = sub.add_parser("roundtrip", help="read and write maps through the map-file codecs")
    r.add_argument("maps", nargs="*", help="map files; default every map of the data folder")
    argv = sys.argv[1:]
    extra = argv[argv.index("--") + 1:] if "--" in argv else []
    args = ap.parse_args(argv[:argv.index("--")] if "--" in argv else argv)
    if args.cmd == "build":
        ok, text = run_make(args.kind)
        print(text)
        return 0 if ok else 1
    if args.cmd == "roundtrip":
        ok, text = roundtrip(args.maps)
        print(text)
        return 0 if ok else 1
    picture, text = shot(args.start, args.roc, args.frame, args.size, extra, args.hidden, args.home)
    print(text)
    return 0 if picture else 1


if __name__ == "__main__":
    sys.exit(main())

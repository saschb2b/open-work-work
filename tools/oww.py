#!/usr/bin/env python3
"""Agent and shell front end for Open Work Work: build, check and look at the game.

  tools/oww.py build [build|test|lint|release]   run make; print only the complaints
  tools/oww.py shot [START] [--roc] [--frame N] [--size WxH] [-- extra engine args]

START is `menu` (the default), any `menu_<scene>` command such as `menu_options`
or `menu_single_player_campaign`, or a map path such as `Maps/(4)LostTemple.w3m`
or `Maps/Campaign/Human01.w3m`. The game captures frame N with the engine's
`screenshot` command, quits, and prints the picture's path plus the log lines
worth reading. Menus run in a hidden window. Maps open a visible window: a hidden
(or SDL offscreen) window draws the HUD over a black world, a known engine issue
(TODO.md); `--hidden` forces a hidden window anyway.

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
BINARY = ROOT / "build" / "bin" / "openwarcraft3"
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
         extra: list[str] | None = None, hidden: bool | None = None) -> tuple[Path | None, str]:
    if not BINARY.exists():
        ok, text = run_make("build")
        if not ok:
            return None, text
    data = data_dir()
    is_map = start.lower().endswith((".w3m", ".w3x"))
    frame = frame or (900 if is_map else 360)
    hidden = (not is_map) if hidden is None else hidden
    if size.lower() not in VIDEO_MODES:
        raise SystemExit(f"size {size} is not a video mode: {', '.join(VIDEO_MODES)}")
    out_dir = SHOTS / time.strftime("%Y%m%d-%H%M%S")
    out_dir.mkdir(parents=True, exist_ok=True)
    cmd = [str(BINARY), "-data", str(data), "-roc" if roc else "-tft",
           "+set", "vid_hidden", "1" if hidden else "0", "+set", "vid_native", "0", "+set", "vid_fullscreen", "0",
           "+set", "vid_mode", str(VIDEO_MODES.index(size.lower())),
           "+set", "com_maxfps", "60", "+set", "r_vsync", "0",  # 60 frames ≈ one second
           *start_args(start), *(extra or []),
           "+screenshot", str(frame), "+com_frame_limit", str(frame + 20)]
    started = time.time()
    proc = subprocess.run(cmd, cwd=out_dir, capture_output=True, text=True, timeout=600)
    log = (proc.stdout + proc.stderr).splitlines()
    (out_dir / "log.txt").write_text("\n".join(log) + "\n")
    shots = sorted((out_dir / "screenshots").glob("shot*.jpg"))
    picture = shots[-1] if shots else None
    keep = [line for line in log if LOG_KEEP.search(line) and not NOISE.search(line)][:40]
    head = (f"{start} ({'RoC' if roc else 'TFT'}), frame {frame}: exit {proc.returncode} "
            f"in {time.time() - started:.0f}s; " + (f"picture {picture}" if picture else "no picture"))
    return picture, "\n".join([head, f"log {out_dir / 'log.txt'}", *keep])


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
    s.add_argument("--hidden", action="store_true", default=None, help="hidden window even for maps (world draws black)")
    argv = sys.argv[1:]
    extra = argv[argv.index("--") + 1:] if "--" in argv else []
    args = ap.parse_args(argv[:argv.index("--")] if "--" in argv else argv)
    if args.cmd == "build":
        ok, text = run_make(args.kind)
        print(text)
        return 0 if ok else 1
    picture, text = shot(args.start, args.roc, args.frame, args.size, extra, args.hidden)
    print(text)
    return 0 if picture else 1


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""The retail half of input-probe.py: plays an input script on 1.29.2 once the probe says the map has started.

Run by `tools/oww.py retail --driver` with DISPLAY and WINEPREFIX set to the run's. Waits for input-ready.txt (written
by input-lib.j's IP_Begin) in the prefix, then runs each statement of the script (docs/running-the-game.md#input-
scripts) through tools/oww_input.py's retail runner, plus two verbs that file does not have:
    hold ctrl|shift|alt     the modifier goes down and stays down (a Shift-click, a Ctrl-drag)
    hold left               the same with the mouse button where the pointer is (a button's pressed picture)
    release ...             and up again
Shots (`shot NAME`) land in the directory of $OWW_PROBE_SHOTS (default: the run's folder under build/retail/shots).
"""
import glob
import os
from pathlib import Path
import sys
import threading
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
import oww_clicks  # noqa: E402
import oww_input  # noqa: E402

READY_TIMEOUT_S = 240


def ready() -> bool:
    pattern = os.environ["WINEPREFIX"] + "/drive_c/users/*/Documents/Warcraft III/CustomMapData/input-ready.txt"
    return bool(glob.glob(pattern))


def statements(text: str) -> list[str]:
    out = []
    for line in text.splitlines():
        line = line.split("#", 1)[0]
        out += [s.strip() for s in line.split(";") if s.strip()]
    return out


def main() -> int:
    text = Path(sys.argv[1]).read_text(encoding="utf-8")
    size = os.environ.get("OWW_PROBE_SIZE", "1024x768")
    out = Path(os.environ.get("OWW_PROBE_SHOTS", "build/retail/probe-shots"))
    start = time.monotonic()
    while not ready():
        if time.monotonic() - start > READY_TIMEOUT_S:
            print("input-driver: the probe never wrote input-ready.txt")
            return 1
        time.sleep(0.5)
    print(f"input-driver: ready after {time.monotonic() - start:.0f} s")
    x = oww_clicks.Clicker(os.environ["DISPLAY"])
    stop, shots = threading.Event(), []
    t0 = time.monotonic()
    for text_line in statements(text):
        verb, _, arg = text_line.partition(" ")
        if verb in ("hold", "release"):
            if arg.strip() == "left":
                x.button(1, verb == "hold")
            else:
                x.key(oww_input.MODS[arg.strip()], verb == "hold")
            continue
        steps = oww_input.parse(text_line, oww_input.RETAIL)
        oww_input.run_retail(steps, x, os.environ["DISPLAY"], size, out, stop, shots)
        print(f"input-driver: {time.monotonic() - t0:6.2f} s  {text_line}")
    for shot in shots:
        print(f"input-driver: shot {shot}")
    x.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())

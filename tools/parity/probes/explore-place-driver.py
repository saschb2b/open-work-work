#!/usr/bin/env python3
"""Build clicks for tools/parity/probes/explore-place.j (issue #1972), run as `tools/oww.py retail --driver`.

Waits for the probe's ep-ready.txt in the run's prefix, then 3, 8, 13 and 18 s after it presses Escape, B and F and
clicks the screen centre, where the probe has put the camera on that case's spot. Needs --fullscreen --size 1024x768.
"""
import glob
import os
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
from oww_clicks import Clicker  # noqa: E402

CENTRE = (512, 384)  # screen pixels at 1024x768: where the camera's target point is drawn


def ready() -> list[str]:
    return glob.glob(os.environ["WINEPREFIX"] + "/drive_c/users/*/Documents/Warcraft III/CustomMapData/ep-ready.txt")


def main() -> None:
    for path in ready():
        os.remove(path)
    while not ready():
        time.sleep(0.1)
    start = time.monotonic()
    clicker = Clicker(os.environ["DISPLAY"])
    for case in range(4):
        time.sleep(max(0.0, start + 3.0 + 5.0 * case - time.monotonic()))
        for key in ("Escape", "b", "f"):  # no cursor left over, Build Structure, Farm
            clicker.key(key, True)
            clicker.key(key, False)
            time.sleep(0.3)
        clicker.click(1, *CENTRE)
        print(f"DRIVER {time.monotonic() - start:.2f} case{case}", flush=True)
    clicker.close()
    time.sleep(10.0)  # the probe writes its result at 24 s; the run ends with the driver


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Shift-queued orders for tools/parity/probes/issue-queue.j (issue #1988), run as `tools/oww.py retail --driver`.

Waits for the probe's iq-ready.txt in the run's prefix. With the probe's Peasant selected it presses B and F, clicks
one Farm site and Shift-clicks a second; 25 s later, with the Footman selected by the probe, it right-clicks a point
and Shift-right-clicks two more. Needs --fullscreen --size 1024x768 (the click points).

    python3 tools/oww.py retail MAP --result issue-queue.txt --fullscreen \\
        --driver "python3 $PWD/tools/parity/probes/issue-queue-driver.py"
"""
import glob
import os
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
from oww_clicks import Clicker  # noqa: E402

SITES = ((420, 330), (620, 330))  # screen pixels at 1024x768: open ground north of Lost Temple's south-east base
WALK = ((250, 450), (800, 450), (800, 250))  # screen pixels: the Footman's move, then two Shift-queued moves


def ready() -> list[str]:
    return glob.glob(os.environ["WINEPREFIX"] + "/drive_c/users/*/Documents/Warcraft III/CustomMapData/iq-ready.txt")


def step(name: str) -> None:
    print(f"DRIVER {time.monotonic():.2f} {name}", flush=True)


def main() -> None:
    for path in ready():
        os.remove(path)
    while not ready():
        time.sleep(0.1)
    start = time.monotonic()
    clicker = Clicker(os.environ["DISPLAY"])
    time.sleep(1.0)
    for key in ("b", "f"):  # Build Structure, then Farm
        clicker.key(key, True)
        clicker.key(key, False)
        time.sleep(0.4)
    clicker.click(1, *SITES[0])
    step("site0")
    time.sleep(1.0)
    for key in ("b", "f"):
        clicker.key(key, True)
        clicker.key(key, False)
        time.sleep(0.4)
    clicker.key("Shift_L", True)
    clicker.click(1, *SITES[1])
    clicker.key("Shift_L", False)
    step("site1 queued")
    time.sleep(max(0.0, start + 25.0 - time.monotonic()))
    clicker.click(3, *WALK[0])
    step("walk0")
    time.sleep(1.0)
    clicker.key("Shift_L", True)
    for n, point in enumerate(WALK[1:], 1):
        clicker.click(3, *point)
        step(f"walk{n} queued")
        time.sleep(1.0)
    clicker.key("Shift_L", False)
    clicker.close()
    time.sleep(70.0)  # the probe writes its result at 90 s; the run ends with the driver


if __name__ == "__main__":
    main()

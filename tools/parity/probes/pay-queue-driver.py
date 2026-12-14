#!/usr/bin/env python3
"""Shift-queued Farms for tools/parity/probes/pay-queue.j (issue #1704), run as `tools/oww.py retail --driver`.

Waits for the probe's pay-ready.txt in the run's prefix, then on the run's own display ($DISPLAY, its Xvfb) presses
B and F with the probe's Peasant selected and Shift-clicks two sites on the open ground the camera shows. A frame
after each step goes into PAY_SHOTS when it is set. Needs --fullscreen --size 1024x768 (the click points).

    PAY_SHOTS=build/p1704/shots python3 tools/oww.py retail MAP --result pay-queue.txt --fullscreen \\
        --driver "python3 $PWD/tools/parity/probes/pay-queue-driver.py"
"""
import glob
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
from oww_clicks import Clicker  # noqa: E402

SITES = ((420, 330), (620, 330))  # screen pixels at 1024x768: open ground north of Lost Temple's south-east base


def ready() -> list[str]:
    return glob.glob(os.environ["WINEPREFIX"] + "/drive_c/users/*/Documents/Warcraft III/CustomMapData/pay-ready.txt")


def shot(name: str) -> None:
    folder = os.environ.get("PAY_SHOTS")
    if folder:
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "x11grab", "-i", os.environ["DISPLAY"],
                        "-frames:v", "1", os.path.join(folder, name + ".png")], check=False)
    print(f"DRIVER {time.monotonic():.2f} {name}", flush=True)


def main() -> None:
    for path in ready():
        os.remove(path)
    if os.environ.get("PAY_SHOTS"):
        os.makedirs(os.environ["PAY_SHOTS"], exist_ok=True)
    while not ready():
        time.sleep(0.1)
    clicker = Clicker(os.environ["DISPLAY"])
    time.sleep(1.0)
    for key in ("b", "f"):  # Build Structure, then Farm
        clicker.key(key, True)
        clicker.key(key, False)
        time.sleep(0.4)
    clicker.key("Shift_L", True)
    for n, (x, y) in enumerate(SITES):
        clicker.click(1, x, y)
        time.sleep(0.6)
        shot(f"site{n}")
    clicker.key("Shift_L", False)
    time.sleep(5.0)
    shot("walking")
    clicker.close()
    time.sleep(40.0)  # the probe writes its result at 45 s; the run ends with the driver


if __name__ == "__main__":
    main()

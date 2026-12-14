#!/usr/bin/env python3
"""Screenshots of a probe's timed steps, run as `tools/oww.py retail --driver`.

A probe that shows one scene per step (tools/parity/probes/portrait-hp.j: one unit selected each 3 s) writes a ready
file with PreloadGenEnd when its first step starts. This waits for that file in the run's prefix, then takes one
frame of the run's own display ($DISPLAY, its Xvfb) in the middle of each step, into a folder of the caller's.

    STEP_SHOTS=DIR STEP_READY=portrait-ready.txt STEP_SECONDS=3 STEP_COUNT=12 \\
        python3 tools/oww.py retail MAP --result portrait-hp.txt --driver "python3 tools/parity/probes/step-shots-driver.py"

It waits 5 s after the last frame, so the run outlives the probe's result file. A map whose loading screen waits for
"Press any key to continue" (Reign of Chaos maps such as Sheep Tag) needs STEP_CONTINUE=X,Y: until the ready file
appears, the driver clicks there every 2 s (400,535 at --fullscreen --size 800x600).
"""
import glob
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))


def ready(name: str) -> list[str]:
    return glob.glob(os.environ["WINEPREFIX"] + "/drive_c/users/*/Documents/Warcraft III/CustomMapData/" + name)


def main() -> None:
    folder, name = os.environ["STEP_SHOTS"], os.environ.get("STEP_READY", "step-ready.txt")
    seconds, count = float(os.environ.get("STEP_SECONDS", "3")), int(os.environ.get("STEP_COUNT", "1"))
    os.makedirs(folder, exist_ok=True)
    for path in ready(name):
        os.remove(path)
    spot, clicker, last = os.environ.get("STEP_CONTINUE"), None, 0.0
    if spot:
        from oww_clicks import Clicker
        clicker, spot = Clicker(os.environ["DISPLAY"]), tuple(int(v) for v in spot.split(","))
    while not ready(name):
        if clicker and time.monotonic() - last >= 2.0:
            clicker.click(1, *spot)
            last = time.monotonic()
        time.sleep(0.1)
    if clicker:
        clicker.close()
    start = time.monotonic()
    for step in range(count):
        time.sleep(max(0.0, start + (step + 0.5) * seconds - time.monotonic()))
        out = os.path.join(folder, f"step-{step:02d}.png")
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "x11grab", "-i", os.environ["DISPLAY"],
                        "-frames:v", "1", out], check=False)
        print(f"DRIVER {time.monotonic() - start:6.2f} step {step} {out}", flush=True)
    time.sleep(5.0)


if __name__ == "__main__":
    main()

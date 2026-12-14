#!/usr/bin/env python3
"""Driver for tools/parity/probes/cheat-johngalt.j, run as `tools/oww.py retail --driver`.

Waits for the probe's ready file (game second 2), then takes a frame of each selected building's command card in
every round and types whoisjohngalt into chat between the rounds (Enter, the code, Enter): round 0 runs with the
cheat off, round 1 on, round 2 off again. Frames go to $STEP_SHOTS as r<round>-<bla|bar|pea>.png.

    STEP_SHOTS=DIR python3 tools/oww.py retail johngalt.w3x --result johngalt.txt --fullscreen --size 1024x576 \\
        --driver "python3 tools/parity/probes/cheat-johngalt-driver.py"
"""
import ctypes
import glob
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", ".."))
import oww_clicks  # noqa: E402

READY = "johngalt-ready.txt"


def ready() -> list[str]:
    return glob.glob(os.environ["WINEPREFIX"] + "/drive_c/users/*/Documents/Warcraft III/CustomMapData/" + READY)


def press(clicker: oww_clicks.Clicker, name: str) -> None:
    x11, xtst = clicker.x11, clicker.xtst
    x11.XStringToKeysym.restype = ctypes.c_ulong
    x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
    xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
    code = x11.XKeysymToKeycode(clicker.dpy, x11.XStringToKeysym(name.encode()))
    for down in (1, 0):
        xtst.XTestFakeKeyEvent(clicker.dpy, code, down, 0)
        x11.XFlush(clicker.dpy)
        time.sleep(0.06)


def cheat(clicker: oww_clicks.Clicker) -> None:
    press(clicker, "Return")
    time.sleep(0.3)
    for ch in "whoisjohngalt":
        press(clicker, ch)
    time.sleep(0.2)
    press(clicker, "Return")


def main() -> None:
    folder = os.environ["STEP_SHOTS"]
    os.makedirs(folder, exist_ok=True)
    for path in ready():  # an earlier run's
        os.remove(path)
    while not ready():
        time.sleep(0.1)
    start, clicker = time.monotonic(), oww_clicks.Clicker(os.environ["DISPLAY"])

    def at(second: float) -> None:  # game second, from the ready file's second 2
        time.sleep(max(0.0, start + second - 2.0 - time.monotonic()))

    for r in range(3):
        for i, name in enumerate(("bla", "bar", "pea")):
            at(3.6 + 14 * r + i)
            out = os.path.join(folder, f"r{r}-{name}.png")
            subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "x11grab", "-i", os.environ["DISPLAY"],
                            "-frames:v", "1", out], check=False)
            print(f"DRIVER round {r} {out}", flush=True)
        if r < 2:
            at(9.0 + 14 * r)
            cheat(clicker)
            print(f"DRIVER cheat typed after round {r}", flush=True)
    time.sleep(40.0)


if __name__ == "__main__":
    main()

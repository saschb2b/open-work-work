#!/usr/bin/env python3
"""Frames of tools/parity/probes/dialog-heights.j's dialogs, run as `tools/oww.py retail --driver`.

A shown dialog pauses single player, so the probe cannot step on a timer: this waits for its ready file, then for
each dialog takes one frame of the run's own display and presses A, the first button's hotkey, which shows the next
one. The pointer is never moved (the probe's --clicks request parks it first).

    STEP_SHOTS=DIR STEP_COUNT=17 python3 tools/oww.py retail dialog.w3x --result dialog-heights.txt \\
        --clicks dialog-clicks.txt --fullscreen --size 1024x576 --driver "python3 tools/parity/probes/dialog-heights-driver.py"
"""
import ctypes
import glob
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", ".."))
import oww_clicks  # noqa: E402


def ready(name: str) -> list[str]:
    return glob.glob(os.environ["WINEPREFIX"] + "/drive_c/users/*/Documents/Warcraft III/CustomMapData/" + name)


def press(clicker: oww_clicks.Clicker, name: str) -> None:
    x11, xtst = clicker.x11, clicker.xtst
    x11.XStringToKeysym.restype = ctypes.c_ulong
    x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
    xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
    code = x11.XKeysymToKeycode(clicker.dpy, x11.XStringToKeysym(name.encode()))
    for down in (1, 0):
        xtst.XTestFakeKeyEvent(clicker.dpy, code, down, 0)
        x11.XFlush(clicker.dpy)
        time.sleep(0.1)


def main() -> None:
    folder, count = os.environ["STEP_SHOTS"], int(os.environ.get("STEP_COUNT", "17"))
    os.makedirs(folder, exist_ok=True)
    for path in ready("dialog-ready.txt"):  # an earlier run's
        os.remove(path)
    while not ready("dialog-ready.txt"):
        time.sleep(0.1)
    clicker = oww_clicks.Clicker(os.environ["DISPLAY"])
    for step in range(count):
        time.sleep(1.5)
        out = os.path.join(folder, f"step-{step:02d}.png")
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "x11grab", "-i", os.environ["DISPLAY"],
                        "-frames:v", "1", out], check=False)
        print(f"DRIVER step {step} {out}", flush=True)
        press(clicker, "a")
    time.sleep(5.0)


if __name__ == "__main__":
    main()

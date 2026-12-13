#!/usr/bin/env python3
"""Key presses for tools/parity/probes/arrow-keys.j (issue #865), run as `tools/oww.py retail --driver`.

Waits for the probe's arrow-ready.txt in the run's prefix, then presses arrow keys through XTest on the run's own
display ($DISPLAY, the run's Xvfb): taps, a held key, repeated key-downs and keys in an open chat box. Each phase is
printed with its time after ready, to line up with the probe's game-time rows.
"""
import ctypes
import glob
import os
import shutil
import subprocess
import sys
import time

KEYS = {"Left": 0xFF51, "Up": 0xFF52, "Right": 0xFF53, "Down": 0xFF54, "Return": 0xFF0D, "Escape": 0xFF1B}


def ready_files(name: str = "arrow-ready.txt") -> list[str]:
    return glob.glob(os.environ["WINEPREFIX"] + "/drive_c/users/*/Documents/Warcraft III/CustomMapData/" + name)


class Keys:
    """XTest key events on the run's display (never the desktop's)."""

    def __init__(self) -> None:
        self.x11, self.xtst = ctypes.CDLL("libX11.so.6"), ctypes.CDLL("libXtst.so.6")
        self.x11.XOpenDisplay.restype = ctypes.c_void_p
        self.x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
        self.x11.XFlush.argtypes = [ctypes.c_void_p]
        self.xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
        self.xtst.XTestFakeMotionEvent.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int,
                                                   ctypes.c_ulong]
        self.dpy = self.x11.XOpenDisplay(os.environ["DISPLAY"].encode())
        if not self.dpy:
            sys.exit("cannot open " + os.environ["DISPLAY"])

    def key(self, name: str, down: bool) -> None:
        self.xtst.XTestFakeKeyEvent(self.dpy, self.x11.XKeysymToKeycode(self.dpy, KEYS[name]), down, 0)
        self.x11.XFlush(self.dpy)

    def tap(self, name: str, hold: float = 0.2) -> None:
        self.key(name, True), time.sleep(hold), self.key(name, False), time.sleep(1.0)

    def center(self, x: int, y: int) -> None:
        self.xtst.XTestFakeMotionEvent(self.dpy, -1, x, y, 0)
        self.x11.XFlush(self.dpy)


def shot(name: str) -> None:
    """One frame of the run's display into $ARROW_SHOTS (a folder of the caller's), when it is set."""
    if os.environ.get("ARROW_SHOTS"):
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "x11grab", "-i", os.environ["DISPLAY"],
                        "-frames:v", "1", os.path.join(os.environ["ARROW_SHOTS"], name + ".png")], check=False)


def main() -> None:
    for path in ready_files() + ready_files("arrow-keys.txt") + ready_files("arrow-live.txt"):
        os.remove(path)
    while not ready_files():
        time.sleep(0.25)
    keys, start = Keys(), time.monotonic()
    phase = lambda text: print(f"DRIVER {time.monotonic() - start:6.2f} {text}", flush=True)
    keys.center(640, 360)
    time.sleep(2.0)
    for name in ("Left", "Right", "Down", "Up"):
        phase("tap " + name)
        keys.tap(name)
    phase("hold Left 2 s")
    keys.tap("Left", 2.0)
    phase("Right down 5 times, then up")
    for _ in range(5):
        keys.key("Right", True), time.sleep(0.1)
    keys.key("Right", False), time.sleep(1.0)
    shot("1-before-chat")
    phase("chat box: Return, Left, Up, Escape")
    keys.tap("Return", 0.1)
    shot("2-chat-open")
    keys.tap("Left")
    keys.tap("Up")
    keys.tap("Escape", 0.1)
    shot("3-chat-closed")
    phase("after chat: tap Down")
    keys.tap("Down")
    phase("done")
    # The run ends with the driver: wait for the probe's result (40 s of game time) so it is not cut short.
    for _ in range(240):
        if ready_files("arrow-keys.txt"):
            break
        time.sleep(0.25)
    time.sleep(5.0)  # the run's own poll copies the result; the run ends with the driver, so outlast that poll
    shot("4-end")
    for path in ready_files("arrow-live.txt"):
        if os.environ.get("ARROW_SHOTS"):
            shutil.copy(path, os.environ["ARROW_SHOTS"])


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Clicks a probe map asks for during a retail run: `tools/oww.py retail MAP --fullscreen --clicks NAME`
(docs/retail-measurement.md).

The map writes `Preload("CLICK <n> <button> <x> <y>")` lines and `PreloadGenEnd("NAME")`. Each poll of the run reads
that file and clicks every request numbered above the last one done, in order, through XTest on the run's own display:
button 1 is the left, 3 the right; x and y are screen pixels, which land 1:1 only in a fullscreen run. A player's
input the map cannot give itself (a right-click move of a selection, a drag) is measured this way.

Clicker is also the X input of `tools/oww.py retail --do` (tools/oww_input.py): pointer moves, buttons, keys and
typed text.
"""

from __future__ import annotations

import ctypes
import re
import time
from pathlib import Path

REQUEST = re.compile(r"CLICK (\d+) ([13]) (\d+) (\d+)")
HOLD_S = 0.05  # seconds between moving, pressing and releasing, so the game sees the pointer in place first


def requests(text: str, done: int) -> list[tuple[int, int, int, int]]:
    """The click requests (number, button, x, y) in text numbered above done, in their order."""
    seen = {int(m.group(1)): (int(m.group(2)), int(m.group(3)), int(m.group(4))) for m in REQUEST.finditer(text)}
    return [(n, *seen[n]) for n in sorted(seen) if n > done]


class Clicker:
    """XTest clicks on one X display (the run's Xvfb, never the desktop's)."""

    def __init__(self, display: str):
        self.x11, self.xtst = ctypes.CDLL("libX11.so.6"), ctypes.CDLL("libXtst.so.6")
        self.x11.XOpenDisplay.restype = ctypes.c_void_p
        self.dpy = self.x11.XOpenDisplay(display.encode())
        if not self.dpy:
            raise RuntimeError(f"clicks: cannot open display {display}")
        self.xtst.XTestFakeMotionEvent.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int,
                                                   ctypes.c_ulong]
        self.xtst.XTestFakeButtonEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
        self.xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
        self.x11.XStringToKeysym.restype = ctypes.c_ulong
        self.x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
        self.x11.XkbKeycodeToKeysym.argtypes = [ctypes.c_void_p, ctypes.c_ubyte, ctypes.c_int, ctypes.c_int]
        self.x11.XkbKeycodeToKeysym.restype = ctypes.c_ulong
        self.x11.XFlush.argtypes = self.x11.XCloseDisplay.argtypes = [ctypes.c_void_p]

    def move(self, x: int, y: int) -> None:
        self.xtst.XTestFakeMotionEvent(self.dpy, -1, x, y, 0)
        self.x11.XFlush(self.dpy)

    def button(self, button: int, down: bool) -> None:
        time.sleep(HOLD_S)
        self.xtst.XTestFakeButtonEvent(self.dpy, button, int(down), 0)
        self.x11.XFlush(self.dpy)

    def click(self, button: int, x: int, y: int) -> None:
        self.move(x, y)
        self.button(button, True)
        self.button(button, False)

    def keysym_key(self, keysym: int, down: bool) -> None:
        code = self.x11.XKeysymToKeycode(self.dpy, keysym)
        if not code:
            raise RuntimeError(f"clicks: no key for keysym {keysym:#x} on this display")
        self.xtst.XTestFakeKeyEvent(self.dpy, code, int(down), 0)
        self.x11.XFlush(self.dpy)
        time.sleep(HOLD_S)

    def key(self, name: str, down: bool) -> None:
        """A key by its X keysym name (Escape, Return, F9, a, Control_L) down or up."""
        self.keysym_key(self.x11.XStringToKeysym(name.encode()), down)

    def type(self, text: str) -> None:
        """Printable ASCII as keys: its keysyms are its code points; Shift where the key's first level is another."""
        for ch in text:
            if not " " <= ch <= "~":
                raise RuntimeError(f"clicks: cannot type {ch!r} (printable ASCII only)")
            code = self.x11.XKeysymToKeycode(self.dpy, ord(ch))
            shift = bool(code) and self.x11.XkbKeycodeToKeysym(self.dpy, code, 0, 0) != ord(ch)
            if shift:
                self.key("Shift_L", True)
            self.keysym_key(ord(ch), True)
            self.keysym_key(ord(ch), False)
            if shift:
                self.key("Shift_L", False)

    def close(self) -> None:
        self.x11.XCloseDisplay(self.dpy)


class Requests:
    """Polled by the run: clicks what the files ask for since the last poll, and counts the clicks done."""

    def __init__(self, files, click):
        self.files, self.click, self.done = files, click, 0

    def poll(self) -> None:
        for path in self.files():
            for n, button, x, y in requests(Path(path).read_text(encoding="utf-8", errors="replace"), self.done):
                self.click(button, x, y)
                self.done = n

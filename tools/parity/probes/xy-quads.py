#!/usr/bin/env python3
"""The map of tools/parity/probes/xy-quads.j: how a particle that lies flat (an XY quad) is turned (#2945).

    python3 tools/parity/probes/xy-quads.py build/parity/xy-quads.w3x

Each case is a model of one emitter of XY quads (node flag 0x100000). Its texture is an arrow whose tip is the top edge
(v 0), with a blue corner at the top right (u 1), so a picture from above shows how the quad is turned and whether it
is mirrored. The cases differ in the node's rotation, the speed and the latitude. The script shows each of them on
the origin of a Footman facing 90 degrees.
"""
import argparse
import importlib
import math
import os
from pathlib import Path
import struct
import sys
import typing

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
frame = importlib.import_module("portrait-frame")
shore = importlib.import_module("shore-waves")

XY_QUAD, LINE, MODEL_SPACE = 0x100000, 0x20000, 0x80000
HEAD, TAIL, BOTH = 0, 1, 2
SIZE = 64  # pixels, the arrow's texture


class Case(typing.NamedTuple):
    """Degrees turned about the node's own z, then about y (90 sends z, the way particles fly, to x), then about z."""
    roll: float = 0
    pitch: float = 0
    yaw: float = 0
    speed: float = 30
    latitude: float = 0
    rate: float = 0.35
    flags: int = XY_QUAD
    shape: int = HEAD
    gravity: float = 0


CASES = (
    Case(speed=0),                              # 0 upright and still
    Case(),                                     # 1 upright, flies up
    Case(yaw=45),                               # 2 the same, the node turned
    Case(pitch=90),                             # 3 flies along x
    Case(pitch=90, yaw=45),                     # 4 flies between x and y
    Case(roll=90, pitch=90),                    # 5 as 3, turned about its own axis
    Case(pitch=45),                             # 6 flies along x and up
    Case(pitch=90, speed=-30),                  # 7 flies along -x
    Case(pitch=90, speed=0),                    # 8 along x, still
    Case(pitch=90, speed=60, latitude=60, rate=2),   # 9 a fan along x
    Case(speed=60, latitude=90, rate=3),        # 10 a fountain
    Case(pitch=90, shape=TAIL),                 # 11 a tail
    Case(pitch=90, shape=BOTH),                 # 12 head and tail
    Case(pitch=90, flags=XY_QUAD | MODEL_SPACE),     # 13 in model space
    Case(pitch=90, speed=60, latitude=60, rate=2, flags=XY_QUAD | LINE),  # 14 a fan of a line emitter
    Case(pitch=90, flags=0),                    # 15 no XY quad: faces the camera
    Case(pitch=90, flags=0, shape=TAIL),        # 16 no XY quad, a tail
    Case(pitch=90, speed=60, latitude=20, rate=1, shape=TAIL),  # 17 a fan of tails
    Case(pitch=90, speed=60, latitude=40, rate=1.5, flags=XY_QUAD | MODEL_SPACE),  # 18 a fan in model space
    Case(speed=60, latitude=40, rate=1.5, flags=XY_QUAD | MODEL_SPACE),  # 19 a fountain in model space
    Case(pitch=45, speed=60, latitude=40, rate=1.5, flags=XY_QUAD | MODEL_SPACE),  # 20 a tipped one
    Case(pitch=90, flags=MODEL_SPACE),          # 21 in model space, no XY quad
    Case(latitude=1, rate=1),                   # 22 all but upright
    Case(pitch=90, gravity=40),                 # 23 falls
)


def turn(*steps: tuple[int, float]) -> tuple[float, ...]:
    """The quaternion (x, y, z, w) of rotations about an axis (0 x, 1 y, 2 z) by degrees, the first applied first."""
    out = (0.0, 0.0, 0.0, 1.0)
    for axis, degrees in steps:
        half = math.radians(degrees) / 2
        v = [0.0, 0.0, 0.0]
        v[axis] = math.sin(half)
        (ax, ay, az), aw, (bx, by, bz, bw) = v, math.cos(half), out
        out = (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
               aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)
    return out


def arrow() -> bytes:
    """A paletted BLP: a red arrow on nothing, its tip at the top, and a blue corner at the top right."""
    pixels, alpha = bytearray(SIZE * SIZE), bytearray(SIZE * SIZE)
    for y in range(SIZE):
        for x in range(SIZE):
            off = abs(x + 0.5 - SIZE / 2)
            tip = y < SIZE / 2 and off < y * 0.9
            shaft = y >= SIZE / 2 and off < 7
            corner = x >= SIZE - 16 and y < 16
            pixels[y * SIZE + x] = 2 if corner else 1
            alpha[y * SIZE + x] = 255 if tip or shaft or corner else 0
    palette = bytes((0, 0, 0, 0)) + bytes((0, 0, 255, 0)) + bytes((255, 0, 0, 0)) + bytes(253 * 4)  # BGRA
    head = b"BLP1" + struct.pack("<6I", 1, 8, SIZE, SIZE, 4, 0)
    return head + struct.pack("<32I", 156 + 1024, *(0,) * 15, SIZE * SIZE * 2, *(0,) * 15) + palette + pixels + alpha


def model(case: Case) -> bytes:
    tag, text = frame.tag, frame.text
    extent = struct.pack("<7f", 400, -300, -300, -300, 300, 300, 300)
    rotation = turn((2, case.roll), (1, case.pitch), (2, case.yaw))
    track = b"KGRT" + struct.pack("<IIi", 1, 0, -1) + struct.pack("<i4f", 0, *rotation)
    node = text("Arrow", 80) + struct.pack("<3I", 1, 0xffffffff, 0x1000 | 0x8000 | case.flags) + track
    node = struct.pack("<I", len(node) + 4) + node
    body = struct.pack("<8f", case.speed, 0, case.latitude, case.gravity, 2.5, case.rate, 0, 0)
    body += struct.pack("<4I", 0, 1, 1, case.shape) + struct.pack("<2f", 1.5, 0.5)
    body += struct.pack("<9f", *(1.0,) * 9) + bytes((255, 255, 255)) + struct.pack("<3f", *(45.0,) * 3)
    body += struct.pack("<12I", *(0, 0, 1) * 4) + struct.pack("<iIiI", 0, 0, 0, 0)
    bone = struct.pack("<I", 96) + text("Root", 80) + struct.pack("<3I", 0, 0xffffffff, 256) + struct.pack("<2i", -1, -1)
    return (b"MDLX" + tag("VERS", struct.pack("<I", 800)) +
            tag("MODL", text("xy-quad", 80) + bytes(260) + extent + struct.pack("<I", 150)) +
            tag("SEQS", text("Stand", 80) + struct.pack("<2IfIfI", 0, 3000, 0, 0, 0, 0) + extent) +
            tag("TEXS", struct.pack("<I", 0) + text("xyarrow.blp", 260) + struct.pack("<I", 0)) +
            tag("BONE", bone) + tag("PIVT", struct.pack("<6f", 0, 0, 0, 0, 0, 110)) +
            tag("PRE2", struct.pack("<I", len(node) + len(body) + 4) + node + body))


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("map", type=Path)
    args = ap.parse_args()
    files = {f"xy{n}.mdx": model(c) for n, c in enumerate(CASES)} | {"xyarrow.blp": arrow()}
    shore.pack(args.map, shore.HERE / "xy-quads.j", {}, files)
    print(args.map)


if __name__ == "__main__":
    main()

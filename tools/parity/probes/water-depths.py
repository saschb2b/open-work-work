#!/usr/bin/env python3
"""The map of input-water-depths.j: flat ground under ten water levels, wet in one row and dry in another (#3130).

    python3 tools/parity/probes/water-depths.py build/parity/water-depths.w3x [--deep]

Ten plates of two by four cells stand in a row from west to east, four cells apart from each other, on ground at 0.
Their vertices hold the water levels of LEVELS above that ground. In the north row they carry the W3E water flag, so
water draws there. In the south row they do not, as dry ground in most maps, which keeps a level too. Every other
vertex keeps a level far below the ground.

South of them is a beach (#3130): the ground falls from 0 at vertex row 20 by 50 a cell to -200, and the water stands
at -90 over every vertex from row 20 down. The flag is on those whose ground lies below the surface.

The pathing map stays that of the empty map, so every unit walks anywhere. --deep makes the beach's deep end deep water
there too, which only swimmers cross and where Naga submerge (input-created-water.j, #3213).
"""
import argparse
import importlib
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
shore = importlib.import_module("shore-waves")

LEVELS = (0, 10, 20, 40, 64, 90, 128, 180, 250, 350)  # world units the water stands above the ground
FIRST, PITCH = 10, 4  # vertex of the first plate's west edge, and vertices from one plate to the next
ROWS = {True: 33, False: 26}  # south edge of the wet and of the dry row
BELOW = -500  # world units; the level of every other vertex
BEACH = range(8, 21)  # vertex rows of the beach
SLOPE, SEA = 50, -90  # world units; the beach's fall per cell and the level of its water
DEEP = range(9, 16)  # vertex rows whose cells --deep makes deep water
DEEP_WATER = 0x0a  # pathing flags; neither walkable nor buildable, and without 0x40 (no water) ships and Naga swim
SURFACE = 0.7 * 128  # world units; Water.slk draws the surface this far below the level of the file


def vertex(x: int, y: int) -> tuple[float, float, bool]:
    """Ground, water level and water flag of a vertex."""
    if y in BEACH:
        ground = max(-200, -SLOPE * (BEACH[-1] - y))
        return ground, SEA, ground < SEA
    plate, step = divmod(x - FIRST, PITCH)
    if 0 <= plate < len(LEVELS) and step <= 2:
        for wet, south in ROWS.items():
            if south <= y <= south + 4:
                return 0, LEVELS[plate], wet
    return 0, BELOW, False


def terrain(data: bytes) -> bytes:
    out, at = bytearray(data), 13
    for _ in range(2):  # the ground and the cliff tile lists
        at += 4 + 4 * struct.unpack_from("<I", out, at)[0]
    width, height = struct.unpack_from("<2I", out, at)
    at += 16
    for y in range(height):
        for x in range(width):
            o = at + 7 * (y * width + x)
            ground, z, wet = vertex(x, y)
            edge = struct.unpack_from("<H", out, o + 2)[0] & 0x4000
            struct.pack_into("<2H", out, o, 0x2000 + 4 * ground, 0x2000 + round(4 * (z + SURFACE)) | edge)
            out[o + 4] = out[o + 4] & 0x0f | (shore.WATER if wet else 0)
            out[o + 6] = out[o + 6] & 0xf0 | 2
    return bytes(out)


def deep(data: bytes) -> bytes:
    """The pathing map (four by four squares a cell) with deep water in the rows of DEEP."""
    out = bytearray(data)
    width = struct.unpack_from("<I", out, 8)[0]
    first, last = 16 + DEEP.start * 4 * width, 16 + DEEP.stop * 4 * width
    out[first:last] = bytes([DEEP_WATER]) * (last - first)
    return bytes(out)


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("map", type=Path)
    ap.add_argument("--deep", action="store_true", help="deep water in the pathing map at the beach's deep end")
    args = ap.parse_args()
    shore.pack(args.map, None, {"war3map.w3e": terrain} | ({"war3map.wpm": deep} if args.deep else {}), {})
    print(args.map)


if __name__ == "__main__":
    main()

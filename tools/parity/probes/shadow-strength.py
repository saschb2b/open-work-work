#!/usr/bin/env python3
"""The map of input-shadow-strength.j: flat ground of one tile with patches of baked shadow (#3188).

    python3 tools/parity/probes/shadow-strength.py build/parity/shadow-strength.w3x
    python3 tools/parity/probes/shadow-strength.py --compare CLEAR.png SHADED.png X,Y...

war3map.shd holds one byte per 32 units. Four patches of two by two cells lie in a row north of the units, their bytes
PATCHES from west to east, so the pictures also show whether the game reads a byte as a strength or as on and off.

--compare divides the mean of 9x9 pixels round every X,Y of the second picture by that of the first one.
"""
import argparse
import importlib
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
shore = importlib.import_module("shore-waves")

PATCHES = (255, 128, 64, 1)  # bytes of war3map.shd
WEST, PITCH, SOUTH, SIDE = 28, 3, 35, 2  # cells; the first patch, from one to the next, their south edge and their side
CELLS = 4  # shadow bytes along a cell of the ground
STEP = 5  # bytes from one stripe to the next, so each falls on another place of a 16 byte piece
REACH = 4  # pixels round a point that --compare averages


def terrain(data: bytes) -> bytes:
    out, at = bytearray(data), 13
    for _ in range(2):  # the ground and the cliff tile lists
        at += 4 + 4 * struct.unpack_from("<I", out, at)[0]
    width, height = struct.unpack_from("<2I", out, at)
    at += 16
    for o in range(at, at + 7 * width * height, 7):
        struct.pack_into("<H", out, o, 0x2000)
        out[o + 4] &= 0x0f  # no water, ramp or blight
        out[o + 5] = 0  # one variation of the tile everywhere
        out[o + 6] = out[o + 6] & 0xf0 | 2
    return bytes(out)


def shadows(data: bytes) -> bytes:
    side = round(len(data) ** 0.5)
    out = bytearray(len(data))
    for n, byte in enumerate(PATCHES):
        west = (WEST + PITCH * n) * CELLS
        for y in range(SOUTH * CELLS, (SOUTH + SIDE) * CELLS):
            out[y * side + west:y * side + west + SIDE * CELLS] = bytes([byte]) * (SIDE * CELLS)
    return bytes(out)


def stripes(data: bytes) -> bytes:
    """Lines one byte wide, STEP bytes apart: upright ones in the south half of the picture, level ones in the north."""
    side = round(len(data) ** 0.5)
    out = bytearray(len(data))
    for y in range(side):
        for x in range(side):
            out[y * side + x] = 255 * (x % STEP == 0 if y < side // 2 else y % STEP == 0)
    return bytes(out)


def compare(clear: Path, shaded: Path, points: list[str]) -> None:
    from PIL import Image  # pylint: disable=import-outside-toplevel
    pictures = [Image.open(p).convert("RGB") for p in (clear, shaded)]
    for point in points:
        x, y = map(int, point.split(","))
        box = (x - REACH, y - REACH, x + REACH + 1, y + REACH + 1)
        sums = [sum(sum(p) for p in image.crop(box).getdata()) for image in pictures]
        print(f"{point}: {sums[1] / sums[0]:.3f}")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("map", type=Path, nargs="?")
    ap.add_argument("--plain", action="store_true", help="leave the baked shadows out")
    ap.add_argument("--stripes", action="store_true", help="single bytes in lines in place of the patches")
    ap.add_argument("--compare", nargs="+", metavar=("CLEAR SHADED", "X,Y"))
    args = ap.parse_args()
    if args.compare:
        compare(Path(args.compare[0]), Path(args.compare[1]), args.compare[2:])
        return
    if not args.map:
        ap.error("the map's file is missing")
    shore.pack(args.map, None, {"war3map.w3e": terrain, "war3map.shd": bytes if args.plain else stripes if args.stripes else shadows}, {})
    print(args.map)


if __name__ == "__main__":
    main()

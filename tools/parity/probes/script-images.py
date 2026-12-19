#!/usr/bin/env python3
"""The map of input-images.j: images and ubersplats a script makes, with art that shows which way up it lies (#3164).

    script-images.py DIR      DIR/script-images.w3x

The lake and the hills are those of splat-water.py. sign.blp has another colour in each quarter, red and green above, blue
and white below; white.blp is plain. Both are clear at the edge. In UberSplatData TSTP goes from red over green to blue
and TSTA from clear over full to clear, two seconds each, and TSTL stays green.
"""
import importlib
import os
from pathlib import Path
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
water = importlib.import_module("splat-water")
shore, splat, oww = water.shore, water.splat, water.oww

SIDE, EDGE = 64, 3  # pixels of the art and of its clear edge
STEP, LONG = 2.0, 600.0  # seconds
QUARTERS = ((255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 255))  # red, green, blue


def art(plain: bool) -> bytes:
    """A paletted BLP with eight bits of alpha and all its smaller levels."""
    body, offsets, sizes, start = b"", [], [], 28 + 128 + 1024
    for n in range(7):
        side, edge = SIDE >> n, (EDGE + (1 << n) - 1) >> n
        cells = [(x, y) for y in range(side) for x in range(side)]
        part = bytes(3 if plain else (x >= side / 2) + 2 * (y >= side / 2) for x, y in cells)
        part += bytes(255 * (edge <= x < side - edge and edge <= y < side - edge) for x, y in cells)
        offsets.append(start + len(body))
        sizes.append(len(part))
        body += part
    head = b"BLP1" + struct.pack("<6I", 1, 8, SIDE, SIDE, 4, 1) + struct.pack("<32I", *offsets, *(0,) * 9, *sizes, *(0,) * 9)
    return head + b"".join(bytes((b, g, r, 0)) for r, g, b in QUARTERS) + bytes(4 * 252) + body


def rows() -> list[dict]:
    own = {"Dir": "war3mapImported", "file": "white", "Scale": 60}
    out = [splat.row("TSTL", 0, (0, 255, 0, 255)) | own | {"BirthTime": 0, "PauseTime": LONG, "Decay": 1},
           splat.row("TSTP", 0, (0, 0, 0, 255)) | own | {"BirthTime": STEP, "PauseTime": STEP, "Decay": STEP},
           splat.row("TSTA", 0, (255, 255, 255, 0)) | own | {"BirthTime": STEP, "PauseTime": STEP, "Decay": STEP,
                                                            "Scale": 40, "MiddleA": 255}]
    for time, colour in zip(("Start", "Middle", "End"), QUARTERS):
        out[1] |= {f"{time}{c}": v for c, v in zip("RGB", colour)}
    return out


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    mpqtool, data = oww.ROOT / "build" / "bin" / f"mpqtool{oww.EXE}", oww.data_dir()
    name = "Splats\\UberSplatData.slk"
    table = splat.slk(shore.run(mpqtool, "-mpq", data / "War3x.mpq", "cat", name).decode("latin-1"), rows())
    target = Path(sys.argv[1]) / "script-images.w3x"
    shore.pack(target, None, {"war3map.w3e": water.terrain},
               {name: table, "war3mapImported\\sign.blp": art(False), "war3mapImported\\white.blp": art(True)})
    print(target)


if __name__ == "__main__":
    main()

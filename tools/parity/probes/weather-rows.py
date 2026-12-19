#!/usr/bin/env python3
"""How 1.29.2 draws a row of Weather.slk (#3163): a map on black ground with rows that change one column each.

    weather-rows.py DIR      DIR/weather-rows.w3x, for input-weather-rows.j

The map's own Weather.slk has the stock rows and the ones of ROWS, whose particles are white squares. Seen from
straight above they show where a particle goes (angx, angy, lati, long, var) and how large it is (scale, tail).
docs/games/warcraft-3/weather.md holds the result.
"""
import importlib
import os
from pathlib import Path
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
shore = importlib.import_module("shore-waves")
splat = importlib.import_module("splat-blend")
oww = shore.oww

BASE = {"name": "probe", "texDir": "war3mapImported", "texFile": "white", "alphaMode": 0, "useFog": 0, "height": 500,
        "angx": 0, "angy": 0, "emrate": 40, "lifespan": 2, "particles": 100, "veloc": -200, "accel": 0, "var": 0,
        "texr": 1, "texc": 1, "head": 1, "tail": 0, "taillen": 0, "lati": 0, "long": 180, "midTime": 0.5,
        "hUVStart": 0, "hUVMid": 0, "hUVEnd": 0, "tUVStart": 0, "tUVMid": 0, "tUVEnd": 0, "version": 0} | {
            f"{c}{t}": 255 for c in ("red", "green", "blue", "alpha") for t in ("Start", "Mid", "End")} | {
            f"scale{t}": 6 for t in ("Start", "Mid", "End")}
# A particle that shows only where it dies, 600 units from where it began:
LATE = {"alphaStart": 0, "alphaMid": 0, "midTime": 0.9, "angy": 90, "veloc": -300, "height": 10, "emrate": 200}
# What each row changes of BASE. With two more rows like LATE 1.29.2 knew no row of the map's table, each time; why is
# not known, so look for the squares before reading anything into a black picture.
ROWS = {
    "X000": {},
    "X001": {"angx": 40},
    "X002": {"angy": 40},
    "X003": {"angx": 40, "angy": 40},
    "X004": {"angx": -50, "angy": 50},
    "X005": {"lati": 60},
    "X006": {"lati": 60, "long": 0},
    "X007": {"lati": 60, "long": 90},
    "X008": {"emrate": 0.5, "veloc": 0, "height": 10} | {f"scale{t}": 100 for t in ("Start", "Mid", "End")},
    "X009": {"emrate": 1, "head": 0, "tail": 1, "taillen": 1, "angx": 90, "height": 10} | {
        f"scale{t}": 30 for t in ("Start", "Mid", "End")},
    "X00A": LATE,
    "X00B": LATE | {"var": 0.5},
    "X00C": LATE | {"accel": 100},
}


def picture(grey: int | None, flat: bool) -> bytes:
    """A paletted BLP of 256 by 16 in one grey, or as bright as its alpha. The alpha goes from 0 to 255 along the long
    side, or is 255. With all its smaller levels: without them 1.29.2 draws stripes."""
    lines = [bytes(255 if flat else min(255, (x << n) + (1 << n) // 2) for x in range(256 >> n)) * max(1, 16 >> n)
             for n in range(9)]
    start, sizes = 28 + 128 + 1024, [2 * len(line) for line in lines]
    offsets = [start + sum(sizes[:n]) for n in range(9)]
    head = b"BLP1" + struct.pack("<6I", 1, 8, 256, 16, 4, 1) + struct.pack("<32I", *offsets, *(0,) * 7, *sizes, *(0,) * 7)
    return head + b"".join(bytes((v if grey is None else grey,) * 3 + (0,)) for v in range(256)) + b"".join(n * 2 for n in lines)


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    target = Path(sys.argv[1]) / "weather-rows.w3x"
    tool = oww.ROOT / "build" / "bin" / f"mpqtool{oww.EXE}"
    stock = shore.run(tool, "-mpq", oww.data_dir() / "War3x.mpq", "cat", "TerrainArt\\Weather.slk").decode("latin-1")
    table = splat.slk(stock, [{"effectID": name} | BASE | own for name, own in ROWS.items()])
    black = {f"TerrainArt\\LordaeronSummer\\Lords_{n}.blp": shore.plain(0, 0, 0) for n in ("Dirt", "Grass")}
    shore.pack(target, None, {}, {"TerrainArt\\Weather.slk": table,
                                  "war3mapImported\\white.blp": picture(255, True)} | black)
    print(target)


if __name__ == "__main__":
    main()

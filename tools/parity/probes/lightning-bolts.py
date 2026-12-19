#!/usr/bin/env python3
"""How 1.29.2 builds a lightning bolt from its row of LightningData.slk (#3165): a map whose bolts carry a ruler.

    lightning-bolts.py DIR      DIR/lightning-bolts.w3x, for input-lightning-bolts.j
                                DIR/lightning-plain.w3x, for input-lightning-spells.j: every stock row draws a straight
                                white line, so a recording shows how bright a spell's bolt is and where it starts
                                DIR/lightning-plain4.w3x: the same with a Duration of 4 in every row

The map's own LightningData.slk has the stock rows and the ones of ROWS. Their texture counts up in red along the bolt
and in green across it, with the same blue everywhere, so each pixel of a picture says which texel it shows. The ground
is black. docs/games/warcraft-3/lightning.md holds the result.
"""
import importlib
import os
from pathlib import Path
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
shore = importlib.import_module("shore-waves")
splat = importlib.import_module("splat-blend")
oww = shore.oww

BASE = {"comment": "probe", "Dir": "war3mapImported", "file": "ruler", "AvgSegLen": 100, "Width": 50, "R": 255, "G": 255,
        "B": 255, "A": 255, "NoiseScale": 0, "TexCoordScale": 0.5, "Duration": 2, "version": 0}
# What each row changes of BASE:
ROWS = {
    "T000": {},
    "T001": {"Width": 100},
    "T002": {"AvgSegLen": 50},
    "T003": {"TexCoordScale": 1.0},
    "T004": {"TexCoordScale": -0.8},
    "T005": {"version": 1},
    "T006": {"Duration": 4},
    "T007": {"TexCoordScale": 0},
    "T100": {"NoiseScale": 0.05},
    "T101": {"NoiseScale": 0.2},
    "T102": {"NoiseScale": 0.2, "AvgSegLen": 50},
    "T103": {"NoiseScale": 0.2, "Width": 100},
    "T104": {"NoiseScale": 0.2, "version": 1},
    "T105": {"NoiseScale": 0.2, "TexCoordScale": 0},
    "T106": {"NoiseScale": 0.2, "Duration": 4},
    "T107": {"NoiseScale": 0.2, "AvgSegLen": 400},
    "T200": {"R": 128, "G": 64, "B": 255, "A": 255, "file": "white"},
    "T201": {"R": 255, "G": 255, "B": 255, "A": 128, "file": "white"},
    "T202": {"R": 255, "G": 255, "B": 255, "A": 0, "file": "white"},
    "T203": {"file": "half"},
} | {f"N00{n}": {"file": "white", "Width": 2, "NoiseScale": 0.2} | own for n, own in enumerate((  # thin lines: the bends
    {}, {"NoiseScale": 0.05}, {"AvgSegLen": 50}, {"AvgSegLen": 200}, {"NoiseScale": 0.4}, {"Duration": 4}, {"TexCoordScale": 0},
    {"TexCoordScale": 1.0}))} | {f"J00{n}": {"file": "white", "Width": 3, "NoiseScale": 0.2, "AvgSegLen": 2000} | own
                                 for n, own in enumerate((  # one joint, or two and three
    {}, {"NoiseScale": 0.1}, {"AvgSegLen": 600}, {"AvgSegLen": 250}))} | {
    "B000": {"file": "bands", "NoiseScale": 0.1, "AvgSegLen": 110, "TexCoordScale": 0}}  # 8 segments if 700 long
WIDE, HIGH = 32, 8  # texels of the ruler, a colour of the palette each


def ruler() -> bytes:
    """A paletted BLP of WIDE by HIGH pixels: red counts the columns, green the rows, blue is 128."""
    size, start = WIDE * HIGH, 28 + 128 + 1024
    head = b"BLP1" + struct.pack("<6I", 1, 8, WIDE, HIGH, 4, 0)
    head += struct.pack("<16I", start, *(0,) * 15) + struct.pack("<16I", 2 * size, *(0,) * 15)
    colours = b"".join(bytes((128, y * 255 // (HIGH - 1), x * 255 // (WIDE - 1), 0)) for y in range(HIGH) for x in range(WIDE))
    return head + colours + bytes(range(size)) + bytes((255,)) * size


def bands() -> bytes:
    """A paletted BLP of 256 by 32 pixels in eight bands of colour: a band for each segment of an eight-segment bolt."""
    wide, high, start = 256, 32, 28 + 128 + 1024
    head = b"BLP1" + struct.pack("<6I", 1, 8, wide, high, 4, 0)
    head += struct.pack("<16I", start, *(0,) * 15) + struct.pack("<16I", 2 * wide * high, *(0,) * 15)
    colours = b"".join(bytes((255 * (n & 1), 127 * (n >> 1 & 1) + 128 * (n >> 2 & 1), 255 - 128 * (n >> 2 & 1), 0)) for n in range(256))
    return head + colours + bytes(x // 32 for x in range(wide)) * high + bytes((255,)) * (wide * high)


def half() -> bytes:
    """A white BLP whose alpha is 128: whether a bolt reads the alpha of its picture."""
    white = shore.plain(255, 255, 255)
    return white[:-32 * 32] + bytes((128,)) * (32 * 32)


def plain(stock: str, duration: int) -> str:
    """The stock table with white, straight, thin bolts."""
    column, out = 0, []
    for line in stock.splitlines():
        found = re.search(r";X(\d+)", line) if line.startswith("C;") else None
        column = int(found.group(1)) if found else column
        new = {4: '"white"', 3: '"war3mapImported"', 6: "6", 11: "0", 13: str(duration)}.get(column)
        head = line.startswith("C;") and ";Y1;" in line
        started = out and out[-1][1]
        out.append((line, started or ";Y2" in line))
        if new and line.startswith("C;") and not head and out[-1][1]:
            out[-1] = (re.sub(r";K.*", lambda _: f";K{new}", line), True)
    return "\r\n".join(line for line, _ in out)


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    target = Path(sys.argv[1]) / "lightning-bolts.w3x"
    tool = oww.ROOT / "build" / "bin" / f"mpqtool{oww.EXE}"
    stock = shore.run(tool, "-mpq", oww.data_dir() / "War3x.mpq", "cat", "Splats\\LightningData.slk").decode("latin-1")
    table = splat.slk(stock, [{"Name": name} | BASE | own for name, own in ROWS.items()])
    black = {f"TerrainArt\\LordaeronSummer\\Lords_{n}.blp": shore.plain(0, 0, 0) for n in ("Dirt", "Grass")}
    shore.pack(target, None, {}, {"Splats\\LightningData.slk": table, "war3mapImported\\ruler.blp": ruler(),
                                  "war3mapImported\\white.blp": shore.plain(255, 255, 255),
                                  "war3mapImported\\half.blp": half(), "war3mapImported\\bands.blp": bands()} | black)
    print(target)
    for name, duration in (("lightning-plain.w3x", 2), ("lightning-plain4.w3x", 4)):
        shore.pack(target.with_name(name), None, {}, {"Splats\\LightningData.slk": plain(stock, duration).encode("latin-1"),
                                                      "war3mapImported\\white.blp": shore.plain(255, 255, 255)} | black)
        print(target.with_name(name))


if __name__ == "__main__":
    main()

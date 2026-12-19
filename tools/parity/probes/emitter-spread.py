#!/usr/bin/env python3
"""Where a PRE2 emitter sends its particles: the map of emitter-spread.j, and what its shots show (#2942).

    emitter-spread.py build MAP            the map
    emitter-spread.py measure SHOT...      per case the spread of the dots along x and y, over all the shots

Each case is one emitter of small white dots that fly 60 in their one second, above a black ground and seen from above.
They differ in the node's rotation, the latitude, the area they start from and the line emitter flag (0x20000).
docs/games/warcraft-3/mdx-materials.md holds the result.
"""
import importlib
import os
from pathlib import Path
import struct
import subprocess
import sys
import typing

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
frame = importlib.import_module("portrait-frame")
shore = importlib.import_module("shore-waves")
quads = importlib.import_module("xy-quads")

LINE = quads.LINE
HIGH, REACH = 100.0, 60.0  # above the ground, and how far a dot flies
COLUMNS, STEP = 6, 0.1215  # cases in a row, and from one to the next in heights of the picture
CELL = 20  # dots farther than this many world units from a neighbour count apart in the printed map


class Case(typing.NamedTuple):
    """Degrees turned about the node's z, then about y (90 sends z, the way particles fly, to x)."""
    latitude: float
    flags: int = 0
    pitch: float = 0
    roll: float = 0
    length: float = 0
    width: float = 0


CASES = (
    Case(180), Case(180, LINE), Case(60), Case(60, LINE), Case(20), Case(20, LINE),
    Case(180, 0, 90), Case(180, LINE, 90), Case(60, 0, 90), Case(60, LINE, 90), Case(20, 0, 90), Case(20, LINE, 90),
    Case(180, LINE, 90, 90), Case(60, LINE, 90, 90), Case(0, LINE, length=100), Case(0, LINE, width=100),
    Case(0, length=100), Case(0, width=100))


def white() -> bytes:
    """A paletted white BLP of 16 by 16 pixels with all its smaller levels: without them 1.29.2 draws no small dot."""
    levels = [2 * (16 >> n) ** 2 for n in range(5)]  # one byte of colour and one of alpha for a pixel
    start = 28 + 128 + 1024
    offsets = [start + sum(levels[:n]) for n in range(5)]
    head = b"BLP1" + struct.pack("<6I", 1, 8, 16, 16, 4, 1) + struct.pack("<32I", *offsets, *(0,) * 11, *levels, *(0,) * 11)
    return head + bytes((255, 255, 255, 0)) * 256 + b"".join(bytes(n // 2) + bytes((255,)) * (n // 2) for n in levels)


def model(case: Case) -> bytes:
    tag, text = frame.tag, frame.text
    extent = struct.pack("<7f", 200, -100, -100, 0, 100, 100, 200)
    rotation = quads.turn((2, case.roll), (1, case.pitch))
    track = b"KGRT" + struct.pack("<IIi", 1, 0, -1) + struct.pack("<i4f", 0, *rotation)
    node = text("Dots", 80) + struct.pack("<3I", 1, 0xffffffff, 0x1000 | 0x8000 | case.flags) + track
    node = struct.pack("<I", len(node) + 4) + node
    body = struct.pack("<8f", REACH, 0, case.latitude, 0, 1.0, 150.0, case.length, case.width)
    body += struct.pack("<4I", 1, 1, 1, 0) + struct.pack("<2f", 0, 0.5)
    body += struct.pack("<9f", *(1.0,) * 9) + bytes((255, 255, 255)) + struct.pack("<3f", *(2.0,) * 3)
    body += struct.pack("<12I", *(0, 0, 1) * 4) + struct.pack("<iIiI", 0, 0, 0, 0)
    bone = struct.pack("<I", 96) + text("Root", 80) + struct.pack("<3I", 0, 0xffffffff, 256) + struct.pack("<2i", -1, -1)
    return (b"MDLX" + tag("VERS", struct.pack("<I", 800)) +
            tag("MODL", text("emitter-spread", 80) + bytes(260) + extent + struct.pack("<I", 150)) +
            tag("SEQS", text("Stand", 80) + struct.pack("<2IfIfI", 0, 3000, 0, 0, 0, 0) + extent) +
            tag("TEXS", struct.pack("<I", 0) + text("war3mapImported\\white.blp", 260) + struct.pack("<I", 0)) +
            tag("BONE", bone) + tag("PIVT", struct.pack("<6f", 0, 0, 0, 0, 0, HIGH)) +
            tag("PRE2", struct.pack("<I", len(node) + len(body) + 4) + node + body))


def build(target: Path) -> None:
    layers = importlib.import_module("world-layers")
    files = {f"spread{i}.mdx": model(c) for i, c in enumerate(CASES)}
    files["war3mapImported\\white.blp"] = white()
    files |= {f"TerrainArt\\LordaeronSummer\\Lords_{tile}.blp": shore.plain(0, 0, 0) for tile in layers.GROUND}
    shore.pack(target, shore.HERE / "emitter-spread.j", {}, files)
    print(target)


def grey(path: str) -> tuple[int, int, bytes]:
    size = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "stream=width,height", "-of", "csv=p=0", path],
                          capture_output=True, text=True, check=True).stdout.strip().split(",")
    data = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", path, "-f", "rawvideo", "-pix_fmt", "gray", "-"],
                          capture_output=True, check=True).stdout
    return int(size[0]), int(size[1]), data


def measure(paths: list[str]) -> None:
    shots = [grey(p) for p in paths]
    width, height = shots[0][:2]
    unit = STEP * height / 160  # pixels in a world unit, about: the dots fly above the ground
    for i, case in enumerate(CASES):
        cx = width / 2 + (i % COLUMNS - (COLUMNS - 1) / 2) * STEP * height
        cy = (0.408 + (i // COLUMNS - 1) * STEP) * height
        half = STEP * height / 2
        cells: dict[tuple[int, int], int] = {}
        for _, _, data in shots:
            for y in range(int(cy - half), int(cy + half)):
                for x in range(int(cx - half), int(cx + half)):
                    if data[y * width + x] > 90:
                        at = (round((cy - y) / unit / CELL), round((x - cx) / unit / CELL))
                        cells[at] = cells.get(at, 0) + 1
        total = sum(cells.values()) or 1
        print(f"{i:2} {case}")
        for row in range(4, -5, -1):  # north at the top; percent of the lit pixels
            print("    " + " ".join(f"{100 * cells.get((row, c), 0) / total:4.0f}" for c in range(-4, 5)))


def main() -> None:
    if len(sys.argv) < 3 or sys.argv[1] not in ("build", "measure"):
        sys.exit(__doc__)
    build(Path(sys.argv[2])) if sys.argv[1] == "build" else measure(sys.argv[2:])


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""How bones that turn to the camera stand in 1.29.2 (#3145): a map of crosses made of six coloured cubes.

    billboard-axes.py DIR               DIR/billboard-axes.w3x, for input-billboard-axes.j
    billboard-axes.py SHOT SHOT         the cubes of one picture beside those of the other (retail and ours, one stage)

Each cross hangs on one bone, a cube at each end of the bone's axes (COLORS). Where the cubes stand on the screen tells how
the bone is turned. docs/games/warcraft-3/mdx-materials.md holds the result.
"""
import importlib
import itertools
import math
import os
from pathlib import Path
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
light = importlib.import_module("layer-light")
shore, text, tag = light.shore, light.text, light.tag

ARM, HALF, HIGH = 50.0, 7.0, 90.0  # a cube's distance from the pivot, half its side, the pivot's height
COLORS = {"+x": (255, 0, 0), "-x": (255, 255, 0), "+y": (0, 255, 0), "-y": (0, 255, 255), "+z": (0, 0, 255),
          "-z": (255, 0, 255)}
FLAGS = (0, 8, 16, 32, 64)  # none, the whole bone, about x, about y and about z only. A column each:
NONE, SKEW = ((1, 0, 0), 0), ((1, 2, 3), 50)  # an axis and degrees
OTHER, ONE = ((3, -1, 2), 70), (1, 1, 1)
# The bone's own turn and scale, its parent's turn and scale, which of the two has the flag. A row each:
ROWS = (
    ("still", NONE, ONE, None, ONE, "bone"),
    ("own turn about x", ((1, 0, 0), 30), ONE, None, ONE, "bone"),
    ("own turn, skew", SKEW, ONE, None, ONE, "bone"),
    ("parent about x", NONE, ONE, ((1, 0, 0), 40), ONE, "bone"),
    ("parent about z", NONE, ONE, ((0, 0, 1), 40), ONE, "bone"),
    ("parent, skew", NONE, ONE, SKEW, ONE, "bone"),
    ("both skew", SKEW, ONE, OTHER, ONE, "bone"),
    ("parent twice as large", NONE, ONE, ((0, 0, 1), 40), (2, 2, 2), "bone"),
    ("effect's yaw", NONE, ONE, None, ONE, "bone"),  # the scene turns these two
    ("effect's yaw, pitch and roll", NONE, ONE, None, ONE, "bone"),
    ("under such a bone", NONE, ONE, NONE, ONE, "parent"),
    ("under such a bone, both skew", SKEW, ONE, OTHER, ONE, "parent"),
    ("stretched, both skew", SKEW, (1, 0.5, 2), OTHER, ONE, "bone"),
)


def turned(name: str, node: int, parent: int, flags: int, turn: tuple, scale: tuple) -> bytes:
    axis, degrees = turn
    length, half = math.hypot(*axis), math.radians(degrees) / 2
    data = text(name, 80) + struct.pack("<3I", node, parent & 0xffffffff, 256 | flags)
    if degrees:
        quat = (*(a / length * math.sin(half) for a in axis), math.cos(half))
        data += b"KGRT" + struct.pack("<IIi", 1, 0, -1) + struct.pack("<i4f", 0, *quat)
    if scale != ONE:
        data += b"KGSC" + struct.pack("<IIi", 1, 0, -1) + struct.pack("<i3f", 0, *scale)
    return struct.pack("<I", len(data) + 4) + data + struct.pack("<2i", -1, -1)


def cube(center: tuple, half: tuple, material: int) -> bytes:
    corners = [tuple(c + s * h for c, s, h in zip(center, signs, half)) for signs in itertools.product((-1, 1), repeat=3)]
    sides = ((0, 1, 3, 2), (4, 5, 7, 6), (0, 1, 5, 4), (2, 3, 7, 6), (0, 2, 6, 4), (1, 3, 7, 5))
    faces = [side[n] for side in sides for n in (0, 1, 2, 0, 2, 3)]
    extent = struct.pack("<7f", 100, -100, -100, 0, 100, 100, 200)
    body = b"VRTX" + struct.pack("<I24f", 8, *(v for c in corners for v in c))
    body += b"NRMS" + struct.pack("<I24f", 8, *(0, 0, 1) * 8)
    body += b"PTYP" + struct.pack("<2I", 1, 4) + b"PCNT" + struct.pack("<2I", 1, 36)
    body += b"PVTX" + struct.pack("<I36H", 36, *faces) + b"GNDX" + struct.pack("<I8B", 8, *(0,) * 8)
    body += b"MTGC" + struct.pack("<2I", 1, 1) + b"MATS" + struct.pack("<2I", 1, 0)
    body += struct.pack("<3I", material, 0, 0) + extent + struct.pack("<I", 1) + extent
    body += b"UVAS" + struct.pack("<I", 1) + b"UVBS" + struct.pack("<I16f", 8, *(0.5,) * 16)
    return struct.pack("<I", len(body) + 4) + body


def layer(texture: int) -> bytes:
    data = struct.pack("<iI", 0, 0) + b"LAYS" + struct.pack("<I", 1)
    data += struct.pack("<IIIIiIf", 28, 0, light.UNSHADED | 16, texture, -1, 0, 1.0)
    return struct.pack("<I", len(data) + 4) + data


def model(flags: int, row: tuple) -> bytes:
    name, own, stretch, parent, scale, flagged = row
    bones = turned("Cross", 0, 1 if parent else -1, flags if flagged == "bone" else 0, own, stretch)
    if parent:
        bones += turned("Parent", 1, -1, flags if flagged == "parent" else 0, parent, scale)
    size = tuple(a * b for a, b in zip(stretch, scale))  # the corners are drawn smaller by it, so all crosses look as large
    ends = [tuple(sign * ARM / size[n] if n == axis else 0 for n in range(3)) for axis in range(3) for sign in (1, -1)]
    extent = struct.pack("<7f", 200, -100, -100, 0, 100, 100, 200)
    return b"MDLX" + b"".join((
        tag("VERS", struct.pack("<I", 800)),
        tag("MODL", text(f"billboard {flags} {name}", 80) + bytes(260) + extent + struct.pack("<I", 0)),
        tag("SEQS", text("Stand", 80) + struct.pack("<2IfIfI", 0, 1000, 0, 0, 0, 0) + extent),
        tag("MTLS", b"".join(map(layer, range(6)))),
        tag("TEXS", b"".join(struct.pack("<I", 0) + text(f"war3mapImported\\c{n}.blp", 260) + struct.pack("<I", 0)
                             for n in range(6))),
        tag("GEOS", b"".join(cube((x, y, z + HIGH), tuple(HALF / s for s in size), n) for n, (x, y, z) in enumerate(ends))),
        tag("GEOA", b"".join(struct.pack("<IfI3fI", 28, 1.0, 0, 1, 1, 1, n) for n in range(6))),
        tag("BONE", bones), tag("PIVT", struct.pack("<3f", 0, 0, HIGH) * (2 if parent else 1))))


def cubes(shot: str) -> dict[str, list[tuple[float, float, int]]]:
    """Each colour's blobs in a picture: middle and size in pixels."""
    from PIL import Image
    image = Image.open(shot).convert("RGB")
    (wide, high), pixels, found = image.size, image.load(), {}
    for name, color in COLORS.items():
        left = {(x, y) for x in range(wide) for y in range(high // 16, high * 7 // 10)  # without the bars of the HUD
                if all(abs(a - b) < 70 for a, b in zip(pixels[x, y], color))}
        blobs = []
        while left:
            todo, blob = [left.pop()], []
            while todo:
                x, y = todo.pop()
                blob.append((x, y))
                near = {(x + i, y + j) for i in (-1, 0, 1) for j in (-1, 0, 1)} & left
                left -= near
                todo += near
            if len(blob) > 20:  # chat text has smaller ones
                blobs.append((sum(x for x, _ in blob) / len(blob), sum(y for _, y in blob) / len(blob), len(blob)))
        found[name] = sorted(blobs)
    return found


def compare(first: str, second: str) -> None:
    one, two = cubes(first), cubes(second)
    for name in COLORS:
        far = {a[:2]: min((math.dist(a[:2], b[:2]) for b in two[name]), default=math.inf) for a in one[name]}
        lost = " ".join(f"({x:.0f}, {y:.0f})" for (x, y), d in far.items() if d >= 3)
        print(f"{name}: {len(one[name])} and {len(two[name])} cubes, {sum(d < 3 for d in far.values())} within 3 pixels {lost}")


def main() -> None:
    if len(sys.argv) == 3:
        return compare(*sys.argv[1:])
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    files = {f"bb{r}_{c}.mdx": model(flags, row) for r, row in enumerate(ROWS) for c, flags in enumerate(FLAGS)}
    files |= {f"war3mapImported\\c{n}.blp": shore.plain(*color) for n, color in enumerate(COLORS.values())}
    light.pack(Path(sys.argv[1]) / "billboard-axes.w3x", files)


if __name__ == "__main__":
    main()

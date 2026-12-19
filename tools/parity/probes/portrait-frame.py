#!/usr/bin/env python3
"""The models of tools/parity/probes/portrait-frame.j and the measuring of its shots (#2895).

    portrait-frame.py build DIR         p0.mdx to p6.mdx, one `CAMS` field of view each, and their textures
    portrait-frame.py measure SHOT...   the portrait's rectangle, its centre and the focal length, in pixels

Each model is a white square 100 before its camera and a green one behind that fills the view. The square is turned
by 4 degrees, so its pixel count gives its side to a tenth of a pixel. A map with empty console art (docs/games/
warcraft-3/unit-portraits.md#portrait-framing) shows the whole green rectangle: the viewport.
"""
import math
import os
import struct
import subprocess
import sys

FOVS = (20, 34.4, 50, 65, 80, 100, 120)  # degrees, the cameras' FieldOfView
DEPTH = 100.0  # world units from the camera to the white square
SHARE, HEIGHT = 0.6, 108.8  # this engine's framing before #2895 at 1024x768; only picks squares about 55 pixels wide


def side(fov: float) -> float:
    return 55.0 * DEPTH * math.tan(math.radians(fov * SHARE) / 2) / (HEIGHT / 2)


def tag(name: str, data: bytes) -> bytes:
    return name.encode() + struct.pack("<I", len(data)) + data


def text(value: str, size: int) -> bytes:
    return value.encode().ljust(size, b"\0")


def geoset(x: float, half: float, turn: float, material: int, middle: float = 0.0,
           moving: float | None = None) -> bytes:
    c, s = half * math.cos(turn), half * math.sin(turn)
    corners = ((-c + s, -s - c), (c + s, s - c), (c - s, s + c), (-c - s, -s + c))
    extent, sequence = (struct.pack("<7f", 5000, m - 5000, -5000, -5000, m + 5000, 5000, 5000)
                        for m in (middle, middle if moving is None else moving))
    body = b"VRTX" + struct.pack("<I12f", 4, *(v for y, z in corners for v in (x, y, z)))
    body += b"NRMS" + struct.pack("<I12f", 4, *(1.0, 0.0, 0.0) * 4)
    body += b"PTYP" + struct.pack("<2I", 1, 4) + b"PCNT" + struct.pack("<2I", 1, 12)
    body += b"PVTX" + struct.pack("<I12H", 12, 0, 1, 2, 0, 2, 3, 2, 1, 0, 3, 2, 0)
    body += b"GNDX" + struct.pack("<I4B", 4, 0, 0, 0, 0) + b"MTGC" + struct.pack("<2I", 1, 1)
    body += b"MATS" + struct.pack("<2I", 1, 0) + struct.pack("<3I", material, 0, 0) + extent
    body += struct.pack("<I", 2) + sequence * 2
    body += b"UVAS" + struct.pack("<I", 1) + b"UVBS" + struct.pack("<I8f", 4, *(0.5,) * 8)
    return struct.pack("<I", len(body) + 4) + body


def layer(texture: int, sides: int = 2) -> bytes:
    data = struct.pack("<IIIIiIf", 28, 0, 1 | (16 if sides == 2 else 0), texture, -1, 0, 1.0)  # opaque, unshaded
    data = struct.pack("<2I", 0, 0) + b"LAYS" + struct.pack("<I", 1) + data
    return struct.pack("<I", len(data) + 4) + data


def model(fov: float, sides: int = 2, wall: bool = True) -> bytes:
    """The square and the wall behind it. Each has faces both ways, so two-sided ones are drawn twice."""
    extent = struct.pack("<7f", 200, -100, -100, -100, 100, 100, 100)
    names = ("Stand", "Portrait")
    seqs = b"".join(text(n, 80) + struct.pack("<2IfIfI", i * 2000, i * 2000 + 1000, 0, 0, 0, 0) + extent
                    for i, n in enumerate(names))
    textures = b"".join(struct.pack("<I", 0) + text(f"war3mapImported\\{n}.blp", 260) + struct.pack("<I", 0)
                        for n in ("white", "green"))
    colors = b"".join(struct.pack("<If I3fI", 28, 1.0, 0, 1, 1, 1, i) for i in range(1 + wall))
    bone = struct.pack("<I", 96) + text("Root", 80) + struct.pack("<3I", 0, 0xffffffff, 256) + struct.pack("<2i", -1, -1)
    camera = text("Camera", 80) + struct.pack("<3f3f3f", DEPTH, 0, 0, math.radians(fov), 10000, 1, 0, 0, 0)
    return (b"MDLX" + tag("VERS", struct.pack("<I", 800)) +
            tag("MODL", text("portrait-frame", 80) + bytes(260) + extent + struct.pack("<I", 0)) +
            tag("SEQS", seqs) + tag("MTLS", layer(0, sides) + layer(1, sides)) + tag("TEXS", textures) +
            tag("GEOS", geoset(0, side(fov) / 2, math.radians(4), 0) + (geoset(-10, 4000, 0, 1) if wall else b"")) +
            tag("GEOA", colors) + tag("BONE", bone) + tag("PIVT", struct.pack("<3f", 0, 0, 0)) +
            tag("CAMS", struct.pack("<I", len(camera) + 4) + camera))


def blp(color: tuple[int, int, int, int]) -> bytes:
    """A BLP1 of 32 by 32 pixels in one palette color (RGBA)."""
    r, g, b, a = color
    size = 32 * 32
    start = 28 + 128 + 1024
    head = b"BLP1" + struct.pack("<6I", 1, 8, 32, 32, 4, 0)
    return (head + struct.pack("<16I", start, *(0,) * 15) + struct.pack("<16I", 2 * size, *(0,) * 15) +
            bytes((b, g, r, 0)) * 256 + bytes(size) + bytes((a,)) * size)


def measure(path: str, fov: float) -> str:
    probe = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "stream=width,height", "-of", "csv=p=0", path],
                           capture_output=True, text=True, check=True).stdout.strip().split(",")
    width, height = int(probe[0]), int(probe[1])
    data = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", path, "-f", "rawvideo", "-pix_fmt", "rgb24", "-"],
                          capture_output=True, check=True).stdout
    # The portrait lies between the minimap and the unit's name. Green or white fills its rows, unlike the texts' rows.
    left = (width - height * 4 // 3) // 2
    rows = {}
    for y in range(int(height * 0.78), height):
        line = [(x, *data[3 * (y * width + x):3 * (y * width + x) + 3])
                for x in range(left + int(height * 0.32), left + int(height * 0.51))]
        line = [p for p in line if p[2] > 128 and p[3] < p[2] + 40]
        if len(line) > height * 0.08:
            rows[y] = line
    # Red is the white square's share of a pixel: green has none. A JPEG shot's noise and its greyed outer edge stay out.
    points = [(x + 0.5, y + 0.5, r / 255) for y, line in rows.items() if min(rows) + 3 < y < max(rows) - 3
              for x, r, _, _ in line if r > 64 and line[0][0] + 3 < x < line[-1][0] - 3]
    area = sum(p[2] for p in points)
    if not area:
        return f"{os.path.basename(path)}: no square"
    cx, cy = (sum(p[i] * p[2] for p in points) / area for i in (0, 1))
    sx, sy = (math.sqrt(sum((p[i] - c) ** 2 * p[2] for p in points) / area) for i, c in ((0, cx), (1, cy)))
    x0, x1 = min(line[0][0] for line in rows.values()), max(line[-1][0] for line in rows.values()) + 1
    return (f"{os.path.basename(path)}: fov {fov:5.1f} focal {math.sqrt(area) * DEPTH / side(fov):7.2f} "
            f"wide/high {sx / sy:.3f} centre {cx:.1f},{cy:.1f} view {x0},{min(rows)} to {x1},{max(rows) + 1}")


def main() -> None:
    if len(sys.argv) < 3 or sys.argv[1] not in ("build", "measure"):
        sys.exit(__doc__)
    if sys.argv[1] == "build":
        for i, fov in enumerate(FOVS):
            with open(os.path.join(sys.argv[2], f"p{i}.mdx"), "wb") as out:
                out.write(model(fov))
        for name, color in (("white", (255, 255, 255, 255)), ("green", (0, 255, 0, 255)), ("clear", (0, 0, 0, 0))):
            with open(os.path.join(sys.argv[2], name + ".blp"), "wb") as out:
                out.write(blp(color))
        return
    for i, path in enumerate(sys.argv[2:]):
        print(measure(path, FOVS[i % len(FOVS)]))


if __name__ == "__main__":
    main()

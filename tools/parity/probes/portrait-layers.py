#!/usr/bin/env python3
"""Models for the draw order of a model's blended layers and particles on one priority plane (#2034).

    portrait-layers.py build SET DIR        p0.mdx to p6.mdx for the map of tools/parity/probes/portrait-frame.j
    portrait-layers.py measure SET SHOT...  the colour where a case's parts overlap, and their draw order

Each case is a few squares and stacks of particles that overlap before a portrait camera, all on plane 0. SETS holds
them: "modes" the filter modes at two depths, "keys" what a part's depth is taken from, "layers" squares alone,
"ties" equal depths, a square's own layers and emitters alone. docs/games/warcraft-3/mdx-materials.md holds the result.
"""
import importlib
import itertools
import math
import os
import struct
import subprocess
import sys
import typing

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
frame = importlib.import_module("portrait-frame")

BLEND, ADD = 2, 3  # layer filter modes; a PRE2 emitter's are 0 and 1
COLORS = {"red": (1.0, 0.0, 0.0), "green": (0.0, 1.0, 0.0), "blue": (0.0, 0.0, 1.0)}
COVER = 0.84  # what a Blend layer of alpha 0.6 covers: the square is drawn twice, once for each side


class Square(typing.NamedTuple):
    """A geoset whose corners lie at x 0. The camera is at x 100 and looks along -x."""
    color: str
    mode: int = BLEND
    extent: float = 0  # the middle of the geoset's extents along x
    second: tuple[str, int] | None = None  # the colour and filter mode of a second layer of its material
    moving: float | None = None  # the middle of its extents for each sequence, if other than `extent`


class Sparks(typing.NamedTuple):
    """A PRE2 emitter whose particles do not move."""
    color: str = "red"
    mode: int = BLEND
    at: tuple[float, float, float] = (20, 0, 0)  # its pivot
    spread: float = 0.01  # its length and width: particles start up to half of it away
    scale: float = 14  # half the side of a particle
    plane: int = 0  # its priority plane


class Case(typing.NamedTuple):
    name: str
    squares: tuple[Square, ...] = ()
    sparks: tuple[Sparks, ...] = ()
    pivot: float = 0  # the x of the pivot of the squares' bone


GREEN, GLOW = (Square("green"),), (Square("green", ADD),)
FAR = (-20, 0, 0)
SETS = {
    "modes": (
        Case("Blend layer, Blend particles nearer", GREEN, (Sparks(),)),
        Case("Blend layer, Blend particles farther", GREEN, (Sparks(at=FAR),)),
        Case("Blend layer, Additive particles nearer", GREEN, (Sparks(mode=ADD),)),
        Case("Blend layer, Additive particles farther", GREEN, (Sparks(mode=ADD, at=FAR),)),
        Case("Additive layer, Blend particles nearer", GLOW, (Sparks(),)),
        Case("Additive layer, Blend particles farther", GLOW, (Sparks(at=FAR),)),
        Case("Additive layer, Blend particles as far", GLOW, (Sparks(at=(0, 0, 0)),))),
    "keys": (
        Case("extents nearer than the emitter", (Square("green", extent=40),), (Sparks(),)),
        Case("bone pivot nearer than the emitter", GREEN, (Sparks(),), 40),
        Case("extents farther than the emitter", (Square("green", extent=-40),), (Sparks(at=FAR),)),
        Case("particles spread 40 round +20", GREEN, (Sparks(spread=80, scale=60),)),
        Case("particles spread 40 round -20", GREEN, (Sparks(at=FAR, spread=80, scale=60),)),
        Case("emitter less deep but more distant", GREEN, (Sparks(at=(5, 60, 0), scale=80),)),
        Case("only the sequences' extents nearer", (Square("green", moving=40),), (Sparks(),))),
    "layers": (
        Case("Blend and Blend, as far", (Square("green"), Square("blue"))),
        Case("Blend 40 nearer and Blend", (Square("green", extent=40), Square("blue"))),
        Case("Blend 1 nearer and Blend", (Square("green", extent=1), Square("blue"))),
        Case("Additive and Blend, as far", (Square("green", ADD), Square("blue"))),
        Case("Additive 40 farther and Blend", (Square("green", ADD, -40), Square("blue"))),
        Case("Blend and Additive, as far", (Square("green"), Square("blue", ADD))),
        Case("Blend and Additive 40 nearer", (Square("green"), Square("blue", ADD, 40)))),
    "ties": (
        Case("three Blend, as far", (Square("green"), Square("blue"), Square("red"))),
        Case("one material, Blend and Blend", (Square("green", second=("blue", BLEND)),)),
        Case("one material, Additive and Blend", (Square("green", ADD, second=("blue", BLEND)),)),
        Case("one material, Blend and Additive", (Square("green", second=("blue", ADD)),)),
        Case("emitters, the first nearer", (), (Sparks("green"), Sparks("red", at=FAR))),
        Case("emitters, the second nearer", (), (Sparks("green", at=FAR), Sparks("red"))),
        Case("emitters, as far", (), (Sparks("green"), Sparks("red")))),
}


def material(layers: list[tuple[str, int]]) -> bytes:
    data = struct.pack("<2I", 0, 0) + b"LAYS" + struct.pack("<I", len(layers))
    for color, mode in layers:  # unshaded and two-sided
        data += struct.pack("<IIIIiIf", 28, mode, 1 | 16, list(COLORS).index(color), -1, 0, 0.6 if mode == BLEND else 1.0)
    return struct.pack("<I", len(data) + 4) + data


def emitter(sparks: Sparks, node: int) -> bytes:
    head = struct.pack("<I", 96) + frame.text(f"Sparks{node}", 80) + struct.pack("<3I", node, 0xffffffff, 0x1000 | 0x8000)
    # Speed, variation, latitude, gravity, life, rate, size.
    body = struct.pack("<8f", 0, 0, 0, 0, 1.0, 40.0, sparks.spread, sparks.spread)
    body += struct.pack("<4I", 0 if sparks.mode == BLEND else 1, 1, 1, 0) + struct.pack("<2f", 0, 0.5)
    body += struct.pack("<9f", *COLORS[sparks.color] * 3) + bytes((200, 200, 200)) + struct.pack("<3f", *(sparks.scale,) * 3)
    body += struct.pack("<12I", *(0, 0, 1) * 4) + struct.pack("<iIiI", len(COLORS), 0, sparks.plane, 0)
    return struct.pack("<I", len(head) + len(body) + 4) + head + body


def model(case: Case) -> bytes:
    tag, text = frame.tag, frame.text
    extent = struct.pack("<7f", 200, -100, -100, -100, 100, 100, 100)
    seqs = b"".join(text(n, 80) + struct.pack("<2IfIfI", i * 4000, i * 4000 + 3000, 0, 0, 0, 0) + extent
                    for i, n in enumerate(("Stand", "Portrait")))
    textures = b"".join(struct.pack("<I", 0) + text(f"war3mapImported\\{n}.blp", 260) + struct.pack("<I", 0)
                        for n in (*COLORS, "white"))
    bone = struct.pack("<I", 96) + text("Root", 80) + struct.pack("<3I", 0, 0xffffffff, 256) + struct.pack("<2i", -1, -1)
    camera = text("Camera", 80) + struct.pack("<3f3f3f", frame.DEPTH, 0, 0, math.radians(34.4), 10000, 1, 0, 0, 0)
    chunks = tag("SEQS", seqs)
    if case.squares:
        chunks += tag("MTLS", b"".join(material([(s.color, s.mode), *([s.second] if s.second else [])]) for s in case.squares))
    chunks += tag("TEXS", textures)
    if case.squares:
        chunks += tag("GEOS", b"".join(frame.geoset(0, 16, 0, i, s.extent, s.moving) for i, s in enumerate(case.squares)))
        chunks += tag("GEOA", b"".join(struct.pack("<If I3fI", 28, 1.0, 0, 1, 1, 1, i) for i in range(len(case.squares))))
    chunks += tag("BONE", bone)
    chunks += tag("PIVT", struct.pack("<3f", case.pivot, 0, 0) + b"".join(struct.pack("<3f", *s.at) for s in case.sparks))
    if case.sparks:
        chunks += tag("PRE2", b"".join(emitter(s, i + 1) for i, s in enumerate(case.sparks)))
    return (b"MDLX" + tag("VERS", struct.pack("<I", 800)) +
            tag("MODL", text("portrait-layers", 80) + bytes(260) + extent + struct.pack("<I", 0)) + chunks +
            tag("CAMS", struct.pack("<I", len(camera) + 4) + camera))


def blended(parts: typing.Iterable[tuple[str, int, float]]) -> list[float]:
    out = [0.0, 0.0, 0.0]
    for color, mode, cover in parts:
        out = [min(1.0, o + c) if mode == ADD else o * (1 - cover) + c * cover for o, c in zip(out, COLORS[color])]
    return out


def measure(path: str, case: Case) -> str:
    size = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "stream=width,height", "-of", "csv=p=0", path],
                          capture_output=True, text=True, check=True).stdout.strip().split(",")
    width, height = int(size[0]), int(size[1])
    x, y = (width - height * 4 // 3) // 2 + round(0.252 * height / 0.6), round(0.5268 * height / 0.6)
    data = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", path, "-vf", f"crop=8:8:{x - 4}:{y - 4}", "-f",
                           "rawvideo", "-pix_fmt", "rgb24", "-"], capture_output=True, check=True).stdout
    shown = [sum(data[c::3]) // 64 for c in range(3)]
    parts = [(s.color, s.mode, COVER) for s in case.squares] + [(*s.second, COVER) for s in case.squares if s.second]
    parts += [(s.color, s.mode, 1.0) for s in case.sparks]
    # The order whose blend comes nearest to the shot. Two Additive parts would look the same in either order.
    order = min(itertools.permutations(parts), key=lambda o: sum(abs(255 * b - c) for b, c in zip(blended(o), shown)))
    return f"{os.path.basename(path)}: {case.name}: {tuple(shown)} {', then '.join(p[0] for p in order)}"


def main() -> None:
    if len(sys.argv) < 4 or sys.argv[1] not in ("build", "measure") or sys.argv[2] not in SETS:
        sys.exit(__doc__)
    if sys.argv[1] == "build":
        for name, color in COLORS.items():
            with open(os.path.join(sys.argv[3], name + ".blp"), "wb") as out:
                out.write(frame.blp((*(int(255 * c) for c in color), 255)))
    for i, case in enumerate(SETS[sys.argv[2]]):
        if sys.argv[1] == "build":
            with open(os.path.join(sys.argv[3], f"p{i}.mdx"), "wb") as out:
                out.write(model(case))
        elif i + 3 < len(sys.argv):
            print(measure(sys.argv[i + 3], case))


if __name__ == "__main__":
    main()

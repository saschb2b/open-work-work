#!/usr/bin/env python3
"""The draw order of blended layers and particles in the world view: the map of world-layers.j and its shots (#2942).

    world-layers.py build MAP          the map
    world-layers.py measure SHOT       for every place the colour where its parts overlap, and their draw order

The cases of portrait-layers.py, lying flat 100 above a black ground and seen from above, then places with two models
(is the order kept within a model or across all?) and faded solid layers.
docs/games/warcraft-3/mdx-materials.md holds the result.
"""
import importlib
import itertools
import os
from pathlib import Path
import struct
import subprocess
import sys
import typing

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
frame = importlib.import_module("portrait-frame")
shore = importlib.import_module("shore-waves")
layers = importlib.import_module("portrait-layers")
from_portrait, Square, Sparks = layers.SETS, layers.Square, layers.Sparks

SOLID, KEY, BLEND, ADD = 0, 1, layers.BLEND, layers.ADD
HIGH = 100.0  # above the ground, so that a part 40 farther from the camera is still above it
HALF, GROW = 40.0, 2.5  # half the side of a square here, and how much larger a particle is than in the portrait
COVER, FADED = 0.6, 0.5  # what a Blend layer and a solid layer of a half faded unit cover
COLUMNS, STEP = 10, 0.1215  # places in a row, and from one to the next in heights of the picture
LOOP = 20000  # ms, the stand; a ribbon's node crosses its place once in it
UNITS = ("Footman\\Footman", "Knight\\Knight", "Rifleman\\Rifleman", "MortarTeam\\MortarTeam")
GROUND = ("Dirt", "DirtRough", "DirtGrass", "Rock", "Grass", "GrassDark")


class Ribbon(typing.NamedTuple):
    """A strip that lies flat over the place from 10 to 18 seconds after its model is made."""
    color: str = "red"
    up: float = 0
    plane: int = 0  # its material's


class Model(typing.NamedTuple):
    squares: tuple = ()
    sparks: tuple = ()
    pivot: float = 0
    plane: int = 0  # the priority plane of its squares
    ribbon: Ribbon | None = None


class Place(typing.NamedTuple):
    name: str
    models: tuple[Model, ...]  # in the order the script makes them
    unit: bool = False  # a half faded unit instead of effects


def blend(color: str, up: float = 0) -> typing.Any:
    return Square(color, extent=up)


def solid(color: str, up: float = 0) -> typing.Any:
    return Square(color, SOLID, up)


def coated(base: int = SOLID, over: int = BLEND) -> typing.Any:
    """As most units' skin: a blended layer on a solid one of the same material, 40 nearer than its place."""
    return Square("green", base, 40, ("blue", over))


# The two cases of spread particles are out: an emitter spreads them along x and y, which is across this view.
PLACES = [Place(c.name, (Model(c.squares, c.sparks, c.pivot),)) for cases in from_portrait.values() for c in cases
          if "spread" not in c.name] + [
    Place("two models, the first 40 nearer", (Model((blend("blue", 40),)), Model((blend("green"),)))),
    Place("two models, the second 40 nearer", (Model((blend("green"),)), Model((blend("blue", 40),)))),
    Place("two models, as far", (Model((blend("green"),)), Model((blend("blue"),)))),
    Place("a model's layer between another's two",
          (Model((blend("green", -40), blend("blue", 40))), Model((blend("red"),)))),
    Place("a model's particles between another's two layers",
          (Model((blend("green", -40), blend("blue", 40))), Model((), (Sparks("red", at=(0, 0, 0)),)))),
    Place("a layer, another model's particles nearer", (Model((blend("green"),)), Model((), (Sparks(),)))),
    Place("a layer, another model's particles farther", (Model((blend("green"),)), Model((), (Sparks(at=(-20, 0, 0)),)))),
    Place("plane 1 farther, another model's plane 0 nearer",
          (Model((blend("green", -40),), plane=1), Model((blend("blue", 40),)))),
    Place("plane 1 nearer, another model's particles nearer still",
          (Model((blend("green"),), plane=1), Model((), (Sparks(),)))),
    Place("faded solid, the first 40 nearer", (Model((solid("blue", 40), solid("green"))),), True),
    Place("faded solid, the second 40 nearer", (Model((solid("green"), solid("blue", 40))),), True),
    Place("faded solid, the particles nearer", (Model((solid("green"),), (Sparks(),)),), True),
    Place("faded solid, the particles farther", (Model((solid("green"),), (Sparks(at=(-20, 0, 0)),)),), True),
    Place("Blend on solid 40 nearer, the particles 20", (Model((coated(),), (Sparks(),)),)),
    Place("Blend on alpha key 40 nearer, the particles 20", (Model((coated(KEY),), (Sparks(),)),)),
    Place("Additive on solid 40 nearer, the particles 20", (Model((coated(over=ADD),), (Sparks(),)),)),
    Place("Blend on solid 40 nearer, another model's layer", (Model((coated(),)), Model((blend("red"),)))),
    Place("ribbon 40 nearer than a layer", (Model((blend("green", -40),), ribbon=Ribbon()),)),
    Place("ribbon 40 farther than a layer", (Model((blend("green", 40),), ribbon=Ribbon()),)),
    Place("ribbon 20 nearer than particles", (Model((), (Sparks("green", at=(-20, 0, 0)),), ribbon=Ribbon()),)),
    Place("ribbon 20 farther than particles", (Model((), (Sparks("green", at=(20, 0, 0)),), ribbon=Ribbon()),)),
    Place("ribbon of plane 1 40 farther than a layer", (Model((blend("green", 40),), ribbon=Ribbon(plane=1)),)),
    Place("another model's ribbon 40 nearer", (Model((), ribbon=Ribbon()), Model((blend("green", -40),)))),
    Place("another model's ribbon 40 farther", (Model((), ribbon=Ribbon()), Model((blend("green", 40),)))),
    Place("plane -1, its particles of plane 0 farther", (Model((blend("green"),), (Sparks(at=(-20, 0, 0)),), plane=-1),)),
    Place("plane -1, its particles of plane 0 nearer", (Model((blend("green"),), (Sparks(),), plane=-1),)),
    Place("plane -1 40 nearer than another model's plane 0",
          (Model((blend("blue", 40),), plane=-1), Model((blend("green"),)))),
    Place("plane -1 40 farther than another model's plane 0",
          (Model((blend("blue", -40),), plane=-1), Model((blend("green"),)))),
    Place("plane -2 40 nearer than another model's plane -1",
          (Model((blend("blue", 40),), plane=-2), Model((blend("green"),), plane=-1))),
    Place("particles of plane -1 nearer than a layer", (Model((blend("green"),), (Sparks(plane=-1),)),)),
    Place("particles of plane -1 nearer than a layer of plane -1", (Model((blend("green"),), (Sparks(plane=-1),), plane=-1),)),
    Place("particles of plane 1 farther than a layer", (Model((blend("green"),), (Sparks(at=(-20, 0, 0), plane=1),)),)),
    Place("Blend and Additive of plane -1, its particles farther",
          (Model((coated(BLEND, ADD),), (Sparks(),), plane=-1),)),
    Place("plane -1, another model's particles farther",
          (Model((blend("green"),), plane=-1), Model((), (Sparks(at=(-20, 0, 0)),))))]
ASIDE = "emitter less deep but more distant"  # its emitter lies to the right, so it stands in the last column


def slots() -> list[Place]:
    """PLACES with the one that needs the last column there."""
    places, last = list(PLACES), COLUMNS - 1
    i = next(i for i, p in enumerate(places) if p.name == ASIDE)
    places[i], places[last] = places[last], places[i]
    return places


def material(square: typing.Any, plane: int, flags: int = 1) -> bytes:
    parts = [(square.color, square.mode), *([square.second] if square.second else [])]
    data = struct.pack("<iI", plane, 0) + b"LAYS" + struct.pack("<I", len(parts))
    for color, mode in parts:  # unshaded, one side
        alpha = COVER if mode == BLEND else 1.0
        data += struct.pack("<IIIIiIf", 28, mode, flags, list(layers.COLORS).index(color), -1, 0, alpha)
    return struct.pack("<I", len(data) + 4) + data


def geoset(index: int, square: typing.Any) -> bytes:
    """A flat square HIGH above the ground whose extents alone lie `square.extent` higher, as in the portrait."""
    corners = ((-HALF, -HALF), (HALF, -HALF), (HALF, HALF), (-HALF, HALF))
    extent, sequence = (struct.pack("<7f", 100, -HALF, -HALF, HIGH + up - 10, HALF, HALF, HIGH + up + 10)
                        for up in (square.extent, square.extent if square.moving is None else square.moving))
    body = b"VRTX" + struct.pack("<I12f", 4, *(v for x, y in corners for v in (x, y, HIGH)))
    body += b"NRMS" + struct.pack("<I12f", 4, *(0.0, 0.0, 1.0) * 4)
    body += b"PTYP" + struct.pack("<2I", 1, 4) + b"PCNT" + struct.pack("<2I", 1, 6)
    body += b"PVTX" + struct.pack("<I6H", 6, 0, 1, 2, 0, 2, 3)
    body += b"GNDX" + struct.pack("<I4B", 4, 0, 0, 0, 0) + b"MTGC" + struct.pack("<2I", 1, 1)
    body += b"MATS" + struct.pack("<2I", 1, 0) + struct.pack("<3I", index, 0, 0) + extent
    body += struct.pack("<I", 1) + sequence
    body += b"UVAS" + struct.pack("<I", 1) + b"UVBS" + struct.pack("<I8f", 4, *(0.5,) * 8)
    return struct.pack("<I", len(body) + 4) + body


def ribbon(r: Ribbon, node: int, skin: int) -> bytes:
    """The node moves from x -60 to 60 in one loop and leaves its strip, as wide as a square, for 8 seconds."""
    track = b"KGTR" + struct.pack("<IIi", 2, 1, -1) + struct.pack("<i3fi3f", 0, -60, 0, 0, LOOP, 60, 0, 0)
    head = frame.text("Ribbon", 80) + struct.pack("<3I", node, 0xffffffff, 0x4000) + track
    head = struct.pack("<I", len(head) + 4) + head
    body = struct.pack("<6ff", HALF, HALF, 1, 1, 1, 1, 8) + struct.pack("<5If", 0, 5, 1, 1, skin, 0)
    return struct.pack("<I", len(head) + len(body) + 4) + head + body


def model(m: Model) -> bytes:
    tag, text = frame.tag, frame.text
    extent = struct.pack("<7f", 200, -100, -100, 0, 100, 100, 200)
    colors = b"".join(struct.pack("<If I3fI", 28, 1.0, 0, 1, 1, 1, i) for i in range(len(m.squares)))
    bone = struct.pack("<I", 96) + text("Root", 80) + struct.pack("<3I", 0, 0xffffffff, 256) + struct.pack("<2i", -1, -1)
    textures = b"".join(struct.pack("<I", 0) + text(f"war3mapImported\\{n}.blp", 260) + struct.pack("<I", 0)
                        for n in (*layers.COLORS, "white"))  # the emitters' texture is the one after the colours
    pivots = struct.pack("<3f", 0, 0, HIGH + m.pivot) + b"".join(
        struct.pack("<3f", s.at[1], s.at[2], HIGH + s.at[0]) for s in m.sparks)
    skins = [material(s, m.plane) for s in m.squares]
    if m.ribbon:
        skins.append(material(blend(m.ribbon.color), m.ribbon.plane, 1 | 16))  # a strip may face down
        pivots += struct.pack("<3f", 0, 0, HIGH + m.ribbon.up)
    chunks = tag("SEQS", text("Stand", 80) + struct.pack("<2IfIfI", 0, LOOP, 0, 0, 0, 0) + extent)
    if skins:
        chunks += tag("MTLS", b"".join(skins))
    chunks += tag("TEXS", textures)
    if m.squares:
        chunks += tag("GEOS", b"".join(geoset(i, s) for i, s in enumerate(m.squares))) + tag("GEOA", colors)
    chunks += tag("BONE", bone) + tag("PIVT", pivots)
    if m.sparks:
        chunks += tag("PRE2", b"".join(layers.emitter(s if s.scale > 14 else s._replace(scale=14 * GROW), i + 1)
                                       for i, s in enumerate(m.sparks)))
    if m.ribbon:
        chunks += tag("RIBB", ribbon(m.ribbon, len(m.sparks) + 1, len(m.squares)))
    return (b"MDLX" + tag("VERS", struct.pack("<I", 800)) +
            tag("MODL", text("world-layers", 80) + bytes(260) + extent + struct.pack("<I", 0)) + chunks)


def backdrop() -> dict[str, bytes]:
    """The plain colours of the parts and a black ground."""
    files = {f"war3mapImported\\{n}.blp": shore.plain(*(int(255 * c) for c in rgb)) for n, rgb in layers.COLORS.items()}
    files["war3mapImported\\white.blp"] = shore.plain(255, 255, 255)
    return files | {f"TerrainArt\\LordaeronSummer\\Lords_{tile}.blp": shore.plain(0, 0, 0) for tile in GROUND}


def build(target: Path) -> None:
    places, script = slots(), shore.HERE / "world-layers.j"
    counts = "".join("U" if p.unit else str(len(p.models)) for p in places)
    if f'MODELS = "{counts}"' not in script.read_text(encoding="utf-8"):
        sys.exit(f'{script}: MODELS must be "{counts}"')
    files, units = backdrop(), iter(UNITS)
    for i, place in enumerate(places):
        for n, m in enumerate(place.models):
            files[f"Units\\Human\\{next(units)}.mdx" if place.unit else f"wl{i}_{n}.mdx"] = model(m)
    shore.pack(target, script, {}, files)
    print(target)


def blended(parts: typing.Iterable[tuple[str, int, float]]) -> list[float]:
    out = [0.0, 0.0, 0.0]
    for color, mode, cover in parts:
        out = [min(1.0, o + c) if mode == ADD else o * (1 - cover) + c * cover for o, c in zip(out, layers.COLORS[color])]
    return out


def colours(path: str, count: int, aside: float = 0) -> typing.Iterator[tuple[int, int, list[int]]]:
    """Where in the picture each of the first `count` places is, and the colour there, `aside` picture heights right."""
    probe = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "stream=width,height", "-of", "csv=p=0", path],
                           capture_output=True, text=True, check=True).stdout.strip().split(",")
    width, height = int(probe[0]), int(probe[1])
    data = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", path, "-f", "rawvideo", "-pix_fmt", "rgb24", "-"],
                          capture_output=True, check=True).stdout
    for i in range(count):  # the middle of the six rows is in the middle between the cinematic bars
        x = round(width / 2 + ((i % COLUMNS - (COLUMNS - 1) / 2) * STEP + aside) * height)
        y = round((0.408 + (i // COLUMNS - 2.5) * STEP) * height)
        near = [data[3 * (v * width + u):3 * (v * width + u) + 3] for v in range(y - 4, y + 4) for u in range(x - 4, x + 4)]
        yield x, y, [sum(p[c] for p in near) // 64 for c in range(3)]


def measure(path: str) -> None:
    places = slots()
    for i, (place, (x, y, shown)) in enumerate(zip(places, colours(path, len(places)))):
        parts = []
        for m in place.models:
            for s in m.squares:
                parts += [(s.color, s.mode, FADED if place.unit else 1.0 if s.mode < BLEND else COVER)]
                parts += [(*s.second, COVER)] if s.second else []
            # 1.29.2 draws a ribbon at its own alpha of 1, not at its material's.
            parts += [(s.color, s.mode, 1.0) for s in m.sparks] + ([(m.ribbon.color, BLEND, 1.0)] if m.ribbon else [])
        # The order whose blend comes nearest to the shot. Two Additive parts would look the same in either order.
        error = lambda o: sum(abs(255 * b - c) for b, c in zip(blended(o), shown))
        order = min(itertools.permutations(parts), key=error)
        print(f"{i:2} ({x},{y}) {place.name}: {tuple(shown)} {', then '.join(p[0] for p in order)} (off {error(order):.0f})")


def main() -> None:
    if len(sys.argv) != 3 or sys.argv[1] not in ("build", "measure"):
        sys.exit(__doc__)
    build(Path(sys.argv[2])) if sys.argv[1] == "build" else measure(sys.argv[2])


if __name__ == "__main__":
    main()

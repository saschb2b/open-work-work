#!/usr/bin/env python3
"""Whether the animation moves a part in the draw order of the world view (#2942): maps on world-layers.j's script.

    world-pivots.py build KIND MAP         the map
    world-pivots.py measure KIND SHOT      per lift and height whether the part draws over the square

KIND is what a track lifts: `own` the emitter's node, `parent` the bone it hangs from, `square` the square's bone,
`ribbon` a ribbon's node. Each place holds a green square that blends and red particles (or a red ribbon) HEIGHTS
nearer to the camera in the file, then one of them is lifted by LIFTS for good. If the lift counted, the change from
under to over would move with it from line to line. Shoot `ribbon` 14 to 16 seconds in, when the strip is over its
square.
docs/games/warcraft-3/mdx-materials.md holds the result.
"""
import importlib
import os
from pathlib import Path
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
world = importlib.import_module("world-layers")
frame, layers, shore = world.frame, world.layers, world.shore

KINDS = ("own", "parent", "square", "ribbon")
LIFTS = (-40, -20, -10, 0, 10, 20, 40)
HEIGHTS = (-50, -30, -20, -10, 10, 20, 30, 50)  # higher ones would move out of their place in the picture's corners
PLACES = [(lift, height) for lift in LIFTS for height in HEIGHTS]
NO_PARENT = 0xffffffff


def lifted(up: float) -> bytes:
    """A translation that holds `up` through the whole stand."""
    return b"KGTR" + struct.pack("<IIi", 2, 0, -1) + struct.pack("<i3fi3f", 0, 0, 0, up, world.LOOP, 0, 0, up)


def node(index: int, name: str, parent: int, flags: int, track: bytes) -> bytes:
    body = frame.text(name, 80) + struct.pack("<3I", index, parent, flags) + track
    return struct.pack("<I", len(body) + 4) + body


def part(kind: str, lift: float, height: float) -> bytes:
    """The chunk of the red part. Its node comes after the bones: 1.29.2 wants the ids in the order of the file."""
    if kind == "ribbon":  # it crosses its place as in world-layers.py, at the height of the lift
        still = struct.pack("<i3fi3f", 0, -60, 0, 0, world.LOOP, 60, 0, 0)
        strip = world.ribbon(world.Ribbon(), 2, 1)
        assert strip.count(still) == 1
        return frame.tag("RIBB", strip.replace(still, struct.pack("<i3fi3f", 0, -60, 0, lift, world.LOOP, 60, 0, lift)))
    body = layers.emitter(world.Sparks(at=(height, 0, 0), scale=14 * world.GROW), 2)[4:]
    body = body[struct.unpack_from("<I", body)[0]:]  # without its node
    head = node(2, "Sparks", 1, 0x1000 | 0x8000, lifted(lift) if kind == "own" else b"")
    return frame.tag("PRE2", struct.pack("<I", len(head) + len(body) + 4) + head + body)


def model(kind: str, lift: float, height: float) -> bytes:
    tag, text, square = frame.tag, frame.text, world.blend("green")
    extent = struct.pack("<7f", 200, -100, -100, 0, 100, 100, 200)
    skins = [world.material(square, 0)] + [world.material(world.blend("red"), 0, 1 | 16)] * (kind == "ribbon")
    bones = b"".join(node(i, name, NO_PARENT, 256, lifted(lift) if kind == name else b"") + struct.pack("<2i", -1, -1)
                     for i, name in enumerate(("square", "parent")))
    textures = b"".join(struct.pack("<I", 0) + text(f"war3mapImported\\{n}.blp", 260) + struct.pack("<I", 0)
                        for n in (*layers.COLORS, "white"))
    chunks = tag("SEQS", text("Stand", 80) + struct.pack("<2IfIfI", 0, world.LOOP, 0, 0, 0, 0) + extent)
    chunks += tag("MTLS", b"".join(skins)) + tag("TEXS", textures) + tag("GEOS", world.geoset(0, square))
    chunks += tag("GEOA", struct.pack("<If I3fI", 28, 1.0, 0, 1, 1, 1, 0)) + tag("BONE", bones)
    chunks += tag("PIVT", struct.pack("<9f", 0, 0, world.HIGH, 0, 0, world.HIGH, 0, 0, world.HIGH + height))
    return (b"MDLX" + tag("VERS", struct.pack("<I", 800)) +
            tag("MODL", text("world-pivots", 80) + bytes(260) + extent + struct.pack("<I", 0)) + chunks +
            part(kind, lift, height))


def build(kind: str, target: Path) -> None:
    source = (shore.HERE / "world-layers.j").read_text(encoding="utf-8")
    script = target.with_suffix(".j")
    script.parent.mkdir(parents=True, exist_ok=True)
    script.write_text(re.sub(r'MODELS = "\w+"', f'MODELS = "{"1" * len(PLACES)}"', source), encoding="utf-8", newline="\n")
    files = world.backdrop() | {f"wl{i}_0.mdx": model(kind, *place) for i, place in enumerate(PLACES)}
    shore.pack(target, script, {}, files)
    print(target)


def measure(kind: str, path: str) -> None:
    # The ribbon wanders over its square, so look for it across the square, which is 0.06 picture heights wide.
    asides = (-0.02, -0.01, 0, 0.01, 0.02) if kind == "ribbon" else (0,)
    red = [max(shown[0] for _, _, shown in place)
           for place in zip(*(world.colours(path, len(PLACES), aside) for aside in asides))]
    print(f"{kind}: O over the square, u under it, - not there\n  lift  " + " ".join(f"{h:4}" for h in HEIGHTS))
    for n, lift in enumerate(LIFTS):  # alone the red is 255; under the square, which covers 0.6, 102 is left of it
        line = red[n * len(HEIGHTS):(n + 1) * len(HEIGHTS)]
        print(f"  {lift:4}  " + " ".join(f"{'O' if r > 180 else 'u' if r > 50 else '-':>4}" for r in line))


def main() -> None:
    if len(sys.argv) != 4 or sys.argv[1] not in ("build", "measure") or sys.argv[2] not in KINDS:
        sys.exit(__doc__)
    build(sys.argv[2], Path(sys.argv[3])) if sys.argv[1] == "build" else measure(sys.argv[2], sys.argv[3])


if __name__ == "__main__":
    main()

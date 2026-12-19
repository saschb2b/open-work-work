#!/usr/bin/env python3
"""Which layers of a model the light of the world shades, and by which normal (#3105): a map of small squares.

    layer-light.py DIR      DIR/layer-light.w3x, for input-layer-light.j

Every place has an unshaded grey square on the ground and 50 above it a square of LIT with one filter mode (a row each)
and one kind of light (a column each). docs/games/warcraft-3/mdx-materials.md holds the result.
"""
import importlib
import math
import os
from pathlib import Path
import struct
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
frame = importlib.import_module("portrait-frame")
shore = importlib.import_module("shore-waves")
oww, text, tag = shore.oww, frame.text, frame.tag

MODES = ("None", "Transparent", "Blend", "Additive", "AddAlpha", "Modulate", "Modulate2x")
LIT, UNDER = 128, 64  # the greys of the square and of the one under it
HALF, LOW, HIGH = 40.0, 20.0, 70.0
UNSHADED, BILLBOARDED = 1, 8
ONE = (1, 1, 1)
# Name, layer flags, normal, the bone's flags. A billboarded square stands in y and z and turns to the camera.
KINDS = (
    ("unshaded", UNSHADED, (0, 0, 1), 0),
    ("up", 0, (0, 0, 1), 0),
    ("down", 0, (0, 0, -1), 0),
    ("east", 0, (1, 0, 0), 0),
    ("west", 0, (-1, 0, 0), 0),
    ("billboard x", 0, (1, 0, 0), BILLBOARDED),
    ("billboard z", 0, (0, 0, 1), BILLBOARDED),
    ("billboard unshaded", UNSHADED, (1, 0, 0), BILLBOARDED),
)
# The second field: squares of mode None whose scale and whose normal's length differ. The corners are drawn smaller by the
# scale, so all look as large. A column each:
SCALES = ((0.25,) * 3, (0.5,) * 3, (1,) * 3, (1.5,) * 3, (2,) * 3, (4,) * 3, (1, 1, 4), (4, 4, 1))
# Name, normal, the bone's flags, what is scaled. A row each:
SCALED = (
    ("bone", (0, 0, 1), 0, "bone"),
    ("bone, normal at 45 degrees", (0.7071, 0, 0.7071), 0, "bone"),
    ("billboarded bone", (1, 0, 0), BILLBOARDED, "bone"),
    ("effect", (0, 0, 1), 0, "effect"),  # BlzSetSpecialEffectScale in the scene
    ("normal's length", (0, 0, 1), 0, "normal"),
    ("parent bone", (0, 0, 1), 0, "parent"),
)
# The last row of that field: the square hangs on two bones, turned to both sides by so many degrees and scaled. Turned
# and averaged corners come closer in y; the corners are drawn wider for it.
PAIRS = ((0, 1, 1), (20, 1, 1), (40, 1, 1), (60, 1, 1), (75, 1, 1), (0, 1, 4), (0, 1, 0.5), (0, 4, 0.25))
# A ninth column: the square hangs on all of these scaled bones and is as large as their average makes it. A row each:
CROWDS = ((1, 1, 1, 3), (1, 1, 1, 1, 3), (1,) * 5 + (3,), (1,) * 6 + (3,), (1,) * 7 + (3,), (3, 1, 1, 1, 1), (1, 1, 1, 3, 1))
# The third field's rows: a mesh of so many groups, each on a bone of its own and scaled as SCALES.
GROUPS = (2, 3, 4, 5, 8, 16, 25)
# Its ninth and tenth columns, meshes of two groups: name, normal, scale, what is scaled. The fourth and fifth are scaled in the scene.
TWOS = (
    ("bones turned 60 degrees to both sides", (0, 0, 1), (60, 1, 1), "pair"),
    ("bones scaled 1 and 4", (0, 0, 1), (0, 1, 4), "pair"),
    ("bone (4, 4, 1), normal at 45 degrees", (0.7071, 0, 0.7071), (4, 4, 1), "groups"),
    ("effect 0.5", (0, 0, 1), (0.5,) * 3, "effect"),
    ("effect 4", (0, 0, 1), (4,) * 3, "effect"),
    ("normal's length", (0, 0, 1), (0.5,) * 3, "normal"),
    ("parent bone", (0, 0, 1), (0.5,) * 3, "parent"),
    ("up and east", (0.7071, 0, 0.7071), ONE, "groups"),
    ("up and west", (-0.7071, 0, 0.7071), ONE, "groups"),
    ("up and west, bone (4, 4, 1)", (-0.7071, 0, 0.7071), (4, 4, 1), "groups"),
    ("up and west, bone (1, 1, 4)", (-0.7071, 0, 0.7071), (1, 1, 4), "groups"),
    ("east", (1, 0, 0), ONE, "groups"),
    ("west", (-1, 0, 0), ONE, "groups"),
    ("down", (0, 0, -1), ONE, "groups"),
)


def geoset(normal: tuple, standing: bool, high: float, scale: tuple = ONE, bones: int = 1, groups: int = 1,
           by_group: bool = False) -> bytes:
    """A square on the average of `bones` bones, and smaller ones below it on the same (or a bone each) for other groups."""
    sides = ((-HALF, -HALF), (HALF, -HALF), (HALF, HALF), (-HALF, HALF))
    corners = [(0, a / scale[1], high + b / scale[2]) if standing else (a / scale[0], b / scale[1], high) for a, b in sides]
    for n in range(1, groups):
        corners += [(a / 2 / scale[0], b / 2 / scale[1], high - (10 + n / 2) / scale[2]) for a, b in sides]
    extent = struct.pack("<7f", 100, -HALF, -HALF, 0, HALF, HALF, 2 * HIGH)
    body = b"VRTX" + struct.pack(f"<I{12 * groups}f", 4 * groups, *(v for c in corners for v in c))
    body += b"NRMS" + struct.pack(f"<I{12 * groups}f", 4 * groups, *normal * 4 * groups)
    body += b"PTYP" + struct.pack("<2I", 1, 4) + b"PCNT" + struct.pack("<2I", 1, 6 * groups)
    body += b"PVTX" + struct.pack(f"<I{6 * groups}H", 6 * groups, *(4 * n + i for n in range(groups) for i in (0, 1, 2, 0, 2, 3)))
    body += b"GNDX" + struct.pack(f"<I{4 * groups}B", 4 * groups, *(n for n in range(groups) for _ in range(4)))
    body += b"MTGC" + struct.pack(f"<{1 + groups}I", groups, *[bones] * groups)
    nodes = [n if bones == 1 and by_group else b for n in range(groups) for b in range(bones)]
    body += b"MATS" + struct.pack(f"<{1 + len(nodes)}I", len(nodes), *nodes) + struct.pack("<3I", 0, 0, 0) + extent
    body += struct.pack("<I", 1) + extent
    body += b"UVAS" + struct.pack("<I", 1) + b"UVBS" + struct.pack(f"<I{8 * groups}f", 4 * groups, *(0.5,) * 8 * groups)
    return struct.pack("<I", len(body) + 4) + body


def material(mode: int, flags: int) -> bytes:
    data = struct.pack("<iI", 0, 0) + b"LAYS" + struct.pack("<I", 1)
    data += struct.pack("<IIIIiIf", 28, mode, flags | 16, 0, -1, 0, 1.0)  # both sides
    return struct.pack("<I", len(data) + 4) + data


def bone(name: str, node: int, parent: int, flags: int, scale: tuple, turn: float = 0) -> bytes:
    """A still bone, with a turn about x in degrees and a scale of one key each."""
    data = text(name, 80) + struct.pack("<3I", node, parent & 0xffffffff, 256 | flags)
    if turn:
        half = math.radians(turn) / 2
        data += b"KGRT" + struct.pack("<IIi", 1, 0, -1) + struct.pack("<i4f", 0, math.sin(half), 0, 0, math.cos(half))
    if scale != ONE:
        data += b"KGSC" + struct.pack("<IIi", 1, 0, -1) + struct.pack("<i3f", 0, *scale)
    return struct.pack("<I", len(data) + 4) + data + struct.pack("<2i", -1, -1)


def model(mode: int, kind: tuple, texture: str = "lit", high: float = HIGH, scale: tuple = ONE, by: str = "",
          groups: int = 1) -> bytes:
    """One square on one bone. With the lower square in the same model on a second bone 1.29.2 drew some at others' places."""
    _, flags, normal, turns = kind
    extent = struct.pack("<7f", 200, -100, -100, 0, 100, 100, 200)
    count, bones = 1, bone("Root", 0, 1 if by == "parent" else -1, turns, scale if by == "bone" else ONE)
    if by == "parent":
        bones += bone("Parent", 1, -1, 0, scale)
    if by == "normal":
        normal, scale = tuple(n * s for n, s in zip(normal, scale)), ONE
    if by == "effect":
        high = high / scale[2]
    if by == "pair":
        turn, first, second = scale
        count, bones = 2, bone("Left", 0, -1, 0, (first,) * 3, turn) + bone("Right", 1, -1, 0, (second,) * 3, -turn)
        size = (first + second) / 2
        scale = (size, size * math.cos(math.radians(turn)), size)
    if by == "crowd":
        count, bones = len(scale), b"".join(bone(f"Bone{n}", n, -1, 0, (s,) * 3) for n, s in enumerate(scale))
        scale = ONE
    if by == "groups":
        count, bones = groups, b"".join(bone(f"Bone{n}", n, -1, 0, scale) for n in range(groups))
    return b"MDLX" + b"".join((
        tag("VERS", struct.pack("<I", 800)),
        tag("MODL", text(f"layer-light {mode} {kind[0]}", 80) + bytes(260) + extent + struct.pack("<I", 0)),
        tag("SEQS", text("Stand", 80) + struct.pack("<2IfIfI", 0, 1000, 0, 0, 0, 0) + extent),
        tag("MTLS", material(mode, flags)),
        tag("TEXS", struct.pack("<I", 0) + text(f"war3mapImported\\{texture}.blp", 260) + struct.pack("<I", 0)),
        tag("GEOS", geoset(normal, turns != 0, high, scale, 1 if by == "groups" else count, groups, by == "groups")),
        tag("GEOA", struct.pack("<IfI3fI", 28, 1.0, 0, 1, 1, 1, 0)),
        tag("BONE", bones), tag("PIVT", struct.pack("<3f", 0, 0, high) * (2 if by == "parent" else count))))


def pack(target: Path, files: dict[str, bytes]) -> None:
    """An empty map with these files in it."""
    tools, data = oww.ROOT / "build" / "bin", oww.data_dir()
    maptool, mpqtool = tools / f"maptool{oww.EXE}", tools / f"mpqtool{oww.EXE}"
    stock = [a for name in ("War3.mpq", "War3x.mpq") for a in ("-data", data / name)]
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=oww.ROOT / "build") as work:
        empty, body, args = Path(work) / "empty.w3x", Path(work) / "body.mpq", []
        shore.run(maptool, "-newmap", *stock, "-save", empty)
        shore.run(maptool, "-jassgen", empty, *stock, "-save", empty)
        for name in shore.run(mpqtool, "-mpq", empty, "cat", "(listfile)").decode().split():
            if name != "(listfile)":
                files[name] = shore.run(mpqtool, "-mpq", empty, "cat", name)
        for n, (name, content) in enumerate(files.items()):
            (Path(work) / str(n)).write_bytes(content)
            args += [Path(work) / str(n), name]
        shore.run(mpqtool, "-mpq", body, "pack", *args)
        target.write_bytes(empty.read_bytes()[:shore.MAP_HEADER] + body.read_bytes())
    print(target)


def build(out: Path) -> None:
    files = {f"ll{m}_{k}.mdx": model(m, kind) for m in range(len(MODES)) for k, kind in enumerate(KINDS)}
    files["under.mdx"] = model(0, KINDS[0], "under", LOW)
    files |= {f"ls{r}_{c}.mdx": model(0, (name, 0, normal, turns), scale=scale, by=by)
              for r, (name, normal, turns, by) in enumerate(SCALED) for c, scale in enumerate(SCALES)}
    files |= {f"ls{len(SCALED)}_{c}.mdx": model(0, KINDS[1], scale=pair, by="pair") for c, pair in enumerate(PAIRS)}
    files |= {f"ls{r}_8.mdx": model(0, KINDS[1], scale=crowd, by="crowd") for r, crowd in enumerate(CROWDS)}
    files |= {f"lg{r}_{c}.mdx": model(0, KINDS[1], scale=scale, by="groups", groups=groups)
              for r, groups in enumerate(GROUPS) for c, scale in enumerate(SCALES)}
    files |= {f"lg{r % 7}_{8 + r // 7}.mdx": model(0, (name, 0, normal, 0), scale=scale, by=by, groups=2)
              for r, (name, normal, scale, by) in enumerate(TWOS)}
    files |= {"war3mapImported\\under.blp": shore.plain(*(UNDER,) * 3), "war3mapImported\\lit.blp": shore.plain(*(LIT,) * 3)}
    pack(out / "layer-light.w3x", files)


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    build(Path(sys.argv[1]))


if __name__ == "__main__":
    main()

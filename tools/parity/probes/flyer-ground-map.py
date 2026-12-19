"""#3118: a flat 64-cell melee map with single raised vertices, the ground for input-flyer-ground.j, which reads how high
1.29.2 lets a flyer stand over and around them.

    python3 tools/parity/probes/flyer-ground-map.py build/flyg
    python3 tools/parity/probes/input-probe.py tools/parity/probes/input-flyer-ground.j \\
        tools/parity/probes/input-flyer-ground.txt --stock "$PWD/build/flyg/flyg.w3x" --size 1024x768

Like camera-height-bump.py, with 256-unit bumps at vertices (16 + p, 8 + 16 * p) for p = 0 to 3, so that every
offset to a 512-unit block comes up, one at (29, 41), a 4-cell wide plateau of 256 from x = 40 to 44, y = 8 to 56, and
two pools whose water stands 128 over the flat ground: x = 52 to 60, y = 24 to 40, and x = 53 to 61, y = 46 to 58. From
x = 26 to 32, y = 20 to 28 the ground is dry but its vertices keep that water level, as dry land in most maps does.
"""
import os
import struct
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
import oww  # noqa: E402

OUT = sys.argv[1]
MAPTOOL, MPQTOOL = (str(oww.ROOT / "build" / "bin" / (name + oww.EXE)) for name in ("maptool", "mpqtool"))
DATA = ["-data", str(oww.data_dir() / "War3.mpq"), "-data", str(oww.data_dir() / "War3x.mpq")]
RISE = 256  # world units
WATER = 128  # world units; the file counts it from 0.7 of a cell higher


def run(*args: str) -> bytes:
    return subprocess.run(args, check=True, capture_output=True, env=oww.tool_env()).stdout


def path(name: str) -> str:
    return os.path.join(OUT, name)


def cat(mpq: str, name: str) -> bytes:
    return run(MPQTOOL, "-mpq", mpq, "cat", name)


def raised(x: int, y: int) -> bool:
    return (x, y) in {(16 + p, 8 + 16 * p) for p in range(4)} | {(29, 41)} or (40 <= x <= 44 and 8 <= y <= 56)


os.makedirs(path("x"), exist_ok=True)
run(MAPTOOL, "-newmap", *DATA, "-save", path("new.w3x"))
run(MAPTOOL, "-jassgen", path("new.w3x"), *DATA, "-save", path("gen.w3x"))
w3e = bytearray(cat(path("gen.w3x"), "war3map.w3e"))
at = 4 + 4 + 1 + 4
for _ in range(2):  # ground tiles, cliff tiles
    at += 4 + 4 * struct.unpack_from("<i", w3e, at)[0]
W, H, left, bottom = struct.unpack_from("<iiff", w3e, at)
at += 16
for y in range(H):
    for x in range(W):
        o = at + 7 * (y * W + x)
        struct.pack_into("<h", w3e, o, 0x2000 + (4 * RISE if raised(x, y) else 0))
        wet = (52 <= x <= 60 and 24 <= y <= 40) or (53 <= x <= 61 and 46 <= y <= 58)
        level = wet or (26 <= x <= 32 and 20 <= y <= 28)
        struct.pack_into("<h", w3e, o + 2, 0x2000 + (round(4 * (WATER + 0.7 * 128)) if level else -2000))
        w3e[o + 4] = (w3e[o + 4] & 0x0F) | (0x40 if wet else 0)
        w3e[o + 6] = (w3e[o + 6] & 0xF0) | 2
pack = []
for name in cat(path("gen.w3x"), "(listfile)").decode().split():
    if name == "(listfile)":
        continue  # mpqtool pack writes its own
    with open(path("x/" + name), "wb") as f:
        f.write(bytes(w3e) if name == "war3map.w3e" else cat(path("gen.w3x"), name))
    pack += [path("x/" + name), name]
run(MPQTOOL, "-mpq", path("body.mpq"), "pack", *pack)
with open(path("flyg.w3x"), "wb") as f:
    f.write(open(path("gen.w3x"), "rb").read(512) + open(path("body.mpq"), "rb").read())
print(path("flyg.w3x"), W, H, left, bottom)

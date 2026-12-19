#!/usr/bin/env python3
"""The map of tools/parity/probes/shore-waves.j: lakes whose shores are straight lines and square corners (#2945).

    python3 tools/parity/probes/shore-waves.py build/parity/shore-waves.w3x

builds an empty Lordaeron Summer map, gives it the lakes below, turns the map's wave flags on and packs the probe's
script. With --marks the foam is plain green and the splash plain magenta, to count and to place them. --rarity changes
how rare the straight shore's second stand is, the one that splashes (3 in the stock model). The two lakes have an
island, so every one of the four straight shores, bays and headlands is there:

    middle  a beach: the shore falls to 100 below the surface within one cell
    north   the same outline as a cliff shore, 38 deep, as the stock maps have them
    south   four small ponds 20, 24, 26 and 32 deep, around the depth from which a corner counts as deep
"""
import argparse
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1]))
import oww  # noqa: E402

SURFACE = -89.6  # world units; a vertex's water level 0x2000 with Water.slk's height of -0.7
BEACH = -70.0  # world units; the wet ring around the deep water, just above the surface
WATER = 0x40  # vertex flag: the cells around it draw water
PONDS = (20.0, 24.0, 26.0, 32.0)  # world units below the surface; a corner is deep from 25
SHORELINE = "Doodads\\LordaeronSummer\\Water\\Shoreline\\Shoreline0.mdx"
MAP_HEADER = 512  # bytes before the archive of a map
WAVES = 0x0800 | 0x1000  # war3map.w3i flags: waves on cliff and on rolling shores


def lake(i: int, j: int, middle: int) -> bool:
    """Whether vertex i, j (0, 0 the map's middle) is open water: 17 by 11 vertices around an island of 5 by 3."""
    return abs(i) <= 8 and abs(j - middle) <= 5 and not (abs(i) <= 2 and abs(j - middle) <= 1)


def pond(i: int, j: int) -> float | None:
    return next((d for n, d in enumerate(PONDS) if abs(i - (n * 7 - 10)) <= 2 and abs(j + 16) <= 2), None)


def near(test, i: int, j: int) -> bool:
    return any(test(i + x, j + y) for x in (-1, 0, 1) for y in (-1, 0, 1))


def vertex(i: int, j: int) -> tuple[float, bool, int]:
    """Height, water flag and cliff layer of a vertex."""
    if lake(i, j, 0):
        return SURFACE - 100.0, True, 2
    if pond(i, j) is not None:
        return SURFACE - pond(i, j), True, 2
    if near(lambda a, b: lake(a, b, 0) or pond(a, b) is not None, i, j):
        return BEACH, True, 2
    if lake(i, j, 16):
        return 0.0, True, 1
    return 0.0, False, 2


def terrain(data: bytes) -> bytes:
    out, at = bytearray(data), 13
    for _ in range(2):  # the ground and the cliff tile lists
        at += 4 + 4 * struct.unpack_from("<I", out, at)[0]
    width, height = struct.unpack_from("<2I", out, at)
    at += 16
    for y in range(height):
        for x in range(width):
            z, wet, layer = vertex(x - width // 2, y - height // 2)
            o = at + 7 * (y * width + x)
            struct.pack_into("<H", out, o, round(0x2000 + z * 4))
            out[o + 4] = out[o + 4] & 0x8f | (WATER if wet else 0)  # no ramp, blight or water of the empty map's
            out[o + 6] = out[o + 6] & 0xf0 | layer
    return bytes(out)


def info(data: bytes) -> bytes:
    out, at = bytearray(data), 12
    for _ in range(4):  # name, author, description, recommended players
        at = out.index(0, at) + 1
    at += 8 * 4 + 4 * 4 + 2 * 4  # camera bounds, margins, playable size
    struct.pack_into("<I", out, at, struct.unpack_from("<I", out, at)[0] | WAVES)
    return bytes(out)


def plain(r: int, g: int, b: int) -> bytes:
    """A paletted BLP of 32 by 32 pixels in one colour."""
    size, start = 32 * 32, 28 + 128 + 1024
    head = b"BLP1" + struct.pack("<6I", 1, 8, 32, 32, 4, 0)
    head += struct.pack("<16I", start, *(0,) * 15) + struct.pack("<16I", 2 * size, *(0,) * 15)
    return head + bytes((b, g, r, 0)) * 256 + bytes(size) + bytes((255,)) * size


def rarer(model: bytes, rarity: float) -> bytes:
    """The model with another rarity for its second sequence."""
    out, at = bytearray(model), model.index(b"SEQS") + 8 + 132
    struct.pack_into("<f", out, at + 96, rarity)
    return bytes(out)


def run(*args: object) -> bytes:
    done = subprocess.run([str(a) for a in args], capture_output=True, check=False, env=oww.tool_env())
    if done.returncode:
        sys.exit(f"{args[0]} failed: {(done.stdout + done.stderr).decode(errors='replace')}")
    return done.stdout


def pack(target: Path, script: Path | None, change: dict, extra: dict[str, bytes]) -> None:
    """A new empty Lordaeron Summer map with this script (or the one of an untouched map), files of it passed through `change` and `extra` ones added.

    A .w3m is a Reign of Chaos map, anything else The Frozen Throne's."""
    data, tools = oww.data_dir(), oww.ROOT / "build" / "bin"
    maptool, mpqtool = tools / f"maptool{oww.EXE}", tools / f"mpqtool{oww.EXE}"
    stock = [a for name in ("War3.mpq", "War3x.mpq", "War3xLocal.mpq") for a in ("-data", data / name)]
    with tempfile.TemporaryDirectory(dir=oww.ROOT / "build") as work:
        empty, body = Path(work) / f"empty{target.suffix}", Path(work) / "body.mpq"
        run(maptool, "-newmap", *stock, "-save", empty)
        how = ("-script", empty, *stock, "-j", script) if script else ("-jassgen", empty, *stock)
        run(maptool, *how, "-save", empty)
        names = [n for n in run(mpqtool, "-mpq", empty, "cat", "(listfile)").decode().split() if n != "(listfile)"]
        files = {n: change.get(n, bytes)(run(mpqtool, "-mpq", empty, "cat", n)) for n in names} | extra
        args: list[object] = []
        for n, (name, content) in enumerate(files.items()):
            part = Path(work) / str(n)
            part.write_bytes(content)
            args += [part, name]
        run(mpqtool, "-mpq", body, "pack", *args)
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(empty.read_bytes()[:MAP_HEADER] + body.read_bytes())


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("map", type=Path)
    ap.add_argument("--marks", action="store_true", help="plain colours for the foam and the splash")
    ap.add_argument("--rarity", type=float, help="the rarity of the stand that splashes")
    args = ap.parse_args()
    extra = {}
    if args.marks:
        extra = {"Textures\\ShorelineParticleXY.blp": plain(0, 255, 0),
                 "Textures\\White_64_Foam1.blp": plain(255, 0, 255)}
    if args.rarity is not None:
        mpqtool = oww.ROOT / "build" / "bin" / f"mpqtool{oww.EXE}"
        extra[SHORELINE] = rarer(run(mpqtool, "-mpq", oww.data_dir() / "War3.mpq", "cat", SHORELINE), args.rarity)
    pack(args.map, HERE / "shore-waves.j", {"war3map.w3e": terrain, "war3map.w3i": info}, extra)
    print(args.map)


if __name__ == "__main__":
    main()

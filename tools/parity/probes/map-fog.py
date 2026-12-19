#!/usr/bin/env python3
"""The maps of input-map-fog.j and input-fog-things.j (#3131): which fog a map starts in, and what fades into it.

    python3 tools/parity/probes/map-fog.py build/fog

writes into the folder

    plain.w3x   a new map as World Editor makes it, whose script sets no fog; plain.w3m is the Reign of Chaos one
    info.w3x    the same with red fog from 500 to 4000 and the fog flag in war3map.w3i, but not in its script
    default.w3x a war3mapMisc.txt with red fog in [DefaultZFog]
    terrain.w3x one with blue fog from 500 to 4000 in [TerrainZFog]
    curve.w3x   the same, exponential with density 0.0005
    things.w3x  plain.w3x with copies of two stock models for input-fog-things.j: fog<F>_<U>.mdx is LargeBuildingFire1
                with filter mode F on every emitter, marked Unfogged if U is 1; ribbon<F>_<U>.mdx the Shade whose ribbons
                have that filter mode and flag
"""
import importlib
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
shore = importlib.import_module("shore-waves")
oww = shore.oww

W3I_TERRAIN_FOG = 0x2000  # war3map.w3i flag
NODE_UNFOGGED = 0x40000  # MDX node flag of an emitter
LAYER_UNFOGGED = 0x20  # MDX layer flag
MISC = "[{}]\r\nStyle={}\r\nStart=500\r\nEnd=4000\r\nDensity=0.0005\r\nColor=255,{}\r\n"


def foggy(data: bytes) -> bytes:
    """war3map.w3i with the fog flag and red linear fog from 500 to 4000."""
    out, at = bytearray(data), 12
    for _ in range(4):  # name, author, description, recommended players
        at = out.index(0, at) + 1
    at += 8 * 4 + 4 * 4 + 2 * 4  # camera bounds, margins, playable size
    struct.pack_into("<I", out, at, struct.unpack_from("<I", out, at)[0] | W3I_TERRAIN_FOG)
    at += 4 + 1 + 4  # flags, main ground, loading screen
    for _ in range(4):  # its model, text, title, subtitle
        at = out.index(0, at) + 1
    at += 4  # game data set
    for _ in range(4):  # the prologue's
        at = out.index(0, at) + 1
    struct.pack_into("<I3f4B", out, at, 0, 500.0, 4000.0, 0.5, 255, 0, 0, 255)
    return bytes(out)


def fire(stock: bytes, mode: int, unfogged: bool) -> bytes:
    out, at = bytearray(stock), stock.index(b"PRE2")
    end = at + 8 + struct.unpack_from("<I", out, at + 4)[0]
    at += 8
    while at < end:
        size, node = struct.unpack_from("<2I", out, at)
        flags = struct.unpack_from("<I", out, at + 96)[0] & ~NODE_UNFOGGED
        struct.pack_into("<I", out, at + 96, flags | (NODE_UNFOGGED if unfogged else 0))
        struct.pack_into("<I", out, at + 4 + node + 32, mode)  # after eight floats
        at += size
    return bytes(out)


def ribbon(stock: bytes, mode: int, unfogged: bool) -> bytes:
    """The Shade's third material, its ribbons', with another filter mode."""
    out, at = bytearray(stock), stock.index(b"MTLS") + 8
    for _ in range(2):
        at += struct.unpack_from("<I", out, at)[0]
    struct.pack_into("<2I", out, at + 24, mode, 0x11 | (LAYER_UNFOGGED if unfogged else 0))
    return bytes(out)


def main() -> None:
    out = Path(sys.argv[1])
    tool = oww.ROOT / "build" / "bin" / f"mpqtool{oww.EXE}"

    def read(name: str) -> bytes:
        return shore.run(tool, "-mpq", oww.data_dir() / "War3.mpq", "cat", name)

    def misc(section: str, style: int, colour: str) -> dict[str, bytes]:
        return {"war3mapMisc.txt": MISC.format(section, style, colour).encode()}

    flames = read("Environment\\LargeBuildingFire\\LargeBuildingFire1.mdx")
    shade = read("units\\undead\\Shade\\Shade.mdx")
    things = {f"fog{m}_{u}.mdx": fire(flames, m, bool(u)) for m in range(5) for u in range(2)}
    things |= {f"ribbon{m}_{u}.mdx": ribbon(shade, m, bool(u)) for m, u in ((1, 0), (1, 1), (2, 0), (2, 1), (3, 0), (5, 0))}
    for name, change, extra in (
        ("plain.w3x", {}, {}),
        ("plain.w3m", {}, {}),
        ("info.w3x", {"war3map.w3i": foggy}, {}),
        ("default.w3x", {}, misc("DefaultZFog", 0, "255,0,0")),
        ("terrain.w3x", {}, misc("TerrainZFog", 0, "0,0,255")),
        ("curve.w3x", {}, misc("TerrainZFog", 1, "0,0,255")),
        ("things.w3x", {}, things),
    ):
        shore.pack(out / name, None, change, extra)
        print(out / name)


if __name__ == "__main__":
    main()

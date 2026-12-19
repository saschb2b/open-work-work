#!/usr/bin/env python3
"""What a splat does in water and how its pictures repeat (#3152): a map with a lake whose bed falls evenly.

    splat-water.py DIR      DIR/splat-water.w3x, for input-splat-water.j, and DIR/splat-time.w3x, for input-splat-time.j

The bed falls from 20 above the surface in the west (x -1024) to 60 below it (x 1024), and then to 160 below, where it
is flat. A green row of SplatData has a magenta one as its Water, so a line of them along x shows the depth from which
the second one is used. The second map has a sheet of its own in the place of the stock one, in which every picture is
one colour (HUES), so the rows of TIMED tell which one they show. docs/games/warcraft-3/mdx-event-objects.md holds the
result.
"""
import importlib
import math
import os
from pathlib import Path
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
shore = importlib.import_module("shore-waves")
splat = importlib.import_module("splat-blend")
oww = shore.oww

TINY, SMALL, LARGE, LONG = 5, 14, 60, 600  # world units, the rows' Scale; seconds
EVENT_NODE = 46  # of Thunder Clap's model, the node of its splat event; its pivot is 36.8 above the model's origin
NODES = {"low": -20.0, "base": 0.0, "high": 36.8}  # world units, where else a model has it
LADDER = (-20, -5, -4, -3, -2.5, -2, -1.5, -1, 50, 100, 200, 400)  # more of them, sw_n0.mdx, sw_n1.mdx ...
TONES = {"WaterStep": 1000, "BigWaterStep": 2000}  # hertz, in the place of the four sounds of each
LIFE = 4.0  # seconds, the Lifespan and the Decay of TIMED
CELL, SIDE = 16, 16  # pixels of a cell of the sheet, and cells along its side
STOCK_SHEET = "ReplaceableTextures\\Splats\\Splat01Mature.blp"
# The colour of each cell: the first eight for a row's life, the others for its decay; the last is white.
HUES = ((255, 0, 0), (255, 128, 0), (255, 255, 0), (128, 255, 0), (0, 255, 0), (0, 255, 128), (0, 255, 255), (0, 128, 255),
        (0, 0, 255), (128, 0, 255), (255, 0, 255), (255, 0, 128), (64, 0, 0), (0, 64, 0), (0, 0, 64), (255, 255, 255))
WHITE = 15
# Frames of the life, of the decay, how often each repeats; whether the colour goes from red over green to blue.
TIMED = (
    ((0, 7), (8, 14), (1, 1), False),  # the clock
    ((0, 3), (8, 11), (1, 1), False),
    ((0, 3), (8, 11), (2, 2), False),
    ((0, 3), (8, 11), (4, 4), False),
    ((0, 3), (8, 11), (0, 0), False),
    ((3, 0), (11, 8), (1, 1), False),
    ((0, 3), (8, 11), (1, 60), False),  # as the water rows of blood
    ((WHITE, WHITE), (WHITE, WHITE), (1, 1), True),
    ((WHITE, WHITE), (WHITE, WHITE), (2, 2), True),
)
# SWF0 names the colour sheet as its own file while the stock one is still there.
EVENTS = {"land": "SPLxSWL0", "foot": "FPTxSWL0", "stock": "SPLxHBL0", "boot": "FPTxFBL4", "large": "SPLxSWL1", "file": "SPLxSWF0",
          "heard": "SPLxSWS0", "wet": "SPLxSWS1", "uber": "UBRxSWU0", "mark": "UBRxSWU1",
          "lost": "SPLxSWX0", "zero0": "SPLxSWZ0", "zero1": "SPLxSWZ1", "zero2": "SPLxSWZ2", "zero3": "UBRxSWU2"}


# World units of the hills south of the lake, a crest, a cliffless step and a valley, from vertex i -8 on.
HILLS = (0, 0, 64, 128, 64, 0, 0, 128, 128, 0, 0, -64, -128, -64, 0)


def depth(i: int) -> float:
    """World units the bed lies below the surface at vertex i, 0 the map's middle."""
    return min(5.0 * i + 20.0, 60.0) if i <= 8 else min(60.0 + 50.0 * (i - 8), 160.0)


def vertex(i: int, j: int) -> tuple[float, bool, int]:
    if abs(i) <= 14 and abs(j) <= 6:
        return shore.SURFACE - depth(i), True, 2
    if abs(i) <= 15 and abs(j) <= 7:
        return shore.BEACH, True, 2
    if -24 <= j <= -14 and 0 <= i + 8 < len(HILLS):
        return HILLS[i + 8], False, 2
    return 0.0, False, 2


def terrain(data: bytes) -> bytes:
    shore.vertex = vertex
    return shore.terrain(data)


def sheet() -> bytes:
    """A paletted BLP of the cells of HUES with all its smaller levels down to one pixel a cell; each is opaque."""
    side = CELL * SIDE
    levels = [bytes(min((y << n) // CELL * SIDE + (x << n) // CELL, WHITE) for y in range(side >> n) for x in range(side >> n))
              for n in range(5)]
    levels += [bytes((WHITE,) * max(1, (side >> n) ** 2)) for n in range(5, 9)]
    start, sizes = 28 + 128 + 1024, [2 * len(level) for level in levels]
    offsets = [start + sum(sizes[:n]) for n in range(len(levels))]
    head = b"BLP1" + struct.pack("<6I", 1, 8, side, side, 4, 1)
    head += struct.pack("<32I", *offsets, *(0,) * 7, *sizes, *(0,) * 7)
    palette = b"".join(bytes((b, g, r, 0)) for r, g, b in HUES) + bytes(4 * (256 - len(HUES)))
    return head + palette + b"".join(level + bytes((255,)) * len(level) for level in levels)


def tone(hertz: int) -> bytes:
    """A tenth of a second of a tone, as a mono WAV of 22050 Hz with 16 bits."""
    rate, count = 22050, 2205
    data = struct.pack(f"<{count}h", *(round(24000 * math.sin(math.tau * hertz * n / rate)) for n in range(count)))
    head = struct.pack("<4sI4s4sI2H2I2H", b"RIFF", 36 + len(data), b"WAVE", b"fmt ", 16, 1, 1, rate, 2 * rate, 2, 16)
    return head + struct.pack("<4sI", b"data", len(data)) + data


def node_at(model: bytes, height: float) -> bytes:
    """The model with the node of its splat event at another height."""
    out, at = bytearray(model), model.index(b"PIVT") + 8 + 12 * EVENT_NODE + 8
    struct.pack_into("<f", out, at, height)
    return bytes(out)


def row(name: str, scale: int, rgba: tuple, **own) -> dict:
    cells = {"Dir": "ReplaceableTextures\\Splats", "file": "Splat01Mature", "Rows": SIDE, "Columns": SIDE, "Lifespan": LONG,
             "UVLifespanStart": WHITE, "UVLifespanEnd": WHITE, "LifespanRepeat": 1, "UVDecayStart": WHITE,
             "UVDecayEnd": WHITE, "DecayRepeat": 1, "Water": name}
    return splat.row(name, 0, rgba) | cells | {"Scale": scale} | own


def rows() -> list[dict]:
    green, magenta = (0, 200, 0, 255), (255, 0, 255, 255)
    out = [row("SWL0", SMALL, green, Water="SWW0"), row("SWW0", SMALL, magenta),
           row("SWL1", LARGE, green, Water="SWW1"), row("SWW1", LARGE, magenta),
           row("SWH0", TINY, green, Water="SWH1"), row("SWH1", TINY, magenta),
           row("SWX0", LARGE, green, Water="NONE"), 
           row("SWZ0", LARGE, green, Lifespan=0, Decay=0), row("SWZ1", LARGE, green, Lifespan=0, Decay=3),
           row("SWZ2", LARGE, green, Lifespan=3, Decay=0),
           row("SWS0", LARGE, green, Sound="AWBS"), row("SWS1", LARGE, green, Water="SWS2"),
           row("SWS2", LARGE, magenta, Sound="AWBS"), row("SWF0", LARGE, (255,) * 4, Dir="war3mapImported", file="sheet",
                                                          UVLifespanStart=4, UVLifespanEnd=4, UVDecayStart=4, UVDecayEnd=4)]
    for n, (life, decay, repeat, tinted) in enumerate(TIMED):
        out.append(row(f"SWT{n}", LARGE, (255,) * 4, Lifespan=LIFE, Decay=LIFE, UVLifespanStart=life[0], UVLifespanEnd=life[1],
                       LifespanRepeat=repeat[0], UVDecayStart=decay[0], UVDecayEnd=decay[1], DecayRepeat=repeat[1]))
        if tinted:
            for time, colour in zip(("Start", "Middle", "End"), ((255, 0, 0), (0, 255, 0), (0, 0, 255))):
                out[-1] |= {f"{time}{c}": v for c, v in zip("RGBA", (*colour, 255))}
    return out


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    mpqtool, data = oww.ROOT / "build" / "bin" / f"mpqtool{oww.EXE}", oww.data_dir()

    def table(name: str, more: list[dict]) -> bytes:
        return splat.slk(shore.run(mpqtool, "-mpq", data / "War3x.mpq", "cat", name).decode("latin-1"), more)

    clap = shore.run(mpqtool, "-mpq", data / "War3.mpq", "cat", "Abilities\\Spells\\Human\\Thunderclap\\ThunderClapCaster.mdx")
    clap = clap.replace(b"SNDXAHTC", b"SNDXNONE")  # its own sound would cover the one of a row
    extra = {"Splats\\SplatData.slk": table("Splats\\SplatData.slk", rows()),
             "war3mapImported\\sheet.blp": sheet()}
    extra |= {f"sw_{name}.mdx": splat.model(clap, event) for name, event in EVENTS.items()}
    extra["Splats\\UberSplatData.slk"] = table("Splats\\UberSplatData.slk", [splat.row(f"SWU{n}", 0, (255,) * 4) | {
        "Dir": "ReplaceableTextures\\Splats", "file": "ThunderClapUbersplat", "BirthTime": 0, "PauseTime": (LONG, LONG, 0)[n],
        "Decay": (1, 1, 0)[n], "Sound": ("AWBS", "NULL", "NULL")[n]} for n in range(3)])
    extra |= {f"sw_{name}.mdx": node_at(splat.model(clap, "SPLxSWH0"), height) for name, height in NODES.items()}
    extra |= {f"sw_hill{height}.mdx": node_at(splat.model(clap, "SPLxSWL1"), height) for height in (0, 100)}
    extra |= {f"sw_n{n}.mdx": node_at(splat.model(clap, "SPLxSWL0"), height) for n, height in enumerate(LADDER)}
    extra |= {f"Sound\\Units\\Footsteps\\{name}{n}.wav": tone(hertz) for name, hertz in TONES.items() for n in range(1, 5)}
    extra |= {f"sw_t{n}.mdx": splat.model(clap, f"SPLxSWT{n}") for n in range(len(TIMED))}
    for name, more in (("splat-water", {}), ("splat-time", {STOCK_SHEET: sheet()})):
        target = Path(sys.argv[1]) / f"{name}.w3x"
        shore.pack(target, None, {"war3map.w3e": terrain}, extra | more)
        print(target)


if __name__ == "__main__":
    main()

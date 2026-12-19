#!/usr/bin/env python3
"""How splats of SplatData and UberSplatData are blended with the ground (#3111): a map of splats in plain colours.

    splat-blend.py DIR      DIR/splat-blend.w3x, for input-splat-blend.j

Every place has a copy of Thunder Clap's model that lays a splat of a row added to the map's own tables. The first line of places
are flat squares of UberSplatData and the second a stain of SplatData, in the columns of CELLS; the others stock rows. docs/games/warcraft-3/mdx-event-objects.md
holds the result.
"""
import importlib
import os
from pathlib import Path
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
shore = importlib.import_module("shore-waves")
oww = shore.oww

GREY = 128  # the colour of the flat squares' texture
HALF = 60  # world units; the rows' Scale
LONG = 600  # seconds; the splats outlast the scene
# BlendMode, then red, green, blue and alpha of the row. A column each:
CELLS = (
    (0, 60, 120, 20, 255),
    (1, 60, 120, 20, 255),
    (1, 60, 120, 20, 128),
    (1, 255, 255, 255, 64),
    (0, 60, 120, 20, 128),
    (2, 60, 120, 20, 255),  # no stock row has 2, 3 or 4
    (3, 60, 120, 20, 255),
    (4, 60, 120, 20, 255),
)
# The same with values above 255 and with 1:
OVER = ((0, 60, 120, 20, 256), (0, 60, 120, 20, 300), (0, 300, 120, 20, 255), (0, 60, 120, 20, 1))
FOOT = 74  # the picture of a boot, of row FBL1
TURNED = ("SPLxS000", "FPTxS100", "UBRxU100", "SPLxHBL0", "FPTxFBL1")  # a line each in stages 7 and 9, turned by 45 degrees from column to column
STOCK = (("SPL", "DBL0", "DBL1", "DBL2", "DBL3", "HBL0", "OBL0", "UBL0", "EBL0"), ("UBR", "THND", "HFS1", "HFS2", "NDGS"))


def slk(data: str, rows: list[dict]) -> bytes:
    """A stock table with more rows."""
    table: dict[int, dict[int, str]] = {}
    x = y = 0
    for line in data.splitlines():
        if line.startswith("C;"):
            for field in line.split(";")[1:]:
                if field[0] == "X":
                    x = int(field[1:])
                elif field[0] == "Y":
                    y = int(field[1:])
                elif field[0] == "K":
                    table.setdefault(y, {})[x] = field[1:]
    names = {value.strip('"'): column for column, value in table[1].items()}
    last = max(table)
    for n, row in enumerate(rows, last + 1):
        table[n] = {names[k]: str(v) if isinstance(v, (int, float)) else f'"{v}"' for k, v in row.items()}
    lines = ["ID;PWXL;N;E", f"B;X{len(names)};Y{max(table)};D0"]
    lines += [f"C;X{c};Y{r};K{v}" for r, cells in sorted(table.items()) for c, v in sorted(cells.items())]
    return "\r\n".join((*lines, "E", "")).encode("latin-1")


def colours(red: int, green: int, blue: int, alpha: int) -> dict:
    return {f"{time}{c}": v for time in ("Start", "Middle", "End") for c, v in zip("RGBA", (red, green, blue, alpha))}


def stains(name: str, frame: int = 15) -> dict:
    """The fields of a SplatData row with one picture of the stock sheet, as large as the flat squares."""
    return {"Dir": "ReplaceableTextures\\Splats", "file": "Splat01Mature", "Rows": 16, "Columns": 16, "Lifespan": LONG,
            "UVLifespanStart": frame, "UVLifespanEnd": frame, "LifespanRepeat": 1, "UVDecayStart": frame,
            "UVDecayEnd": frame, "DecayRepeat": 1, "Water": name}


def rows(ubers: bool) -> list[dict]:
    """A row for every cell of CELLS and OVER, U000, U001 ... or S000, S001 ..., and the ones of TURNED."""
    out = []
    for n, (mode, *rgba) in enumerate(CELLS + OVER):
        name = f"{'U' if ubers else 'S'}0{n:02}"
        own = {"Dir": "war3mapImported", "file": "flat", "BirthTime": 0, "PauseTime": LONG} if ubers else stains(name)
        out.append(row(name, mode, rgba) | own)
    if ubers:
        return out + [row("U100", 0, (255,) * 4) | {"Dir": "ReplaceableTextures\\Splats", "file": "ThunderClapUbersplat",
                                                    "BirthTime": 0, "PauseTime": LONG}]
    return out + [row("S100", 0, (255,) * 4) | stains("S100", FOOT)]


def row(name: str, mode: int, rgba: tuple) -> dict:
    return {"Name": name, "comment": "probe", "BlendMode": mode, "Scale": HALF, "Decay": 1, "Sound": "NULL"} | colours(*rgba)


def model(stock: bytes, event: str) -> bytes:
    """Thunder Clap's model with its splat event renamed. 1.29.2 sends no events of a model made here from nothing."""
    if stock.count(b"UBRxTHND") != 1:
        sys.exit("Thunder Clap's model has another splat event")
    return stock.replace(b"UBRxTHND", event.encode())


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    target = Path(sys.argv[1]) / "splat-blend.w3x"
    mpqtool, data = oww.ROOT / "build" / "bin" / f"mpqtool{oww.EXE}", oww.data_dir()

    def read(archive: str, name: str) -> bytes:
        return shore.run(mpqtool, "-mpq", data / archive, "cat", name)

    def table(name: str, ubers: bool) -> bytes:
        return slk(read("War3x.mpq", name).decode("latin-1"), rows(ubers))

    clap = read("War3.mpq", "Abilities\\Spells\\Human\\Thunderclap\\ThunderClapCaster.mdx")

    extra = {"Splats\\SplatData.slk": table("Splats\\SplatData.slk", False),
             "Splats\\UberSplatData.slk": table("Splats\\UberSplatData.slk", True),
             "war3mapImported\\flat.blp": shore.plain(*(GREY,) * 3)}
    for n in range(len(CELLS)):
        extra |= {f"sb0_{n}.mdx": model(clap, f"UBRxU00{n}"), f"sb1_{n}.mdx": model(clap, f"SPLxS00{n}")}
    for n in range(len(OVER)):
        extra |= {f"sb4_{n}.mdx": model(clap, f"UBRxU0{n + len(CELLS):02}"),
                  f"sb4_{n + len(OVER)}.mdx": model(clap, f"SPLxS0{n + len(CELLS):02}")}
    extra |= {f"st{n}.mdx": model(clap, event) for n, event in enumerate(TURNED)}
    for line, (kind, *names) in enumerate(STOCK, 2):
        extra |= {f"sb{line}_{n}.mdx": model(clap, f"{kind}x{name}") for n, name in enumerate(names)}
    shore.pack(target, None, {}, extra)
    print(target)


if __name__ == "__main__":
    main()

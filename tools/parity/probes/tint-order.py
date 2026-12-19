#!/usr/bin/env python3
"""The maps of tools/parity/probes/tint-order.j and tint-morph.j, and the reading of their shots (#2989).

    python3 tools/parity/probes/tint-order.py build build/parity/tint-order.w3x
    python3 tools/parity/probes/tint-order.py build build/parity/tint-morph.w3x --probe tint-morph
    python3 tools/parity/probes/tint-order.py read PHASE0.png PHASE1.png PHASE2.png PHASE3.png

Every unit is a plain white square on black ground, as in portrait-fade.py. `read` finds the squares in the first shot,
where each one shows, and prints the colour in the middle of each in every shot (needs Pillow). The illusions (21 to 23)
come in the order the wand made them.
"""
import argparse
import importlib
import os
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
shore = importlib.import_module("shore-waves")
fade = importlib.import_module("portrait-fade")
oww = shore.oww

DRUID = "NightElf\\DruidoftheClaw\\DruidoftheClaw"
SQUARE = "Units\\Human\\Footman\\Footman"
# Both forms of every unit of tint-morph.j, which all get the Footman's white square.
FORMS = ("edoc", "edcm", "edot", "edtm", "ugar", "ugrm", "ucry", "ucrm", "ospm", "ospw", "Edem", "Edmm", "Nalc", "Nalm",
         "htow", "hkee", "hcas")
BAND = 26  # pixels; squares whose middles are no further apart up and down are in one row
SMALL = 100  # pixels; fewer is no square


def objects_of(probe: str) -> list[str]:
    """maptool's arguments for the probe's unit types."""
    if probe == "tint-morph":
        return [a for unit in FORMS for field in (f"umdl={SQUARE}", "uver=0") for a in ("-obj", f"{unit}.{field}")] + [
            "-obj", "hkee.ubld=3", "-obj", "hcas.ubld=3"]
    return ["-new", "hfoo", "-obj", "h000.uclr=50", "-obj", "h000.uclg=100", "-obj", "h000.uclb=200"]


def build(target: Path, probe: str) -> None:
    data, tools = oww.data_dir(), oww.ROOT / "build" / "bin"
    maptool, mpqtool = tools / f"maptool{oww.EXE}", tools / f"mpqtool{oww.EXE}"
    stock = [a for name in ("War3.mpq", "War3x.mpq", "War3xLocal.mpq") for a in ("-data", data / name)]
    with tempfile.TemporaryDirectory(dir=oww.ROOT / "build") as work:
        empty = Path(work) / "empty.w3x"
        shore.run(maptool, "-newmap", *stock, "-save", empty)
        shore.run(maptool, "-objects", empty, *stock, *objects_of(probe), "-save", empty)
        objects = shore.run(mpqtool, "-mpq", empty, "cat", "war3map.w3u")
    shore.pack(target, shore.HERE / f"{probe}.j", {}, fade.files((*fade.UNITS, DRUID)) | {"war3map.w3u": objects})
    print(target)


def squares(image) -> list[tuple[int, int]]:
    """The middle of each lit patch of the world's part of the screen, row by row."""
    width, height = image.width, int(image.height * 0.74)  # above the console
    top = int(image.height * 0.06)  # below the bar
    pixels, seen, found = image.load(), set(), []
    for y in range(top, height):
        for x in range(width):
            if (x, y) in seen or max(pixels[x, y]) < 12:
                continue
            patch, todo = [], [(x, y)]
            seen.add((x, y))
            while todo:
                at = todo.pop()
                patch.append(at)
                for nx, ny in ((at[0] + 1, at[1]), (at[0] - 1, at[1]), (at[0], at[1] + 1), (at[0], at[1] - 1)):
                    if 0 <= nx < width and top <= ny < height and (nx, ny) not in seen and max(pixels[nx, ny]) >= 12:
                        seen.add((nx, ny))
                        todo.append((nx, ny))
            if len(patch) >= SMALL:
                found.append((sum(p[0] for p in patch) // len(patch), sum(p[1] for p in patch) // len(patch)))
    rows: list[list[tuple[int, int]]] = []
    for spot in sorted(found, key=lambda s: s[1]):
        if rows and spot[1] - rows[-1][0][1] <= BAND:
            rows[-1].append(spot)
        else:
            rows.append([spot])
    return [spot for row in rows for spot in sorted(row)]


def read(shots: list[Path]) -> None:
    from PIL import Image  # noqa: PLC0415 (only this command needs it)
    images = [Image.open(s).convert("RGB") for s in shots]
    for n, (x, y) in enumerate(squares(images[0])):
        cells = []
        for image in images:
            block = [image.getpixel((x + dx, y + dy)) for dx in (-3, 0, 3) for dy in (-3, 0, 3)]
            cells.append(" ".join(f"{sorted(p[c] for p in block)[4]:3d}" for c in range(3)))
        print(f"{n:2d} {x:4d} {y:3d} | " + " | ".join(cells))


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest="what", required=True)
    maps = sub.add_parser("build")
    maps.add_argument("map", type=Path)
    maps.add_argument("--probe", choices=("tint-order", "tint-morph"), default="tint-order")
    sub.add_parser("read").add_argument("shots", type=Path, nargs="+")
    args = ap.parse_args()
    if args.what == "build":
        build(args.map, args.probe)
    else:
        read(args.shots)


if __name__ == "__main__":
    main()

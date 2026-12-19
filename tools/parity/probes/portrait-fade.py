#!/usr/bin/env python3
"""The map of tools/parity/probes/portrait-fade.j: how 1.29.2 tints faded units and their portraits (#2943).

    python3 tools/parity/probes/portrait-fade.py build/parity/portrait-fade.w3x

The units are plain white squares on black ground, and their portraits a white square before a green wall. Nothing is
lit and every face is drawn once, so a colour on screen is the tint times its alpha. The Shade keeps its own models.
"""
import argparse
import importlib
import os
from pathlib import Path
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
shore = importlib.import_module("shore-waves")
frame = importlib.import_module("portrait-frame")

UNITS = ("Human\\Footman\\Footman", "Orc\\HeroBladeMaster\\HeroBladeMaster", "Orc\\SpiritWalker\\SpiritWalker",
         "NightElf\\FaerieDragon\\FaerieDragon")
GROUND = ("Dirt", "DirtRough", "DirtGrass", "Rock", "Grass", "GrassDark")
BODY_FOV = 128.0  # degrees; the camera is unused, this only picks a square 80 units wide


def files(units: tuple[str, ...] = UNITS) -> dict[str, bytes]:
    """The white units, their portraits and the black ground."""
    files = {"war3mapImported\\white.blp": shore.plain(255, 255, 255),
             "war3mapImported\\green.blp": shore.plain(0, 255, 0)}
    for unit in units:
        files[f"Units\\{unit}.mdx"] = frame.model(BODY_FOV, 1, False)
        files[f"Units\\{unit}_Portrait.mdx"] = frame.model(34.4, 1)
    for tile in GROUND:
        files[f"TerrainArt\\LordaeronSummer\\Lords_{tile}.blp"] = shore.plain(0, 0, 0)
    return files


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("map", type=Path)
    args = ap.parse_args()
    shore.pack(args.map, shore.HERE / "portrait-fade.j", {}, files())
    print(args.map)


if __name__ == "__main__":
    main()

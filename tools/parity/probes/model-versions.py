#!/usr/bin/env python3
"""The map of tools/parity/probes/model-versions.j: unit types with model versions, stock and custom ones (#2991).

    python3 tools/parity/probes/model-versions.py build/parity/model-versions.w3x

A .w3m target makes a Reign of Chaos map of it. The custom types are in CUSTOM below.
"""
import argparse
import importlib
import os
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
shore = importlib.import_module("shore-waves")
oww = shore.oww

# Base type, model (umdl), versions (uver); None leaves the base's. They become h000 to h00C.
CUSTOM = (
    ("hfoo", "units\\human\\Rifleman\\Rifleman.mdl", "2"),  # no _V1 file exists
    ("hfoo", "units\\creeps\\Ogre\\Ogre", "1"),  # Reign of Chaos: no _V0 file exists
    ("hsor", "units\\human\\Sorceress\\Sorceress.mdl", "0"),  # the stock model without its versions
    ("hsor", "units\\orc\\Peon\\Peon.mdl", None),  # the map's own model, the base's 2
    ("hfoo", "units\\human\\Priest\\Priest.mdl", None),  # a versioned model, the base's 0
    ("hfoo", "units\\human\\Gyrocopter\\Gyrocopter.mdl", "1"),
    ("hfoo", "units\\undead\\HeroLich\\HeroLich.mdl", "3"),  # both
    ("hsor", "war3mapImported\\Grunt.mdl", None),  # an import with the base's 2
    ("hsor", "war3mapImported\\Both.mdl", None),  # an import with a _V1 file, and a portrait without one
    ("hfoo", "war3mapImported\\Classic.mdl", "1"),  # an import with a _V0 file
    ("hfoo", "war3mapImported\\Three.mdl", "3"),  # an import with both
    ("hfoo", "war3mapImported\\Three.mdl", "1"),
    ("hfoo", "war3mapImported\\Three.mdl", "2"),
)
GRUNT, FOOTMAN, RIFLEMAN = "units\\orc\\Grunt\\Grunt", "units\\human\\Footman\\Footman", "units\\human\\Rifleman\\Rifleman"
IMPORTS = {  # the map's file: the stock one it is a copy of
    "Grunt": GRUNT,
    "Both": GRUNT,
    "Both_portrait": GRUNT + "_portrait",
    "Both_V1": FOOTMAN,
    "Classic": GRUNT,
    "Classic_V0": RIFLEMAN,
    "Three": GRUNT,
    "Three_V0": RIFLEMAN,
    "Three_V1": FOOTMAN,
}


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("map", type=Path)
    args = ap.parse_args()
    data, tools = oww.data_dir(), oww.ROOT / "build" / "bin"
    maptool, mpqtool = tools / f"maptool{oww.EXE}", tools / f"mpqtool{oww.EXE}"
    stock = [a for name in ("War3.mpq", "War3x.mpq", "War3xLocal.mpq") for a in ("-data", data / name)]
    change: list[object] = []
    for n, (base, model, flags) in enumerate(CUSTOM):
        change += ["-new", base, "-obj", f"h00{n:X}.umdl={model}", "-obj", f"h00{n:X}.unam=case {n}"]
        change += ["-obj", f"h00{n:X}.uver={flags}"] if flags else []
    with tempfile.TemporaryDirectory(dir=oww.ROOT / "build") as work:
        empty = Path(work) / f"empty{args.map.suffix}"
        shore.run(maptool, "-newmap", *stock, "-save", empty)
        shore.run(maptool, "-objects", empty, *stock, *change, "-save", empty)
        objects = shore.run(mpqtool, "-mpq", empty, "cat", "war3map.w3u")
    files = {f"war3mapImported\\{name}.mdx": shore.run(mpqtool, "-mpq", data / "War3.mpq", "cat", of + ".mdx")
             for name, of in IMPORTS.items()}
    shore.pack(args.map, shore.HERE / "model-versions.j", {}, files | {"war3map.w3u": objects})
    print(args.map)


if __name__ == "__main__":
    main()

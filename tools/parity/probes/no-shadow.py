#!/usr/bin/env python3
"""The map of input-no-shadow.j: plain flat ground and custom types whose shadow fields are edited (#3049).

    python3 tools/parity/probes/no-shadow.py build/parity/no-shadow.w3x

TYPES names them in the order maptool numbers them: the stock unit and its edits.
"""
import argparse
import importlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parents[1])]
import oww  # noqa: E402

strength = importlib.import_module("shadow-strength")

TYPES = (  # h000 and on
    "hfoo.ushu=",
    "hfoo.ushu=_",
    "hfoo.ushu=NoSuchShadow",
    "hfoo.ushu=Shadow.blp",
    "hfoo.ushw=0",
    "hfoo.ushh=0",
    "hfoo.ushw=0;hfoo.ushh=0",
    "hfoo.ushu=ShadowFlyer",
    "hhou.ushb=_",
    "hhou.ushb=",
    "hhou.ushb=NoSuchShadow",
    "hhou.ushb=_;hhou.ushu=Shadow;hhou.ushw=300;hhou.ushh=300;hhou.ushx=150;hhou.ushy=150",
    "hhou.ushu=Shadow;hhou.ushw=300;hhou.ushh=300;hhou.ushx=150;hhou.ushy=150",
)


def units() -> bytes:
    """war3map.w3u with TYPES."""
    data = ["-data", str(oww.data_dir() / "War3.mpq"), "-data", str(oww.data_dir() / "War3x.mpq")]
    with tempfile.TemporaryDirectory(dir=oww.ROOT / "build") as tmp:
        flat, made = (os.path.join(tmp, name) for name in ("flat.w3x", "made.w3x"))
        edits = [arg for row in TYPES for arg in ("-new", row.split(".")[0])]
        for n, row in enumerate(TYPES):
            edits += [arg for one in row.split(";") for arg in ("-obj", f"h{n:03X}.{one.split('.', 1)[1]}")]
        subprocess.run([oww.MAPTOOL, "-newmap", *data, "-save", flat], check=True, capture_output=True)
        run = subprocess.run([oww.MAPTOOL, "-objects", flat, *data, *edits, "-save", made], capture_output=True, text=True)
        if run.returncode or "made h00C" not in run.stdout + run.stderr:
            sys.exit(run.stdout + run.stderr)
        return subprocess.run([oww.MPQTOOL, "-mpq", made, "cat", "war3map.w3u"], check=True, capture_output=True).stdout


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("map", type=Path)
    args = ap.parse_args()
    strength.shore.pack(args.map, None, {"war3map.w3e": strength.terrain, "war3map.shd": bytes}, {"war3map.w3u": units()})
    print(args.map)


if __name__ == "__main__":
    main()

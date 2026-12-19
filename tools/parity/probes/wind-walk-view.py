#!/usr/bin/env python3
"""The map of tools/parity/probes/wind-walk-view.j, its units plain white squares on black ground (#2990).

    python3 tools/parity/probes/wind-walk-view.py build/parity/wind-walk-view.w3x
"""
import argparse
import importlib
import os
from pathlib import Path
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
shore = importlib.import_module("shore-waves")
fade = importlib.import_module("portrait-fade")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("map", type=Path)
    args = ap.parse_args()
    shore.pack(args.map, shore.HERE / "wind-walk-view.j", {}, fade.files())
    print(args.map)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Which keys did something in one engine only (for input-keys.j, which shoots a no-key base frame, then one frame
per key a to z for each unit).

    python3 tools/parity/probes/input-keychange.py input-keys

Inside each engine, compares every key's frame with the frame before it (the previous key's, or the unit's base frame for a) over the command card, the info panel and
the screen's middle (a menu, a target cursor, a text box). A key that changes one engine's frame by more than --min
(mean absolute difference, 0..255) and the other's by less than --quiet is printed. Needs Pillow.
"""
import argparse
from pathlib import Path
import re
import sys

from PIL import Image, ImageChops, ImageStat

ROOT = Path(__file__).resolve().parents[3]
REGIONS = {"card": (780, 585, 1024, 768), "info": (385, 600, 650, 768), "mid": (200, 100, 800, 560)}


def change(a: Image.Image, b: Image.Image) -> dict:
    return {n: sum(ImageStat.Stat(ImageChops.difference(a.crop(box), b.crop(box))).mean) / 3
            for n, box in REGIONS.items()}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("scene")
    ap.add_argument("--min", type=float, default=4.0)
    ap.add_argument("--quiet", type=float, default=2.0)
    args = ap.parse_args()
    root = ROOT / "build" / "parity" / args.scene
    for base in sorted((root / "shots-retail").glob("*-base.png")):
        unit = base.stem[:-5]
        rb = Image.open(base).convert("RGB")
        ob = Image.open(root / "shots-native" / (base.stem + ".jpg")).convert("RGB")
        for key in "abcdefghijklmnopqrstuvwxyz":
            r = root / "shots-retail" / f"{unit}-{key}.png"
            o = root / "shots-native" / f"{unit}-{key}.jpg"
            if not (r.exists() and o.exists()):
                continue
            ri, oi = Image.open(r).convert("RGB"), Image.open(o).convert("RGB")
            cr, co = change(rb, ri), change(ob, oi)
            rb, ob = ri, oi
            for region in REGIONS:
                if (cr[region] > args.min and co[region] < args.quiet) or (co[region] > args.min and cr[region] < args.quiet):
                    print(f"{unit:24} key {key}  {region:5} retail {cr[region]:5.1f}  ours {co[region]:5.1f}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

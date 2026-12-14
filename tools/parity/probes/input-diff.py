#!/usr/bin/env python3
"""Compares the two engines' shots of one input-probe.py scene, region by region.

    python3 tools/parity/probes/input-diff.py input-cards [--min 6]

Reads build/parity/<scene>/shots-retail/*.png and shots-native/*.jpg (same names) and prints, for each pair, the mean
absolute difference (0..255) of the regions that are not animated or 3D: the command card, the info panel's text
column, the resource bar and the top buttons. A large number is where to look; it writes side-by-side crops of the
flagged regions to build/parity/<scene>/diff/NAME-REGION.png. Needs Pillow.
"""
import argparse
from pathlib import Path
import sys

from PIL import Image, ImageChops, ImageStat

ROOT = Path(__file__).resolve().parents[3]
REGIONS = {  # name: (left, top, right, bottom) at 1024x768
    "card": (780, 585, 1024, 768),
    "info": (385, 600, 650, 768),
    "bar": (590, 0, 1024, 32),
    "top": (0, 0, 440, 32),
    "clock": (440, 0, 590, 70),
    "mini": (0, 575, 230, 768),
}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("scene")
    ap.add_argument("--min", type=float, default=6.0, help="write crops for a mean difference above this")
    ap.add_argument("--stack", action="store_true", help="also write NAME-stack.png: retail's frame above ours, the "
                    "top bar and the bottom HUD only")
    args = ap.parse_args()
    root = ROOT / "build" / "parity" / args.scene
    (root / "diff").mkdir(exist_ok=True)
    print(f"{'shot':36}" + "".join(f"{r:>8}" for r in REGIONS))
    for retail in sorted((root / "shots-retail").glob("*.png")):
        ours = root / "shots-native" / (retail.stem + ".jpg")
        if not ours.exists():
            print(f"{retail.stem:36} (no native shot)")
            continue
        a, b = Image.open(retail).convert("RGB"), Image.open(ours).convert("RGB")
        row = f"{retail.stem:36}"
        for name, box in REGIONS.items():
            ca, cb = a.crop(box), b.crop(box)
            mean = sum(ImageStat.Stat(ImageChops.difference(ca, cb)).mean) / 3
            row += f"{mean:8.1f}"
            if mean > args.min:
                w, h = ca.size
                out = Image.new("RGB", (w * 2 + 8, h), (255, 0, 255))
                out.paste(ca, (0, 0))
                out.paste(cb, (w + 8, 0))
                out.resize((out.width * 2, out.height * 2)).save(root / "diff" / f"{retail.stem}-{name}.png")
        print(row)
        if args.stack:
            def strip(img):
                out = Image.new("RGB", (1024, 40 + 200), (255, 0, 255))
                out.paste(img.crop((0, 0, 1024, 40)), (0, 0))
                out.paste(img.crop((0, 568, 1024, 768)), (0, 40))
                return out
            both = Image.new("RGB", (1024, 490), (255, 0, 255))
            both.paste(strip(a), (0, 0))
            both.paste(strip(b), (0, 250))
            both.save(root / "diff" / f"{retail.stem}-stack.png")
    return 0


if __name__ == "__main__":
    sys.exit(main())

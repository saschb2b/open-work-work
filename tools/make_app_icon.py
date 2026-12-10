#!/usr/bin/env python3
"""Make the application icons from docs/images/open-work-work-icon.png, masked to a crisp rounded square with a subtle
inner bevel rim.

Writes:
  - dist-scripts/windows/open-work-work.ico  embedded in openwarcraft3.exe and the NSIS installer (16..256 px)
  - dist-scripts/linux/open-work-work.png    AppImage and desktop icon (256 px)
  - share/open-work-work-icon.png            in-app launcher title-bar and SDL window icon (128 px)

Run by hand after updating the master artwork and commit the outputs; needs Pillow (pip install pillow).

    python3 tools/make_app_icon.py
"""
import argparse
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "docs/images/open-work-work-icon.png"
ICO = ROOT / "dist-scripts/windows/open-work-work.ico"
PNG = ROOT / "dist-scripts/linux/open-work-work.png"
SHARE = ROOT / "share/open-work-work-icon.png"
SIZES = (16, 20, 24, 32, 40, 48, 64, 128, 256)
SS = 4  # supersampling factor for anti-aliased rounded corners


def make_rounded(src: Image.Image, size: int) -> Image.Image:
    big = size * SS
    radius = int(round(big * 0.19))
    img = src.convert("RGBA").resize((big, big), Image.LANCZOS)
    mask = Image.new("L", (big, big), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, big - 1, big - 1), radius=radius, fill=255)
    # Subtle 1px-equivalent metallic rim highlight along the rounded contour.
    rim = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    ImageDraw.Draw(rim).rounded_rectangle(
        (SS // 2, SS // 2, big - 1 - SS // 2, big - 1 - SS // 2),
        radius=max(1, radius - SS // 2),
        outline=(216, 178, 108, 110),
        width=max(2, SS),
    )
    img = Image.alpha_composite(img, rim)
    img.putalpha(mask)
    out = img.resize((size, size), Image.LANCZOS)
    if size <= 48:
        out = out.filter(ImageFilter.UnsharpMask(radius=0.6, percent=90, threshold=2))
    return out


def main():
    argparse.ArgumentParser(description=__doc__.splitlines()[0]).parse_args()
    src = Image.open(SRC).convert("RGBA")
    frames = [make_rounded(src, s) for s in SIZES]
    # Save largest frame first with explicit pre-rendered mip sizes so small icons stay crisp.
    frames[-1].save(ICO, format="ICO", sizes=[(s, s) for s in SIZES], append_images=frames[:-1])
    frames[-1].save(PNG, optimize=True)
    make_rounded(src, 128).save(SHARE, optimize=True)
    print(f"wrote {ICO.relative_to(ROOT)}, {PNG.relative_to(ROOT)} and {SHARE.relative_to(ROOT)}")


if __name__ == "__main__":
    main()

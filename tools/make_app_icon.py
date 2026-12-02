#!/usr/bin/env python3
"""Make the application icon from the project logo: the castle emblem of docs/images/openrealm.png, white on the
web icon's navy (port/web/site/icons), in a rounded square.

Writes dist-scripts/windows/open-work-work.ico, which windres embeds in openwarcraft3.exe (SDL2 takes the window
and taskbar icon from it), and dist-scripts/linux/open-work-work.png, the AppImage's icon. Run by hand after the logo
changes and commit both; needs Pillow (pip install pillow).

    python3 tools/make_app_icon.py
"""
import argparse
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
LOGO = ROOT / "docs/images/openrealm.png"
ICO = ROOT / "dist-scripts/windows/open-work-work.ico"
PNG = ROOT / "dist-scripts/linux/open-work-work.png"
NAVY, WHITE = (11, 18, 32), (255, 255, 255)
EMBLEM = (386, 8, 1146, 628)  # logo pixels: compass points left/right/top, down to the top of the lettering
CANVAS = 800                  # square the emblem sits in before scaling; leaves a small navy margin
SIZES = (16, 20, 24, 32, 40, 48, 64, 128, 256)


def make_icon():
    src = Image.open(LOGO).convert("L")
    # The white page around the logo becomes navy; white inside the black outlines stays white.
    mask = src.point(lambda v: 255 if v > 128 else 0)
    ImageDraw.floodfill(mask, (0, 0), 128)
    lum = ImageChops.subtract(src, mask.point(lambda v: 255 if v == 128 else 0))
    logo = Image.merge("RGB", [lum.point(lambda v, a=a, b=b: a + (b - a) * v // 255) for a, b in zip(NAVY, WHITE)])
    emblem = logo.crop(EMBLEM)
    icon = Image.new("RGB", (CANVAS, CANVAS), NAVY)
    icon.paste(emblem, ((CANVAS - emblem.width) // 2, (CANVAS - emblem.height) // 2 + 10))
    corners = Image.new("L", icon.size, 0)
    ImageDraw.Draw(corners).rounded_rectangle((0, 0, CANVAS - 1, CANVAS - 1), radius=CANVAS // 6, fill=255)
    icon = icon.convert("RGBA")
    icon.putalpha(corners)
    return icon.resize((256, 256), Image.LANCZOS)


def main():
    argparse.ArgumentParser(description=__doc__.splitlines()[0]).parse_args()
    icon = make_icon()
    icon.save(ICO, sizes=[(s, s) for s in SIZES])
    icon.save(PNG, optimize=True)
    print(f"wrote {ICO.relative_to(ROOT)} and {PNG.relative_to(ROOT)}")


if __name__ == "__main__":
    main()

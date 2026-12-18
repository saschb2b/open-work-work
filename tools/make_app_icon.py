#!/usr/bin/env python3
"""Make the application icons from docs/images/open-work-work-icon.png, masked to a crisp rounded square with a subtle
inner bevel rim.

Writes:
  - dist-scripts/windows/open-work-work.ico  embedded in openwarcraft3.exe and the NSIS installer (16..256 px)
  - dist-scripts/linux/open-work-work.png    AppImage and desktop icon (256 px)
  - share/open-work-work-icon.png            in-app launcher title-bar and SDL window icon (128 px)
  - packaging/android/res/mipmap-*           Android legacy & adaptive launcher icons (mdpi..xxxhdpi)
  - packaging/android/res/drawable-xhdpi/tv_banner.png  Android TV / handheld leanback banner (320x180)
  - dist-scripts/portmaster/cover.png        PortMaster handheld cover artwork (512x512)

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
ANDROID_RES = ROOT / "packaging/android/res"
PORTMASTER_COVER = ROOT / "dist-scripts/portmaster/cover.png"
SIZES = (16, 20, 24, 32, 40, 48, 64, 128, 256)
ANDROID_DENSITIES = (
    ("mdpi", 48, 108),
    ("hdpi", 72, 162),
    ("xhdpi", 96, 216),
    ("xxhdpi", 144, 324),
    ("xxxhdpi", 192, 432),
)
ANDROID_BG_HEX = "#0b0d11"
ANDROID_BG_RGB = (11, 13, 17)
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


def make_android_foreground(src: Image.Image, size: int) -> Image.Image:
    """Place the emblem inside the 66/108 adaptive-icon safe zone so launcher masks never clip it."""
    canvas = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    inner = int(round(size * 66 / 108))
    badge = make_rounded(src, inner)
    offset = (size - inner) // 2
    canvas.alpha_composite(badge, (offset, offset))
    return canvas


def make_android_banner(src: Image.Image) -> Image.Image:
    """Create a 320x180 Android TV / handheld leanback banner from the Open Work Work emblem."""
    w, h = 320, 180
    banner = Image.new("RGBA", (w, h), (*ANDROID_BG_RGB, 255))
    draw = ImageDraw.Draw(banner)
    for y in range(h):
        t = y / (h - 1)
        r = int(round(11 + 12 * (1 - t)))
        g = int(round(13 + 16 * (1 - t)))
        b = int(round(17 + 26 * (1 - t)))
        draw.line((0, y, w - 1, y), fill=(r, g, b, 255))
    draw.rectangle((4, 4, w - 5, h - 5), outline=(216, 178, 108, 110), width=2)
    emblem_size = 128
    emblem = make_rounded(src, emblem_size)
    banner.alpha_composite(emblem, ((w - emblem_size) // 2, (h - emblem_size) // 2))
    return banner.convert("RGB")


def make_portmaster_cover(src: Image.Image) -> Image.Image:
    """Create 512x512 PortMaster cover artwork from the Open Work Work emblem."""
    size = 512
    cover = Image.new("RGBA", (size, size), (*ANDROID_BG_RGB, 255))
    draw = ImageDraw.Draw(cover)
    for y in range(size):
        t = y / (size - 1)
        r = int(round(11 + 14 * (1 - t)))
        g = int(round(13 + 18 * (1 - t)))
        b = int(round(17 + 28 * (1 - t)))
        draw.line((0, y, size - 1, y), fill=(r, g, b, 255))
    draw.rectangle((10, 10, size - 11, size - 11), outline=(216, 178, 108, 130), width=4)
    emblem_size = 384
    emblem = make_rounded(src, emblem_size)
    cover.alpha_composite(emblem, ((size - emblem_size) // 2, (size - emblem_size) // 2))
    return cover.convert("RGB")


def write_android_resources(src: Image.Image) -> None:
    for density, legacy_px, fg_px in ANDROID_DENSITIES:
        folder = ANDROID_RES / f"mipmap-{density}"
        folder.mkdir(parents=True, exist_ok=True)
        make_rounded(src, legacy_px).save(folder / "ic_launcher.png", optimize=True)
        make_android_foreground(src, fg_px).save(folder / "ic_launcher_foreground.png", optimize=True)
    anydpi = ANDROID_RES / "mipmap-anydpi-v26"
    anydpi.mkdir(parents=True, exist_ok=True)
    (anydpi / "ic_launcher.xml").write_text(
        '<?xml version="1.0" encoding="utf-8"?>\n'
        '<!-- Generated by tools/make_app_icon.py -->\n'
        '<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n'
        '    <background android:drawable="@color/ic_launcher_background" />\n'
        '    <foreground android:drawable="@mipmap/ic_launcher_foreground" />\n'
        '</adaptive-icon>\n',
        encoding="utf-8",
        newline="\n",
    )
    values = ANDROID_RES / "values"
    values.mkdir(parents=True, exist_ok=True)
    (values / "ic_launcher.xml").write_text(
        '<?xml version="1.0" encoding="utf-8"?>\n'
        '<!-- Generated by tools/make_app_icon.py -->\n'
        '<resources>\n'
        f'    <color name="ic_launcher_background">{ANDROID_BG_HEX}</color>\n'
        '</resources>\n',
        encoding="utf-8",
        newline="\n",
    )
    drawable = ANDROID_RES / "drawable-xhdpi"
    drawable.mkdir(parents=True, exist_ok=True)
    make_android_banner(src).save(drawable / "tv_banner.png", optimize=True)


def main():
    argparse.ArgumentParser(description=__doc__.splitlines()[0]).parse_args()
    src = Image.open(SRC).convert("RGBA")
    frames = [make_rounded(src, s) for s in SIZES]
    # Save largest frame first with explicit pre-rendered mip sizes so small icons stay crisp.
    frames[-1].save(ICO, format="ICO", sizes=[(s, s) for s in SIZES], append_images=frames[:-1])
    frames[-1].save(PNG, optimize=True)
    make_rounded(src, 128).save(SHARE, optimize=True)
    write_android_resources(src)
    PORTMASTER_COVER.parent.mkdir(parents=True, exist_ok=True)
    make_portmaster_cover(src).save(PORTMASTER_COVER, optimize=True)
    print(
        f"wrote {ICO.relative_to(ROOT)}, {PNG.relative_to(ROOT)}, {SHARE.relative_to(ROOT)}, "
        f"{ANDROID_RES.relative_to(ROOT)} and {PORTMASTER_COVER.relative_to(ROOT)}"
    )


if __name__ == "__main__":
    main()

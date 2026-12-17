"""tools/oww.py compare and shot --base: show a change and measure it.

  tools/oww.py compare A.jpg B.jpg [C.jpg] [--labels Before,After,Retail] [--crop x,y,w,h] [--zoom N] [-o out.jpg]
  tools/oww.py shot [START] ... --base [REF]

`compare` writes one labelled side-by-side JPEG (1280 px wide at most, quality 85, what a pull request's table
wants) and prints how much A and B differ: the mean and largest channel difference, the share of pixels that differ
by more than --threshold, and the box around them in A's full-image coordinates. --crop cuts the same region out of
every picture (scaled for a picture of another size), --zoom N then enlarges it N times without smoothing.
With a third picture, also measure the distance of A and B from that reference on A's pixel grid.

`shot --base [REF]` also captures the same scene with a build of REF (default: the merge-base of HEAD with
origin/dev). That build lives in one git worktree that every worktree of the repository shares, the main
checkout's build/baseline/src (tools/oww_shared.py), detached at REF and kept between runs, so a run costs only an
incremental build, not a full one per worktree. A lock lets one session check it out, build and shoot at a time. With Pillow it also writes a Before | After compare.

Pillow is needed for pictures; without it these commands say so and stop (docs/pull-requests.md#pictures).
"""

from __future__ import annotations

import argparse
import os
import subprocess
import time
from pathlib import Path

import oww
import oww_shared

LABELS = ("Before", "After", "Retail 1.29.2")
WIDTH = 1280  # a table cell shows about 400 px; the release notes reuse these files
QUALITY = 85
THRESHOLD = 16  # a channel difference below this is JPEG noise, not a change
GAP = 8
STRIP = 34  # the label strip above each picture, in px of the final picture
BACKGROUND = (24, 24, 24)


def pillow():
    """Pillow's Image, ImageChops, ImageDraw and ImageFont, or a clear stop."""
    try:
        from PIL import Image, ImageChops, ImageDraw, ImageFont
    except ImportError:
        raise SystemExit("this needs Pillow: python3 -m pip install Pillow (or the python3-pil package)") from None
    return Image, ImageChops, ImageDraw, ImageFont


def parse_crop(text: str) -> tuple[int, int, int, int]:
    try:
        x, y, w, h = (int(v) for v in text.split(","))
    except ValueError:
        raise SystemExit(f"--crop {text!r}: want x,y,w,h in pixels") from None
    if w <= 0 or h <= 0 or x < 0 or y < 0:
        raise SystemExit(f"--crop {text!r}: x and y at least 0, w and h above 0")
    return x, y, w, h


def crop_box(crop: tuple[int, int, int, int], first: tuple[int, int], size: tuple[int, int]) -> tuple[int, ...]:
    """The crop in a picture of `size`, given in the first picture's pixels (retail runs at 1024x768)."""
    sx, sy = size[0] / first[0], size[1] / first[1]
    x, y, w, h = crop
    box = (round(x * sx), round(y * sy), round((x + w) * sx), round((y + h) * sy))
    if box[2] > size[0] or box[3] > size[1]:
        raise SystemExit(f"--crop {x},{y},{w},{h} reaches past a {size[0]}x{size[1]} picture")
    return box


def difference(a, b, threshold: int = THRESHOLD) -> dict:
    """How two RGB pictures of one size differ: mean and max channel difference, the pixels any channel of which
    differs by more than threshold, and their bounding box (x, y, w, h) or None."""
    _, ImageChops, _, _ = pillow()
    diff = ImageChops.difference(a, b)
    hist = diff.histogram()  # 256 bins per channel
    total = a.width * a.height
    mean = sum(i * n for c in range(3) for i, n in enumerate(hist[c * 256:(c + 1) * 256])) / (3 * total)
    peak = max(hi for _, hi in diff.getextrema())
    r, g, bl = (band.point(lambda v: 255 if v > threshold else 0) for band in diff.split())
    mask = ImageChops.lighter(ImageChops.lighter(r, g), bl)
    changed = mask.histogram()[255]
    box = mask.getbbox()
    return {"mean": mean, "max": peak, "changed": changed, "total": total,
            "box": (box[0], box[1], box[2] - box[0], box[3] - box[1]) if box else None}


def describe(d: dict, offset: tuple[int, int] = (0, 0), threshold: int = THRESHOLD) -> str:
    if not d["changed"] and not d["max"]:
        return "identical"
    share = 100.0 * d["changed"] / d["total"]
    text = (f"mean {d['mean']:.2f}, max {d['max']}; {d['changed']} pixels ({share:.2f}%) differ by more than "
            f"{threshold}")
    if d["box"]:
        x, y, w, h = d["box"]
        text += f", in {x + offset[0]},{y + offset[1]},{w},{h} (x,y,w,h)"
    return text


def label_font(ImageFont, size: int):
    try:
        return ImageFont.load_default(size=size)  # Pillow 10.1 and later: a scalable font
    except TypeError:
        return ImageFont.load_default()


def compose(paths: list[Path], labels: list[str] | None = None, crop: tuple[int, int, int, int] | None = None,
            zoom: int = 1, width: int = WIDTH, out: Path | None = None,
            threshold: int = THRESHOLD) -> tuple[Path, str]:
    """Write the labelled side-by-side picture of paths; answer its path and what A and B differ by."""
    Image, _, ImageDraw, ImageFont = pillow()
    if not 2 <= len(paths) <= 3:
        raise SystemExit("compare takes two or three pictures")
    labels = list(labels or LABELS[:len(paths)])
    if len(labels) != len(paths):
        raise SystemExit(f"{len(labels)} labels for {len(paths)} pictures")
    if zoom < 1:
        raise SystemExit("--zoom is a whole number from 1")
    images = []
    for path in paths:
        try:
            with Image.open(path) as image:
                images.append(image.convert("RGB"))
        except OSError as error:
            raise SystemExit(f"{path}: {error}") from None
    first = images[0].size
    offset = (crop[0], crop[1]) if crop else (0, 0)
    if crop:
        images = [image.crop(crop_box(crop, first, image.size)) for image in images]
    a = images[0]
    lines = []
    measured = [a]
    for name, image in zip("BC", images[1:]):
        if image.size != a.size:
            lines.append(f"note: {name} is {image.width}x{image.height}, A {a.width}x{a.height}; "
                         f"{name} was scaled to A to measure")
            image = image.resize(a.size, Image.LANCZOS)
        measured.append(image)
    b = measured[1]
    lines.insert(0, f"{labels[0]} vs {labels[1]}: {describe(difference(a, b, threshold), offset, threshold)}")
    if len(measured) == 3:
        old, new = (difference(image, measured[2], threshold) for image in (a, b))
        lines.append(f"{labels[0]} -> {labels[1]} vs {labels[2]}: mean {old['mean']:.2f} -> {new['mean']:.2f}, "
                     f"max {old['max']} -> {new['max']}, pixels > {threshold}: {old['changed']} -> {new['changed']}")
    if zoom > 1:
        images = [image.resize((image.width * zoom, image.height * zoom), Image.NEAREST) for image in images]
    height = images[0].height
    panels = [image.resize((round(image.width * height / image.height), height), Image.LANCZOS)
              if image.height != height else image for image in images]
    gaps = GAP * (len(panels) - 1)
    scale = min(1.0, (width - gaps) / sum(p.width for p in panels))  # the gaps keep their width
    if scale < 1.0:
        panels = [p.resize((max(1, round(p.width * scale)), max(1, round(p.height * scale))), Image.LANCZOS)
                  for p in panels]
    sheet = Image.new("RGB", (sum(p.width for p in panels) + GAP * (len(panels) - 1),
                              STRIP + max(p.height for p in panels)), BACKGROUND)
    draw = ImageDraw.Draw(sheet)
    font = label_font(ImageFont, 20)
    x = 0
    for panel, label in zip(panels, labels):
        sheet.paste(panel, (x, STRIP))
        draw.text((x + 8, 6), label, fill=(240, 240, 240), font=font)
        x += panel.width + GAP
    if out is None:
        out = oww.SHOTS / "compare" / f"{time.strftime('%Y%m%d-%H%M%S')}.jpg"
    out.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(out, "JPEG", quality=QUALITY, optimize=True)
    lines.insert(0, f"compare: {out} ({sheet.width}x{sheet.height})")
    return out, "\n".join(lines)


def git(*args: str, cwd: Path = oww.ROOT) -> str:
    proc = subprocess.run(["git", *args], cwd=cwd, capture_output=True, text=True, encoding="utf-8")
    if proc.returncode:
        raise SystemExit(f"git {' '.join(args)}: {(proc.stderr or proc.stdout).strip()}")
    return proc.stdout.strip()


def baseline_commit(ref: str | None) -> str:
    """REF's commit, or the merge-base of HEAD with origin/dev: what this branch started from."""
    if ref:
        return git("rev-parse", "--verify", f"{ref}^{{commit}}")
    return git("merge-base", "HEAD", "origin/dev")


def baseline_dir(root: Path = oww.ROOT) -> Path:
    return oww_shared.shared_build(root) / "baseline" / "src"


def baseline_checkout(sha: str, src: Path) -> None:
    """The shared baseline checkout src, detached at sha. It is a cache: local changes there are thrown away."""
    if (src / ".git").exists():
        git("checkout", "--detach", "--force", "--quiet", sha, cwd=src)
        return
    git("worktree", "prune")
    src.parent.mkdir(parents=True, exist_ok=True)
    git("worktree", "add", "--detach", "--quiet", str(src), sha)


def baseline_build(src: Path) -> tuple[Path | None, str]:
    cc_args, cc_env = oww.ccache_setup(root=src)  # an older commit is mostly a cache hit
    cmd, env = oww.make_command([f"-j{os.cpu_count() or 4}", *cc_args, "build"])
    env.update(cc_env)
    started = time.time()
    proc = oww.run_owned(cmd, cwd=src, env=env)
    out = proc.stdout + proc.stderr
    log = oww.keep_log("baseline-make", out)
    head = f"baseline make build: {'ok' if proc.returncode == 0 else f'exit {proc.returncode}'} " \
           f"in {time.time() - started:.0f}s; log {log}"
    binary = src / "build" / "bin" / f"openwarcraft3{oww.EXE}"
    if proc.returncode or not binary.exists():
        return None, "\n".join([head, *oww.complaints_of(out.splitlines())])
    return binary, head


def shot_with_base(args: argparse.Namespace, extra: list[str]) -> int:
    """`shot ... --base [REF]`: the scene with this checkout's build (After) and with REF's (Before)."""
    import oww_input
    sha = baseline_commit(args.base or None)
    do = oww_input.read_script(args.do, args.do_file)  # an input script runs on both builds: its last shot each
    after, text = oww.shot(args.start, args.roc, args.frame, args.size, extra, args.hidden, args.home, do=do)
    print("after: " + text)
    src = baseline_dir()
    with oww_shared.locked(src.parent / "src.lock", "the shared baseline build"):  # held until its shot is taken
        baseline_checkout(sha, src)
        binary, text = baseline_build(src)
        print(f"baseline {sha[:12]} in {src}: {text}")
        if binary is None:
            return 1
        before, text = oww.shot(args.start, args.roc, args.frame, args.size, extra, args.hidden, args.home, binary,
                                do=do)
    print("before: " + text)
    if not (before and after):
        return 1
    try:
        pillow()
    except SystemExit as missing:
        print(f"no compare picture: {missing}")
        return 0
    _, text = compose([before, after], ["Before", "After"], out=after.parent.parent / "compare.jpg")  # beside log.txt
    print(text)
    return 0


def run(args: argparse.Namespace) -> int:
    paths = [Path(p) for p in args.pictures]
    labels = [s.strip() for s in args.labels.split(",")] if args.labels else None
    crop = parse_crop(args.crop) if args.crop else None
    _, text = compose(paths, labels, crop, args.zoom, args.width, Path(args.out) if args.out else None,
                      args.threshold)
    print(text)
    return 0

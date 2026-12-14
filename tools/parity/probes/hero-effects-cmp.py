#!/usr/bin/env python3
"""Compare hero-effect traces: python3 tools/parity/probes/hero-effects-cmp.py STEM [--all]

Reads build/parity/hero-effects/STEM.retail.txt and STEM.native.txt (from hero-effects-run.py).

Lines are matched per round with their t= removed and numbers rounded; matched lines whose times differ by more
than TOL are listed, then lines only one side has. move/invul lines are skipped unless --all.
"""
import re
import sys
from collections import defaultdict
from pathlib import Path

OUT = Path(__file__).resolve().parents[3] / "build" / "parity" / "hero-effects"
TOL = 0.25
SKIP = ("move ", "invul ", "end ", "speed ")


def norm(rest):
    # known: #1657 (no-target spell target), #1663 (fractional damage), #1664 (GetUnitMoveSpeed)
    rest = re.sub(r"tgt=\dC\b", "tgt=-", rest)
    if rest.startswith("sum "):  # #1683: Blz weapon natives are 1-based in 1.29.2
        rest = re.sub(r" dmg=\S+ cd=\S+", "", rest)
    rest = re.sub(r"^(dmg \S+ )(-?\d+)\.\d+", r"\1\2", rest)
    rest = re.sub(r"sum=(-?\d+)\.\d+", r"sum=\1", rest)
    rest = re.sub(r"(mana|mp)=(-?\d+)", lambda m: f"{m.group(1)}~{round(int(m.group(2)) / 3)}", rest)
    rest = re.sub(r"^mana (\S+) (-?[\d.]+)", lambda m: f"mana {m.group(1)} {round(float(m.group(2)) / 2)}", rest)
    rest = re.sub(r"cd=(-?[\d.]+)", lambda m: f"cd~{round(float(m.group(1)))}", rest)
    rest = re.sub(r"(first|last)=[\d.]+", r"\1=*", rest)
    return re.sub(r"(-?\d+\.\d+?)0+\b", r"\1", rest)


def load(path, all_):
    out = defaultdict(lambda: defaultdict(list))
    names = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        parts = line.split(" ", 1)
        if len(parts) < 2 or not parts[0].isdigit():
            continue
        r, rest = int(parts[0]), parts[1]
        if rest.startswith("round "):
            names[r] = rest[6:]
        if not all_ and rest.startswith(SKIP):
            continue
        m = re.search(r" t=(-?[\d.]+)", rest)
        t = float(m.group(1)) if m else None
        key = norm(re.sub(r" t=-?[\d.]+", "", rest))
        out[r][key].append(t)
    return out, names


def main():
    name = sys.argv[1]
    all_ = "--all" in sys.argv
    ret, names = load(OUT / f"{name}.retail.txt", all_)
    nat, _ = load(OUT / f"{name}.native.txt", all_)
    for r in sorted(set(ret) | set(nat)):
        rows = []
        a, b = ret.get(r, {}), nat.get(r, {})
        for k in sorted(set(a) | set(b)):
            ta, tb = sorted(x for x in a.get(k, []) if x is not None), sorted(x for x in b.get(k, []) if x is not None)
            na, nb = len(a.get(k, [])), len(b.get(k, []))
            if na != nb:
                rows.append(f"  count {na} vs {nb}: {k}  R{ta[:4]} N{tb[:4]}")
            elif any(abs(x - y) > TOL for x, y in zip(ta, tb)):
                rows.append(f"  time: {k}  R{ta[:4]} N{tb[:4]}")
        print(f"== round {r} {names.get(r, '')}: {len(rows)} differences")
        print("\n".join(rows))


if __name__ == "__main__":
    main()

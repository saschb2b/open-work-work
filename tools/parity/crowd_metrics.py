#!/usr/bin/env python3
"""Crowd metrics of a crowd-melee.j trace: how much the units of a melee blob rock back and forth, and how many of
them get to swing. Reads the retail reference and/or the native comparison.json that `tools/oww.py parity
tools/parity/probes/crowd-melee.j` writes, or a raw list of PROBE rows (one per line).

  python3 tools/parity/crowd_metrics.py build/parity/crowd-melee/comparison.json

A reversal is a step (0.1 s) that runs against the unit's previous moving step (angle above 120 degrees, both
steps at least MOVING units long). docs/games/warcraft-3/crowd-melee.md has what 1.29.2 measured."""
import json
import math
import sys
from pathlib import Path

MOVING = 3.0  # world units a tick; a shorter step is standing (a Footman walks 27)
REVERSE = -0.5  # cosine; consecutive steps more than 120 degrees apart reverse
CHECKS = (50, 100, 150, 200, 250)  # ticks after the order at which the engaged count is read


def parse(rows):
    pos, swings = {}, {}
    for row in rows:
        f = row.split()
        if len(f) >= 5 and f[1] == "P":
            pos.setdefault(int(f[2]), []).append((int(f[0]), float(f[3]), float(f[4])))
        elif len(f) >= 3 and f[1] == "A":
            swings.setdefault(int(f[2]), int(f[0]))
    return pos, swings


def unit_metrics(track):
    steps = [(b[1] - a[1], b[2] - a[2]) for a, b in zip(track, track[1:])]
    moving = [s for s in steps if math.hypot(*s) >= MOVING]
    rev = sum(1 for a, b in zip(moving, moving[1:])
              if (a[0] * b[0] + a[1] * b[1]) / (math.hypot(*a) * math.hypot(*b)) < REVERSE)
    path = sum(math.hypot(*s) for s in steps)
    return rev, path, len(steps) - len(moving)


def metrics(rows):
    pos, swings = parse(rows)
    per = {i: unit_metrics(t) for i, t in pos.items()}
    revs = sorted(r for r, _, _ in per.values())
    return {
        "units": len(per),
        "reversals": sum(revs),
        "wigglers": sum(1 for r in revs if r >= 5),
        "worst": revs[-1] if revs else 0,
        "path": round(sum(p for _, p, _ in per.values()) / max(1, len(per))),
        "engaged": {t: sum(1 for s in swings.values() if s <= t) for t in CHECKS},
    }


def load(path):
    path = Path(path)
    if path.suffix == ".json":
        doc = json.loads(path.read_text(encoding="utf-8"))
        out = {"native": doc["rows"]}
        ref = Path(doc.get("reference", ""))
        if ref.is_file():
            out["retail"] = json.loads(ref.read_text(encoding="utf-8"))["rows"]
        return out
    return {path.stem: [line.strip() for line in path.read_text(encoding="utf-8").splitlines() if line.strip()]}


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    for arg in sys.argv[1:]:
        for name, rows in load(arg).items():
            m = metrics(rows)
            engaged = " ".join(f"{t / 10:.0f}s:{n}" for t, n in m["engaged"].items())
            print(f"{name:7} units {m['units']} reversals {m['reversals']} (units with >=5: {m['wigglers']}, "
                  f"worst {m['worst']}) mean path {m['path']} engaged {engaged}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

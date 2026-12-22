#!/usr/bin/env python3
"""Route traces in 1.29.2 and Open Work Work from one probe script (issue #594, docs/games/warcraft-3/route-traces.md).

  route_probe.py build [--out DIR]          splice probes/routes.j into the player's own stock melee maps
  route_probe.py oww [--out DIR]            play the built maps in Open Work Work, headless; traces to DIR/oww/
  route_probe.py compare RETAIL OWW         per scene and unit: arrival, path length, end point, largest gap

Retail plays the same built maps with `Warcraft III.exe -window -loadfile <map>` under Wine; PreloadGenEnd writes
routes-<map>.txt to its Documents/Warcraft III/CustomMapData (the method is in pathing-footprint.md). No map is kept
in the repository: build makes them from the player's data each time.
"""
import argparse
import math
import os
import re
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import oww  # noqa: E402

PROBE = HERE / "probes" / "routes.j"
MAPS = {  # probe name: stock map, as the data folder holds it
    "lt": "Maps/(4)LostTemple.w3m",
    "echo": "Maps/FrozenThrone/(2)EchoIsles.w3x",
}
SCENE_SECONDS = 200  # game seconds; the longest probe (lt) ends its last scene at 193 s
LINE = re.compile(r'PROBE t=\s*([-\d.]+) (\S+) (\S) (.*)')
NEAR = 300.0  # world units; "near the goal": a 12-Footman block's members all stand within this of their point


def splice(script: str, probe: str, name: str | None = None, melee: bool = False) -> str:
    """The map's war3map.j with the probe in: its globals, its functions before main, main without the melee
    triggers and ending in Route_Start(name). With melee the map's own game goes on beside the probe."""
    block = re.search(r'^// globals\n(.*?)^// endglobals', probe, re.S | re.M)
    # Generated JASS marks library boundaries with "//endglobals from ...".
    end = re.search(r'^[ \t]*endglobals\b', script, re.M)
    if not block or not end or "\nfunction main takes" not in script:
        raise SystemExit("probe or map script has no globals block or no main")
    decls = "".join(line[2:].lstrip() + "\n" for line in block.group(1).splitlines())
    script = script[:end.start()] + decls + script[end.start():]
    head, main = script.split("\nfunction main takes", 1)
    body, rest = main.split("\nendfunction", 1)
    if not melee:
        body = re.sub(r'\n\s*call (InitCustomTriggers|RunInitializationTriggers)\(\s*\)', "", body)
    start = 'Probe_Start()' if name is None else f'Route_Start("{name}")'
    return head + "\n" + probe + "\nfunction main takes" + body + f'\n    call {start}' + \
        "\nendfunction" + rest


def build(args) -> int:
    data, out = oww.data_dir(), Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    tools = oww.ROOT / "build" / "bin"
    probe = PROBE.read_text(encoding="utf-8")
    for name, rel in MAPS.items():
        stock = data / rel
        got = oww.run_owned([str(tools / f"mpqtool{oww.EXE}"), "-mpq", str(stock), "cat", "war3map.j"],
                            timeout=60, env=oww.tool_env())
        if got.returncode or "function main" not in got.stdout:
            print(f"{stock}: no war3map.j ({got.stderr.strip()})")
            return 1
        script = out / f"routes-{name}.j"
        script.write_text(splice(got.stdout, probe, name), encoding="utf-8", newline="\n")
        target = out / f"routes-{name}{stock.suffix}"
        made = oww.run_owned([str(tools / f"maptool{oww.EXE}"), "-script", str(stock), "-data", str(data / "War3.mpq"),
                              "-data", str(data / "War3x.mpq"), "-j", str(script), "-save", str(target)],
                             timeout=120, env=oww.tool_env())
        if made.returncode or not target.exists():
            print(f"{target}: maptool failed\n{made.stdout}{made.stderr}")
            return 1
        print(target)
    return 0


def play(args) -> int:
    """Each built map in a hidden, fast-forwarded game with a private user folder, so the traces land in out/oww."""
    oww.stop_on_signals()
    # The engine ignores a relative XDG_DATA_HOME (as the XDG spec says) and would write into the player's own folder.
    data, out = oww.data_dir(), Path(args.out).resolve()
    home = out / "oww-home"
    game = home / "warcraft-3"
    (game / "Maps").mkdir(parents=True, exist_ok=True)
    (out / "oww").mkdir(exist_ok=True)
    env = {**oww.tool_env(), "XDG_DATA_HOME": str(home), "APPDATA": str(home), "RECOMPLAUNCHER_DATA": ""}
    failed = 0
    for name, rel in MAPS.items():
        built = out / f"routes-{name}{Path(rel).suffix}"
        if not built.exists():
            print(f"{built}: missing; run build first")
            return 1
        shutil.copy(built, game / "Maps" / built.name)
        trace = game / "CustomMapData" / f"routes-{name}.txt"
        trace.unlink(missing_ok=True)
        # -tft: retail's Warcraft III.exe plays every map, a Reign of Chaos .w3m too, with The Frozen Throne's data.
        cmd = [str(oww.BINARY), "-data", str(data), "-tft", "-com_fast_forward", "+set", "vid_hidden", "1",
               "+map", f"Maps/{built.name}", "+com_frame_limit", str(SCENE_SECONDS * 10 + 600)]
        run = oww.run_owned(cmd, timeout=900, env=env)
        log = oww.keep_log(f"route-probe-{name}", run.stdout + run.stderr)
        if not trace.exists():
            print(f"{name}: no trace (exit {run.returncode}); log {log}")
            failed += 1
            continue
        shutil.copy(trace, out / "oww" / trace.name)
        print(out / "oww" / trace.name)
    return 1 if failed else 0


def parse(path: Path) -> dict:
    return parse_text(Path(path).read_text(encoding="utf-8", errors="replace"))


def parse_text(text: str) -> dict:
    """Read positions, orders and ends by scene and unit. Older E rows omit life."""
    scenes: dict = {}
    for line in text.splitlines():
        m = LINE.search(line)
        if not m:
            continue
        t, scene, kind, rest = float(m.group(1)), m.group(2), m.group(3), m.group(4).rstrip('" )').split()
        if kind == "S":
            continue
        unit = scenes.setdefault(scene, {}).setdefault(rest[0], {"pos": [], "orders": [], "end": None})
        if kind == "P":
            unit["pos"].append((t, float(rest[1]), float(rest[2])))
        elif kind == "O":
            unit["orders"].append((t, float(rest[1]), float(rest[2])))
        elif kind == "E":
            unit["end"] = (float(rest[1]), float(rest[2]), int(rest[3]))
            if len(rest) > 4:
                unit["life"] = float(rest[4])
        elif kind == "B":
            unit["end"] = (float(rest[1]), float(rest[2]), 0)
    return scenes


def segment_gap(px: float, py: float, path: list) -> float:
    """Distance from a point to a polyline of (t, x, y)."""
    best = math.inf
    for (_, ax, ay), (_, bx, by) in zip(path, path[1:] or path):
        dx, dy = bx - ax, by - ay
        k = 0.0 if dx == dy == 0 else max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy)))
        best = min(best, math.hypot(px - ax - k * dx, py - ay - k * dy))
    return best


def legs(unit: dict) -> list:
    """One leg per order, up to the next: arrival is its last move as seconds since the order, length the walked
    polyline from where the unit stood when ordered, end where the leg left it (the scene end's for the last)."""
    pos, out = unit["pos"], []
    for i, (t0, tx, ty) in enumerate(unit["orders"]):
        t1 = unit["orders"][i + 1][0] if i + 1 < len(unit["orders"]) else math.inf
        before = [p for p in pos if p[0] <= t0]
        walk = before[-1:] + [p for p in pos if t0 < p[0] <= t1] or pos[-1:]
        length = sum(math.hypot(b[1] - a[1], b[2] - a[2]) for a, b in zip(walk, walk[1:]))
        end = unit["end"] if unit["end"] and t1 == math.inf else (walk[-1][1], walk[-1][2], -1)
        near = next((p[0] - t0 for p in walk if math.hypot(p[1] - tx, p[2] - ty) <= NEAR), None)
        out.append({"arrive": walk[-1][0] - t0, "length": length, "end": end, "walk": walk, "order": (t0, tx, ty),
                    "near": near})
    return out


def seconds(value) -> str:
    return "-" if value is None else f"{value:.1f}"


def spread(legs_: list) -> float:
    """Mean distance of the legs' end points from their centre."""
    cx = sum(leg["end"][0] for leg in legs_) / len(legs_)
    cy = sum(leg["end"][1] for leg in legs_) / len(legs_)
    return sum(math.hypot(leg["end"][0] - cx, leg["end"][1] - cy) for leg in legs_) / len(legs_)


def compare(args) -> int:
    """retail/oww per leg; a building's place; per group of units given one order, the spread where they ended."""
    retail, ours = parse(args.retail), parse(args.oww)
    failed = False
    print(f"retail/oww; near: seconds to come within {NEAR:.0f} of the ordered point; arrive: to the leg's last move; "
          "gap: widest distance between the two paths")
    print(f"{'scene':6} {'unit':14} {'near s':>11} {'arrive s':>11} {'length':>13} {'end retail':>17} {'end oww':>17} "
          f"{'gap':>6}")
    for scene in sorted(set(retail) | set(ours)):
        r_units, o_units = retail.get(scene, {}), ours.get(scene, {})
        groups: dict = {}
        for name in sorted(set(r_units) | set(o_units), key=lambda n: (len(n), n)):
            if name not in r_units or name not in o_units:
                print(f"{scene:6} {name:14} only in {'retail' if name in r_units else 'oww'}")
                continue
            r_u, o_u = r_units[name], o_units[name]
            dead = [side for side, unit in (("retail", r_u), ("oww", o_u)) if "life" in unit and unit["life"] <= 0.405]
            if dead:
                print(f"{scene:6} {name:14} dead in {' and '.join(dead)}")
                failed = True
                continue
            if not r_u["orders"]:
                (rx, ry, _), (ox, oy, _) = r_u["end"], o_u["end"]
                print(f"{scene:6} {name:14} {'placed':>37} {rx:8.0f},{ry:<8.0f} {ox:8.0f},{oy:<8.0f} "
                      f"{math.hypot(rx - ox, ry - oy):6.0f}")
                continue
            for k, (r, o) in enumerate(zip(legs(r_u), legs(o_u))):
                gap = max([segment_gap(x, y, o["walk"]) for _, x, y in r["walk"]] +
                          [segment_gap(x, y, r["walk"]) for _, x, y in o["walk"]] or [0.0])
                label = name if len(r_u["orders"]) == 1 else f"{name}#{k + 1}"
                near = f"{seconds(r['near'])}/{seconds(o['near'])}"
                arrive = f"{r['arrive']:.1f}/{o['arrive']:.1f}"
                print(f"{scene:6} {label:14} {near:>11} {arrive:>11} {r['length']:6.0f}/{o['length']:<6.0f} "
                      f"{r['end'][0]:8.0f},{r['end'][1]:<8.0f} {o['end'][0]:8.0f},{o['end'][1]:<8.0f} {gap:6.0f}")
                groups.setdefault(r["order"], ([], []))[0].append(r)
                groups[r["order"]][1].append(o)
        for (t0, tx, ty), (rg, og) in groups.items():
            if len(rg) > 1:
                print(f"{scene:6} {'spread':14} {spread(rg):7.0f}/{spread(og):<7.0f} {len(rg)} units ordered at "
                      f"{t0:.1f} s to {tx:.0f},{ty:.0f} (mean distance from their centre)")
    return int(failed)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name, fn in (("build", build), ("oww", play)):
        p = sub.add_parser(name)
        p.add_argument("--out", default=str(oww.ROOT / "build" / "parity" / "routes"))
        p.set_defaults(fn=fn)
    p = sub.add_parser("compare")
    p.add_argument("retail")
    p.add_argument("oww")
    p.set_defaults(fn=compare)
    args = ap.parse_args()
    return args.fn(args)


if __name__ == "__main__":
    sys.exit(main())

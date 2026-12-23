#!/usr/bin/env python3
"""Plays one JASS scene with one input script on both engines and prints both traces side by side.

    python3 tools/parity/probes/input-probe.py tools/parity/probes/input-sel-grid.j tools/parity/probes/input-sel-grid.txt

The scene is spliced, with input-lib.j, into a copy of a stock melee map as `tools/oww.py parity` does (its
`// globals` block and Probe_Start); it ends Probe_Start with IP_Begin(seconds). The lib's rows (selection, camera,
orders, resources) are the trace. The script uses the verbs both engines know (docs/running-the-game.md#input-
scripts) at the same --size, plus `hold ctrl|shift|alt|left` and `release ...`; it starts when the map has (ours: once
the start is on screen; retail: when the probe has written input-ready.txt, see input-driver.py). Rows are kept under
build/parity/<scene>/ as retail.rows and native.rows, shots beside them in shots-retail/ and shots-native/. `--side`
plays only one engine and keeps what the other left; `--prefix` names retail's Wine prefix; `--shots` needs ffmpeg
(set OWW_FFMPEG) for retail's.
"""
import argparse
from pathlib import Path
import os
import re
import shutil
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1]))
import oww  # noqa: E402
import oww_parity  # noqa: E402
import oww_retail  # noqa: E402

LIB = HERE / "input-lib.j"
GLOBALS = re.compile(r"^// globals\n(.*?)^// endglobals\n?", re.S | re.M)


def merged(scene: str) -> str:
    """The lib and the scene as one probe: their globals blocks in one, the lib's functions first."""
    lib = LIB.read_text(encoding="utf-8")
    blocks = [m.group(1) for m in map(GLOBALS.search, (lib, scene)) if m]
    body = GLOBALS.sub("", lib, count=1) + GLOBALS.sub("", scene, count=1)
    return "// globals\n" + "".join(blocks) + "// endglobals\n" + body


def rows(path: Path) -> list[str]:
    if not path.exists():
        return [f"(no {path.name})"]
    return re.findall(r'call Preload\(\s*"PROBE (.*?)"\s*\)', path.read_text(encoding="utf-8", errors="replace"))


def ours(script: str) -> str:
    """`hold`/`release` are the scripted-input commands ed_keydown/ed_keyup, or ed_press/ed_release, on our engine."""
    out = []
    for line in script.splitlines():
        stmts = []
        for stmt in line.split("#", 1)[0].split(";"):
            verb, _, arg = stmt.strip().partition(" ")
            if verb in ("hold", "release") and arg.strip() == "left":
                stmt = f"cmd ed_{'press' if verb == 'hold' else 'release'} left"
            elif verb in ("hold", "release"):
                stmt = f"cmd ed_key{'down' if verb == 'hold' else 'up'} {arg.strip()}"
            stmts.append(stmt)
        out.append("; ".join(stmts))
    return "\n".join(out)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("scene", type=Path)
    ap.add_argument("script", type=Path)
    ap.add_argument("--stock", default="Maps/(4)LostTemple.w3m")
    ap.add_argument("--size", default="1024x768")
    ap.add_argument("--side", choices=("both", "retail", "native"), default="both")
    ap.add_argument("--timeout", type=float, default=600.0)
    ap.add_argument("--prefix", type=Path, default=oww_retail.RETAIL / "wine", help="retail's Wine prefix")
    args = ap.parse_args()
    oww.stop_on_signals()
    probe = merged(args.scene.read_text(encoding="utf-8"))
    script = args.script.read_text(encoding="utf-8")
    data = oww.data_dir().resolve()
    root = oww.ROOT / "build" / "parity" / args.scene.stem
    work = root / "work"
    shutil.rmtree(work, ignore_errors=True)
    for side in ("retail", "native") if args.side == "both" else (args.side,):  # the other side's results stay
        shutil.rmtree(root / f"shots-{side}", ignore_errors=True)
        for kind in ("txt", "rows"):
            (root / f"{side}.{kind}").unlink(missing_ok=True)
    work.mkdir(parents=True)
    target = oww_parity.prepare(work, data, data / args.stock, probe)
    out = {}
    if args.side in ("both", "retail"):
        shots = root / "shots-retail"
        for name in ("input-trace.txt", "input-live.txt", "input-ready.txt"):
            for old in oww_retail.result_files(args.prefix.resolve(), name):
                old.unlink()
        env = f"OWW_PROBE_SHOTS={shots} OWW_PROBE_SIZE={args.size}"
        driver = f"{env} python3 {HERE / 'input-driver.py'} {args.script.resolve()}"
        ok, text = oww_retail.run(str(target), result="input-trace.txt", size=args.size, driver=driver, fullscreen=True,
                                  timeout=args.timeout, prefix=args.prefix.resolve())
        print(text)
        found = oww_retail.result_files(args.prefix.resolve(), "input-trace.txt")
        live = oww_retail.result_files(args.prefix.resolve(), "input-live.txt")
        if found or live:
            shutil.copyfile((found or live)[0], root / "retail.txt")
        out["retail"] = rows(root / "retail.txt") if (found or live) else ["(no trace)"]
    if args.side in ("both", "native"):
        home = work / "home"
        (home / "warcraft-3" / "Maps").mkdir(parents=True)
        shutil.copy(target, home / "warcraft-3" / "Maps")
        shot, text = oww.shot(f"Maps/{target.name}", size=args.size, home=str(home),
                              do="wait 2\n" + ours(script))
        print(text)
        (root / "shots-native").mkdir(exist_ok=True)
        for line in text.splitlines():
            if line.startswith("shot ") and Path(line[5:]).exists():
                shutil.copyfile(line[5:], root / "shots-native" / Path(line[5:]).name)
        trace = home / "warcraft-3" / "CustomMapData" / "input-trace.txt"
        live = home / "warcraft-3" / "CustomMapData" / "input-live.txt"
        for found in (trace, live):
            if found.exists():
                shutil.copyfile(found, root / "native.txt")
                break
        out["native"] = rows(root / "native.txt") if (root / "native.txt").exists() else ["(no trace)"]
    for side, lines in out.items():
        (root / f"{side}.rows").write_text("\n".join(lines) + "\n", encoding="utf-8")
        print(f"--- {side} ({len(lines)} rows)")
        print("\n".join(lines))
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Run a probe of custom unit types in 1.29.2 and in our build and compare: empty-unit-fields.j without an argument (#2939).

    python3 tools/parity/probes/empty-unit-fields.py [PROBE.j] [--record]

The probe's XX_Type lines name the types ('h000', "hfoo.umvr=0", several edits with a ; between them). maptool makes
them in that order, the probe's map gets their war3map.w3u, and tools/oww.py parity compares the two engines.
"""
import argparse
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1]))
import oww  # noqa: E402


def types(text: str) -> list[tuple[str, str, str]]:
    """The (id, stock unit, edit) of each custom type; a path's \\\\ is JASS's way to write one backslash."""
    return [(code, *name.replace("\\\\", "\\").split(".", 1)) for code, name in re.findall(r"call \w+_Type\('(\w{4})', \"([^\"]*)\"\)", text)
            if "." in name]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("probe", nargs="?", type=Path, default=HERE / "empty-unit-fields.j")
    ap.add_argument("--record", action="store_true", help="measure 1.29.2 again")
    args = ap.parse_args()
    rows = types(args.probe.read_text(encoding="utf-8"))
    data = ["-data", str(oww.data_dir() / "War3.mpq"), "-data", str(oww.data_dir() / "War3x.mpq")]
    with tempfile.TemporaryDirectory(dir=oww.ROOT / "build") as tmp:
        flat, made, w3u = (os.path.join(tmp, name) for name in ("flat.w3x", "made.w3x", "war3map.w3u"))
        edits = [arg for _, base, _ in rows for arg in ("-new", base)]
        edits += [arg for code, _, edit in rows for one in edit.split(";") for arg in ("-obj", f"{code}.{one}")]
        subprocess.run([oww.MAPTOOL, "-newmap", *data, "-save", flat], check=True, capture_output=True)
        run = subprocess.run([oww.MAPTOOL, "-objects", flat, *data, *edits, "-save", made], capture_output=True, text=True)
        got = re.findall(r"-new \w{4} made (\w{4})", run.stdout + run.stderr)
        if got != [code for code, _, _ in rows]:
            print(run.stdout + run.stderr, "the ids should be", got)
            return 2
        with open(w3u, "wb") as out:
            subprocess.run([oww.MPQTOOL, "-mpq", made, "cat", "war3map.w3u"], check=True, stdout=out)
        mode = "--record" if args.record else "--ensure"
        return subprocess.run([sys.executable, str(HERE.parents[1] / "oww.py"), "parity", str(args.probe), mode,
                               "--timeout", "240", "--import", f"war3map.w3u={w3u}"]).returncode


if __name__ == "__main__":
    sys.exit(main())

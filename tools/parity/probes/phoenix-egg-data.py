#!/usr/bin/env python3
"""The Phoenix pairs of tools/parity/probes/phoenix-egg-data.j (#3077): each a bird, an egg and the ability both have.

    python3 tools/parity/probes/phoenix-egg-data.py build/parity/phoenix-egg-data
    python3 tools/oww.py parity phoenix-egg-data --ensure \\
        --import war3map.w3u=build/parity/phoenix-egg-data/war3map.w3u \\
        --import war3map.w3a=build/parity/phoenix-egg-data/war3map.w3a

Pair n is the bird h00n, the egg h01n and the ability A00n, a copy of Aphx with one field changed.
"""
import argparse
from pathlib import Path
import struct

# The changed field of each pair: its id, kind (0 a whole number, 2 a real, 3 a text), data column and value.
PAIRS = (None, ("adur", 2, 0, 1.5), ("Eme3", 2, 3, 1.5), ("Eme4", 2, 4, 1.5), ("ahdu", 2, 0, 4.0), ("Eme2", 0, 2, 0),
         ("acas", 2, 0, 2.0), ("Eme1", 3, 1, "hrif"), ("Eme2", 0, 2, 1), ("Eme2", 0, 2, 2), ("Eme2", 0, 2, 4))


def mods(fields: list, leveled: bool) -> bytes:
    out = struct.pack("<i", len(fields))
    for field, kind, column, value in fields:
        out += field.encode() + struct.pack("<i", kind) + (struct.pack("<ii", 1, column) if leveled else b"")
        out += value.encode() + b"\0" if kind == 3 else struct.pack("<i" if kind == 0 else "<f", value)
        out += struct.pack("<i", 0)
    return out


def table(objects: list, leveled: bool) -> bytes:
    rows = b"".join(base.encode() + new.encode() + mods(fields, leveled) for base, new, fields in objects)
    return struct.pack("<iii", 1, 0, len(objects)) + rows


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("folder", type=Path)
    folder = ap.parse_args().folder
    folder.mkdir(parents=True, exist_ok=True)
    units, abilities = [], []
    for n, change in enumerate(PAIRS):
        c = f"{n:x}"
        listed = [("uabi", 3, 0, f"A00{c},ACmi,ACrk")]
        units += [("hphx", f"h00{c}", listed), ("hpxe", f"h01{c}", listed)]
        fields = [("Eme1", 3, 1, f"h00{c}"), ("Emeu", 3, 0, f"h01{c}")]
        if change:
            fields = [f for f in fields if f[0] != change[0]] + [change]
        abilities.append(("Aphx", f"A00{c}", fields))
    (folder / "war3map.w3u").write_bytes(table(units, False))
    (folder / "war3map.w3a").write_bytes(table(abilities, True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

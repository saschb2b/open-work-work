#!/usr/bin/env python3
"""The custom items of tools/parity/probes/item-aims.j (#2995): carried potions with a rune's ability or a map's own.

    python3 tools/parity/probes/item-aims.py build/parity/item-aims
    python3 tools/oww.py parity build/parity/item-aims/item-aims-custom.j --ensure --timeout 120 \\
        --import war3map.w3t=build/parity/item-aims/war3map.w3t --import war3map.w3a=build/parity/item-aims/war3map.w3a

Writes the item and ability tables (copies of the Potion of Healing that name one ability each) and the probe with
these items in place of the stock ones. A000 and A001 are unchanged copies of the Healing Salve's and the Wand of
Negation's ability under an id of their own.
"""
import argparse
from pathlib import Path
import re
import struct

HERE = Path(__file__).resolve().parent
ABILITIES = (("AIrl", "A000"), ("AIdi", "A001"))
ITEMS = ("APdi", "Aspp", "APwt", "A000", "A001", "APrl", "ANse", "APsa", "APmr", "APra", "APh1", "AIrv", "AIrb", "AIsm",
         "AIgo", "AIaa")


def mods(fields: list, leveled: bool) -> bytes:
    """String fields of one object; an ability's also carry a level and a data column."""
    out = struct.pack("<i", len(fields))
    for field, text in fields:
        out += field.encode() + struct.pack("<i", 3) + (struct.pack("<ii", 0, 0) if leveled else b"")
        out += text.encode() + b"\0" + struct.pack("<i", 0)
    return out


def table(objects: list, leveled: bool) -> bytes:
    """A version 1 object file with no changed stock objects and these custom ones: (base id, new id, fields)."""
    rows = b"".join(base.encode() + new.encode() + mods(fields, leveled) for base, new, fields in objects)
    return struct.pack("<iii", 1, 0, len(objects)) + rows


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("folder", type=Path)
    folder = ap.parse_args().folder
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "war3map.w3a").write_bytes(table([(base, new, [("anam", new)]) for base, new in ABILITIES], True))
    items = [("phea", f"I{n:03}", [("iabi", code), ("unam", code)]) for n, code in enumerate(ITEMS)]
    (folder / "war3map.w3t").write_bytes(table(items, False))
    adds = "".join(f"    call IA_Add(\"{fields[0][1]}\", '{new}')\n" for _, new, fields in items)
    probe = (HERE / "item-aims.j").read_text(encoding="utf-8").replace("item-aims.txt", "item-aims-custom.txt")
    probe = re.sub(r"(?m)^    call IA_Add\(.*\n", "", probe)
    probe = probe.replace("function IA_Items takes nothing returns nothing\n",
                          "function IA_Items takes nothing returns nothing\n" + adds)
    (folder / "item-aims-custom.j").write_text(probe, encoding="utf-8", newline="\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

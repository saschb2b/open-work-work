#!/usr/bin/env python3
"""Which rows of the data tables a game of Reign of Chaos has: a map that tries them all, and its answers (#3054).

The map makes one of every unit, item and destructable and gives a Footman every ability; "PR unit ..." rows hold the
rawcodes as numbers for which nothing came. --read compares them with the tables' `version`. The commands for 1.29.2 are
in docs/games/warcraft-3/edition-rows.md. Ours, with the map in DIR/warcraft-3/Maps:

    python3 tools/oww.py shot Maps/edition-rows.w3m --roc --home DIR --do "wait 40; shot a"
    python3 tools/parity/probes/edition-rows.py --read DIR/warcraft-3/CustomMapData/edition-rows.txt
"""
import argparse
import importlib
import os
from pathlib import Path
import re
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
shore = importlib.import_module("shore-waves")
import oww_data  # noqa: E402  (shore-waves puts tools/ on the path)

TABLES = {"unit": "UnitData", "item": "ItemData", "dest": "DestructableData", "abil": "AbilityData"}
STEP = 40  # rows tried in one 0.1 s tick, so that no script thread runs out of time
ENDS_THE_GAME = {"AIdf"}  # abilities not tried: 1.29.2 ends as a unit gets the Orb of Darkness in this mode
SCRIPT = """globals
    integer step = 0
    string line = ""
    unit footman = null
endglobals

function Flush takes string kind returns nothing
    if line != "" then
        call Preload("PR " + kind + line)
    endif
    set line = ""
endfunction

function None takes string kind, integer id returns nothing
    set line = line + " " + I2S(id)
    if StringLength(line) > 200 then
        call Flush(kind)
    endif
endfunction

function Try_unit takes integer id returns nothing
    local unit u = CreateUnit(Player(0), id, 0.0, 0.0, 270.0)
    if u == null or GetUnitTypeId(u) == 0 then
        call None("unit", id)
    endif
    call RemoveUnit(u)
    set u = null
endfunction

function Try_item takes integer id returns nothing
    local item u = CreateItem(id, 0.0, 0.0)
    if u == null or GetItemTypeId(u) == 0 then
        call None("item", id)
    endif
    call RemoveItem(u)
    set u = null
endfunction

function Try_dest takes integer id returns nothing
    local destructable u = CreateDestructable(id, 0.0, 0.0, 270.0, 1.0, 0)
    if u == null or GetDestructableTypeId(u) == 0 then
        call None("dest", id)
    endif
    call RemoveDestructable(u)
    set u = null
endfunction

function Try_abil takes integer id returns nothing
    if footman == null then
        set footman = CreateUnit(Player(0), 'hfoo', 500.0, 0.0, 0.0)
    endif
    if not UnitAddAbility(footman, id) then
        call None("abil", id)
    endif
    call UnitRemoveAbility(footman, id)
endfunction
"""
TAIL = """
function Setup takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function Next)
endfunction
"""


def tables(roc: bool) -> dict[str, dict[str, bool]]:
    """Of each table every four-letter rawcode and whether its `version` is 1."""
    view, found = oww_data.View(shore.oww.data_dir(), roc=roc), {}
    for kind, name in TABLES.items():
        heads, rows = oww_data.parse_slk(view.read(f"Units\\{name}.slk")[0].decode("latin-1"))
        column = next(c for c, head in heads.items() if head == "version")
        found[kind] = {key: str(cells.get(column, "0")) == "1" for _, key, cells in rows
                       if re.fullmatch(r"\w{4}", key or "") and key not in ENDS_THE_GAME}
    return found


def script() -> str:
    out, steps = [SCRIPT], []
    for kind, rows in tables(roc=True).items():
        ids = list(rows)
        for n in range(0, len(ids), STEP):
            steps.append((kind, f"{kind}_{n // STEP}"))
            calls = "".join(f"    call Try_{kind}('{one}')\n" for one in ids[n:n + STEP])
            out.append(f"function {steps[-1][1]} takes nothing returns nothing\n{calls}"
                       f"    call Flush(\"{kind}\")\nendfunction\n")
    out.append("function Next takes nothing returns nothing\n    set step = step + 1\n")
    out += [f"    if step == {n} then\n        call ExecuteFunc(\"{name}\")\n"
            f"        call Preload(\"PR end {name}\")\n    endif\n" for n, (_, name) in enumerate(steps, 1)]
    out.append(f"    if step == {len(steps) + 1} then\n        call PauseTimer(GetExpiredTimer())\n"
               "        call PreloadGenEnd(\"edition-rows.txt\")\n    endif\nendfunction\n" + TAIL)
    models = (shore.HERE / "model-versions.j").read_text(encoding="utf-8")
    return "\n".join(out) + "\n" + models[models.index("function main takes"):]


def read(result: Path) -> None:
    text = result.read_text(encoding="latin-1")
    for kind, rows in tables(roc=True).items():
        ids = list(rows)
        done = {i for n in re.findall(rf'"PR end {kind}_(\d+)"', text) for i in ids[int(n) * STEP:(int(n) + 1) * STEP]}
        codes = {int(n).to_bytes(4, "big").decode("latin-1")
                 for line in re.findall(rf'"PR {kind} ([\d ]+)"', text) for n in line.split()}
        other = sorted((codes & done) ^ {i for i in done if rows[i]})
        print(f"{TABLES[kind]}: {len(done)} of {len(ids)} rows tried, {len(codes & done)} refused, "
              f"{sum(rows[i] for i in done)} have version 1; not by the rule: {' '.join(other) or 'none'}")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("map", type=Path, nargs="?", help="the map to write; a .w3m plays as Reign of Chaos")
    ap.add_argument("--read", type=Path, help="a run's result file")
    args = ap.parse_args()
    if args.read:
        read(args.read)
        return
    if not args.map:
        ap.error("name a map to write or a result to --read")
    with tempfile.TemporaryDirectory(dir=shore.oww.ROOT / "build") as work:
        made = Path(work) / "edition-rows.j"
        made.write_text(script(), encoding="utf-8")
        shore.pack(args.map, made, {}, {})
    print(args.map)


if __name__ == "__main__":
    main()

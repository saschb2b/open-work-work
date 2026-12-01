#!/usr/bin/env python3
"""Build a Footmen Frenzy-style stress map from a melee map in your own Warcraft III install.

  tools/make_stress_map.py                      # (4)LostTemple.w3m from .wc3data / $WC3DATA
  tools/make_stress_map.py --data "/path/to/Warcraft III" --out build/stress/(4)FrenzyStress.w3m

The map keeps its terrain and replaces the melee start with a spawn loop. Every 2 seconds each of the four players
spawns a wave at its start location, and the wave attack-moves to the opposite base. Waves grow by one unit every
20 seconds, up to 40. The script is written like a GUI map, leaks included: a location and a group per wave, and a
location and an effect per death. Every 10 seconds it prints "FRENZY wave=.. spawned=.. deaths=.. alive=..".

For a steady load, --cap N skips a wave while N or more units are alive, and --wave N starts every wave at N units:
  tools/make_stress_map.py --cap 2000 --wave 20 --out "build/stress/(4)FrenzyStress2000.w3m"

Run it with the frame profile on (docs/games/warcraft-3/long-spawn-games.md):
  build/bin/openwarcraft3 -data "$WC3DATA" -roc +set wc3_frame_profile 10 +map 'Maps/(4)FrenzyStress.w3m'
after copying the map to <user folder>/Maps (~/.local/share/warcraft-3/Maps on Linux).
"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MPQTOOL = ROOT / "build" / "bin" / ("mpqtool.exe" if os.name == "nt" else "mpqtool")

GLOBALS = """    trigger                 gg_trg_Frenzy_Wave = null
    trigger                 gg_trg_Frenzy_Death = null
    trigger                 gg_trg_Frenzy_Stats = null
    integer                 udg_FrenzyWave = 0
    integer                 udg_FrenzyDeaths = 0
    integer                 udg_FrenzySpawned = 0
"""

FUNCTIONS = r"""
//===========================================================================
// Frenzy stress (tools/make_stress_map.py)
function Frenzy_UnitType takes integer p returns integer
    if p == 0 then
        return 'hfoo'
    elseif p == 1 then
        return 'ogru'
    elseif p == 2 then
        return 'ugho'
    endif
    return 'earc'
endfunction

function Trig_Frenzy_Wave_Actions takes nothing returns nothing
    local integer p = 0
    local integer size = FRENZY_BASE + udg_FrenzyWave / 10
    if FRENZY_CAP > 0 and CountUnitsInGroup(GetUnitsInRectAll(GetPlayableMapRect())) >= FRENZY_CAP then
        return
    endif
    set udg_FrenzyWave = udg_FrenzyWave + 1
    if size > 40 then
        set size = 40
    endif
    loop
        exitwhen p > 3
        call CreateNUnitsAtLoc( size, Frenzy_UnitType(p), Player(p), GetPlayerStartLocationLoc(Player(p)), bj_UNIT_FACING )
        call GroupPointOrderLocBJ( GetLastCreatedGroup(), "attack", GetPlayerStartLocationLoc(Player(ModuloInteger(p + 2, 4))) )
        set udg_FrenzySpawned = udg_FrenzySpawned + size
        set p = p + 1
    endloop
endfunction

function Trig_Frenzy_Death_Actions takes nothing returns nothing
    set udg_FrenzyDeaths = udg_FrenzyDeaths + 1
    call AddSpecialEffectLocBJ( GetUnitLoc(GetTriggerUnit()), "Abilities\\Spells\\Other\\Transmute\\PileofGold.mdl" )
    call AdjustPlayerStateBJ( 5, GetOwningPlayer(GetKillingUnitBJ()), PLAYER_STATE_RESOURCE_GOLD )
endfunction

function Trig_Frenzy_Stats_Actions takes nothing returns nothing
    call DisplayTextToForce( GetPlayersAll(), "FRENZY wave=" + I2S(udg_FrenzyWave) + " spawned=" + I2S(udg_FrenzySpawned) + " deaths=" + I2S(udg_FrenzyDeaths) + " alive=" + I2S(CountUnitsInGroup(GetUnitsInRectAll(GetPlayableMapRect()))) )
endfunction

function InitTrig_Frenzy takes nothing returns nothing
    set gg_trg_Frenzy_Wave = CreateTrigger(  )
    call TriggerRegisterTimerEventPeriodic( gg_trg_Frenzy_Wave, 2.00 )
    call TriggerAddAction( gg_trg_Frenzy_Wave, function Trig_Frenzy_Wave_Actions )
    set gg_trg_Frenzy_Death = CreateTrigger(  )
    call TriggerRegisterAnyUnitEventBJ( gg_trg_Frenzy_Death, EVENT_PLAYER_UNIT_DEATH )
    call TriggerAddAction( gg_trg_Frenzy_Death, function Trig_Frenzy_Death_Actions )
    set gg_trg_Frenzy_Stats = CreateTrigger(  )
    call TriggerRegisterTimerEventPeriodic( gg_trg_Frenzy_Stats, 10.00 )
    call TriggerAddAction( gg_trg_Frenzy_Stats, function Trig_Frenzy_Stats_Actions )
endfunction
"""


def mpq(*args: str, binary: bool = False) -> bytes | str:
    result = subprocess.run([str(MPQTOOL), *args], capture_output=True, check=True)
    return result.stdout if binary else result.stdout.decode("latin-1")


def patch_script(script: str, cap: int = 0, base: int = 2) -> str:
    """Spawn loop instead of the melee start; refuses scripts that don't look like a World Editor melee map."""
    script = script.replace("\r\n", "\n")  # the World Editor writes CRLF
    functions = FUNCTIONS.replace("FRENZY_CAP", str(cap)).replace("FRENZY_BASE", str(base))
    steps = [
        ("    trigger                 gg_trg_Melee_Initialization = null\n",
         "    trigger                 gg_trg_Melee_Initialization = null\n" + GLOBALS),
        ("    call MeleeStartingAI(  )\n    call MeleeInitVictoryDefeat(  )\nendfunction\n",
         "endfunction\n" + functions),
        ("    call InitTrig_Melee_Initialization(  )\n",
         "    call InitTrig_Melee_Initialization(  )\n    call InitTrig_Frenzy(  )\n"),
    ]
    for old, new in steps:
        if script.count(old) != 1:
            sys.exit(f"make_stress_map: the map script is not a plain melee script (missing {old.strip()[:40]!r})")
        script = script.replace(old, new)
    return script


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--data", default=os.environ.get("WC3DATA") or (
        (ROOT / ".wc3data").read_text().strip() if (ROOT / ".wc3data").exists() else None),
        help="Warcraft III folder (default: .wc3data or $WC3DATA)")
    parser.add_argument("--map", default="(4)LostTemple.w3m", help="four-player melee map in <data>/Maps")
    parser.add_argument("--out", default=str(ROOT / "build" / "stress" / "(4)FrenzyStress.w3m"))
    parser.add_argument("--cap", type=int, default=0, help="skip a wave while this many units are alive (0: no cap)")
    parser.add_argument("--wave", type=int, default=2, help="units per player in the first wave (grows by 1 per 10)")
    args = parser.parse_args()
    if not args.data:
        parser.error("--data is required (or set WC3DATA / .wc3data)")
    if not MPQTOOL.exists():
        sys.exit("make_stress_map: build mpqtool first (make tools)")
    source = Path(args.data) / "Maps" / args.map
    names = [n for n in mpq("-mpq", str(source), "ls").split() if n and not n.startswith("(")]
    with tempfile.TemporaryDirectory() as tmp:
        pack = []
        for name in names:
            path = Path(tmp) / name
            if name == "war3map.j":
                path.write_text(patch_script(mpq("-mpq", str(source), "cat", name), args.cap, args.wave), encoding="latin-1")
            else:
                path.write_bytes(mpq("-mpq", str(source), "cat", name, binary=True))
            pack += [str(path), name]
        body = Path(tmp) / "body.mpq"
        mpq("-mpq", str(body), "pack", *pack)
        out = Path(args.out)
        out.parent.mkdir(parents=True, exist_ok=True)
        # The 512-byte HM3W header (name, flags, players) comes first; the archive follows at offset 512.
        out.write_bytes(source.read_bytes()[:512] + body.read_bytes())
    print(f"wrote {out} ({out.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    sys.exit(main())

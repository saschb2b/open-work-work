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

# A fixed render scene instead of the spawn loop: N units of the four stress types in one grid at the map centre,
# the four players allied with shared vision (no fighting, so the count holds), fog off, and the camera pulled back
# until the whole grid is on screen. Units stand by default, which keeps the simulation cheap so the frame time is
# mostly rendering; --bench-walk has every unit patrol a short line, which adds footsteps and a crowd to path.
# --bench-look is for comparing pictures: fog of war on, allies without shared vision, the normal camera distance
# over the grid's corner (where the fog edge crosses it) and the corner's footmen selected.
BENCH_FUNCTIONS = r"""
//===========================================================================
// Render bench (tools/make_stress_map.py --bench)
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

function Trig_Frenzy_Bench_Actions takes nothing returns nothing
    local integer n = BENCH_COUNT
    local integer cols = BENCH_COLS
    local integer i = udg_FrenzySpawned
    local integer last = udg_FrenzySpawned + 200
    local integer a = 0
    local integer b = 0
    local real spacing = 40.00
    local real cx = GetRectCenterX(GetPlayableMapRect())
    local real cy = GetRectCenterY(GetPlayableMapRect())
    local real x0 = cx - I2R(cols - 1) * spacing * 0.50
    local real y0 = cy - I2R((n + cols - 1) / cols - 1) * spacing * 0.50
    local real x
    local real y
    local unit u
    if i >= n then
        return
    endif
    if i == 0 then
        if not BENCH_LOOK then
            call FogEnable( false )
            call FogMaskEnable( false )
        endif
        loop
            exitwhen a > 3
            set b = 0
            loop
                exitwhen b > 3
                if a != b then
                    call SetPlayerAllianceStateBJ( Player(a), Player(b), BENCH_ALLIANCE )
                endif
                set b = b + 1
            endloop
            set a = a + 1
        endloop
    endif
    // 200 units per tick: one tick for all of them exceeds the JASS operation limit and kills the thread
    loop
        exitwhen i >= n or i >= last
        set x = x0 + I2R(ModuloInteger(i, cols)) * spacing
        set y = y0 + I2R(i / cols) * spacing
        set u = CreateUnit( Player(ModuloInteger(i, 4)), Frenzy_UnitType(ModuloInteger(i, 4)), x, y, I2R(ModuloInteger(i * 37, 360)) )
        if BENCH_WALK then
            call IssuePointOrder( u, "patrol", x + 160.00, y )
        endif
        if BENCH_LOOK and ModuloInteger(i, 4) == 0 and ModuloInteger(i, cols) < 12 and i / cols < 3 then
            call SelectUnitAddForPlayer( u, Player(0) )
        endif
        set i = i + 1
    endloop
    set udg_FrenzySpawned = i
    if i >= n then
        call DisplayTextToForce( GetPlayersAll(), "FRENZY bench units=" + I2S(n) )
    endif
endfunction

// Camera natives act on the local player, so they need the GetLocalPlayer() test the ForPlayer wrappers do.
// The trigger repeats: a camera set once at map start sometimes lost to the client's start camera, so runs
// compared different views.
function Trig_Frenzy_Camera_Actions takes nothing returns nothing
    local real cx = GetRectCenterX(GetPlayableMapRect())
    local real cy = GetRectCenterY(GetPlayableMapRect())
    if BENCH_LOOK then
        set cx = cx - I2R(BENCH_COLS - 1) * 20.00 + 300.00
        set cy = cy - I2R((BENCH_COUNT + BENCH_COLS - 1) / BENCH_COLS - 1) * 20.00 + 200.00
    endif
    call SetCameraPositionForPlayer( Player(0), cx, cy )
    call SetCameraFieldForPlayer( Player(0), CAMERA_FIELD_TARGET_DISTANCE, BENCH_DISTANCE, 0.00 )
    call SetCameraFieldForPlayer( Player(0), CAMERA_FIELD_FARZ, 10000.00, 0.00 )
endfunction

function InitTrig_Frenzy takes nothing returns nothing
    set gg_trg_Frenzy_Wave = CreateTrigger(  )
    call TriggerRegisterTimerEventPeriodic( gg_trg_Frenzy_Wave, 0.10 )
    call TriggerAddAction( gg_trg_Frenzy_Wave, function Trig_Frenzy_Bench_Actions )
    set gg_trg_Frenzy_Stats = CreateTrigger(  )
    call TriggerRegisterTimerEventPeriodic( gg_trg_Frenzy_Stats, 2.00 )
    call TriggerAddAction( gg_trg_Frenzy_Stats, function Trig_Frenzy_Camera_Actions )
endfunction
"""


def bench_functions(count: int, walk: bool, look: bool = False) -> str:
    """The grid keeps a 16:9-ish aspect; the camera distance grows with its width so every unit stays on screen."""
    cols = max(8, round((count * 2.2) ** 0.5))
    distance = 1650.0 if look else max(1650.0, cols * 40.0 * 1.05)
    values = {"BENCH_COUNT": str(count), "BENCH_COLS": str(cols), "BENCH_DISTANCE": f"{distance:.2f}",
              "BENCH_WALK": "true" if walk else "false", "BENCH_LOOK": "true" if look else "false",
              "BENCH_ALLIANCE": "bj_ALLIANCE_ALLIED" if look else "bj_ALLIANCE_ALLIED_VISION"}
    text = BENCH_FUNCTIONS
    for key, value in values.items():
        text = text.replace(key, value)
    return text


def mpq(*args: str, binary: bool = False) -> bytes | str:
    result = subprocess.run([str(MPQTOOL), *args], capture_output=True, check=True)
    return result.stdout if binary else result.stdout.decode("latin-1")


def patch_script(script: str, functions: str) -> str:
    """Spawn loop (or bench scene) instead of the melee start; refuses scripts that aren't a World Editor melee map."""
    script = script.replace("\r\n", "\n")  # the World Editor writes CRLF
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
    parser.add_argument("--out", help="output map (default build/stress/(4)FrenzyStress.w3m, or (4)FrenzyBenchN.w3m)")
    parser.add_argument("--cap", type=int, default=0, help="skip a wave while this many units are alive (0: no cap)")
    parser.add_argument("--wave", type=int, default=2, help="units per player in the first wave (grows by 1 per 10)")
    parser.add_argument("--bench", type=int, metavar="N",
                        help="render bench: N allied units in one on-screen grid instead of the spawn loop")
    parser.add_argument("--bench-walk", action="store_true", help="bench units patrol instead of standing")
    parser.add_argument("--bench-look", action="store_true",
                        help="bench picture: fog of war, normal camera over the grid corner, a selected group")
    args = parser.parse_args()
    if args.bench is not None and args.bench < 1:
        parser.error("--bench needs at least one unit")
    walk = ("Walk" if args.bench_walk else "") + ("Look" if args.bench_look else "")
    name = f"(4)FrenzyBench{walk}{args.bench}.w3m" if args.bench else "(4)FrenzyStress.w3m"
    args.out = args.out or str(ROOT / "build" / "stress" / name)
    functions = (bench_functions(args.bench, args.bench_walk, args.bench_look) if args.bench else
                 FUNCTIONS.replace("FRENZY_CAP", str(args.cap)).replace("FRENZY_BASE", str(args.wave)))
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
                path.write_text(patch_script(mpq("-mpq", str(source), "cat", name), functions), encoding="latin-1")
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

#!/usr/bin/env python3
"""Area edge probe: python3 tools/parity/probes/hero-effects-geo.py -> hero-effects-geo.j (trace hx_geo.txt)

Which units an area spell hits near its radius (#1751, docs/games/warcraft-3/area-spell-reach.md). For each spell a
ring of eight enemy Footmen (Neutral Hostile, attack removed, Hold Position, 0 armor) stands at radius-35 ..
radius+35 from the spell's centre, one per 45 degrees; one Footman's first damage logs "hit <area> <offset> <damage>
t=". Four spells cast at once, one per area, each at level 1. Run it with hero-effects-run.py.
"""
from pathlib import Path

# hero, ability, order, shape, radius, centre offset from the caster (x), hero level-1 learn
ROUNDS = [
    [("Hmkg", "AHtc", "thunderclap", "none", 300, 0), ("Otch", "AOws", "stomp", "none", 250, 0),
     ("Hamg", "AHbz", "blizzard", "point", 200, 450), ("Ewar", "AEfk", "fanofknives", "none", 400, 0)],
    [("Hblm", "AHfs", "flamestrike", "point", 200, 450), ("Ulic", "AUfn", "frostnova", "unit", 200, 450),
     ("Nplh", "ANrf", "rainoffire", "point", 200, 450), ("Ntin", "ANcs", "clusterrockets", "point", 200, 450)],
    [("Nfir", "ANvc", "volcano", "point", 500, 600), ("Udre", "AUin", "inferno", "point", 250, 450),
     ("Ulic", "AUdd", "deathanddecay", "point", 300, 450), ("Nalc", "ANhs", "healingspray", "point", 250, 450)],
    [("Hamg", "AHbz", "blizzard", "point", 200, 450), ("Hblm", "AHfs", "flamestrike", "point", 200, 450),
     ("Nplh", "ANrf", "rainoffire", "point", 200, 450), ("Ulic", "AUdd", "deathanddecay", "point", 300, 450)],
]
OWN = 3  # the round whose rings are the caster's own Footmen (1000 of 2000 life): friendly fire
OFFS = [-35, -25, -15, -5, 5, 15, 25, 35]

J = r'''globals
    timer clock=CreateTimer()
    string array lines
    integer nline=0
    real t0=0
    integer round=-1
    unit array ring
    boolean array hit
    unit array caster
    unit array centre
    trigger dmg=CreateTrigger()
endglobals
function L takes string m returns nothing
    set lines[nline]="PROBE "+I2S(round)+" "+m
    set nline=nline+1
endfunction
function AX takes integer s returns real
    return -2400.0+1600.0*s
endfunction
function OnDmg takes nothing returns nothing
    local integer i=GetUnitUserData(GetTriggerUnit())-1
    if i>=0 and not hit[i] then
        set hit[i]=true
        call L("hit "+I2S(i/8)+" "+I2S(ModuloInteger(i,8))+" "+R2SW(GetEventDamage(),1,1)+" t="+R2SW(TimerGetElapsed(clock)-t0,1,2))
    endif
endfunction
function OnHeal takes nothing returns nothing
    local integer i=0
    loop
        exitwhen i>=32
        if ring[i]!=null and not hit[i] and GetOwningPlayer(ring[i])==Player(0) and GetWidgetLife(ring[i])>1010 then
            set hit[i]=true
            call L("heal "+I2S(i/8)+" "+I2S(ModuloInteger(i,8))+" t="+R2SW(TimerGetElapsed(clock)-t0,1,2))
        endif
        set i=i+1
    endloop
endfunction
function Wipe takes nothing returns nothing
    local group g=CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g,GetWorldBounds(),null)
    loop
        set u=FirstOfGroup(g)
        exitwhen u==null
        call GroupRemoveUnit(g,u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
endfunction
function Ring takes integer s,real cx,real r,boolean own returns nothing
    local integer k=0
    local unit u
    local real a
    loop
        exitwhen k>=8
        set a=k*45.0*bj_DEGTORAD+0.3
        if own then
            set u=CreateUnit(Player(0),'hfoo',cx+(r+@OFF@)*Cos(a),(r+@OFF@)*Sin(a),0)
        else
            set u=CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE),'hfoo',cx+(r+@OFF@)*Cos(a),(r+@OFF@)*Sin(a),0)
        endif
        call UnitRemoveAbility(u,'Aatk')
        call BlzSetUnitMaxHP(u,2000)
        call SetWidgetLife(u,2000)
        if own then
            call SetWidgetLife(u,1000)
        endif
        call BlzSetUnitArmor(u,0)
        call IssueImmediateOrder(u,"holdposition")
        call SetUnitUserData(u,s*8+k+1)
        call TriggerRegisterUnitEvent(dmg,u,EVENT_UNIT_DAMAGED)
        set ring[s*8+k]=u
        set hit[s*8+k]=false
        set k=k+1
    endloop
endfunction
function Fire takes nothing returns nothing
    local integer s=0
    local boolean ok
    set t0=TimerGetElapsed(clock)
    loop
        exitwhen s>=4
        set ok=false
@FIRE@
        call L("fire "+I2S(s)+" ok="+I2S(IntegerTertiaryOp(ok,1,0)))
        set s=s+1
    endloop
endfunction
function Report takes nothing returns nothing
    local integer i=0
    loop
        exitwhen i>=32
        if ring[i]!=null then
            call L("end "+I2S(i/8)+" "+I2S(ModuloInteger(i,8))+" hit="+I2S(IntegerTertiaryOp(hit[i],1,0))+" d="+I2S(R2I(SquareRoot((GetUnitX(ring[i])-GetUnitX(centre[i/8]))*(GetUnitX(ring[i])-GetUnitX(centre[i/8]))+(GetUnitY(ring[i])-GetUnitY(centre[i/8]))*(GetUnitY(ring[i])-GetUnitY(centre[i/8]))))))
        endif
        set i=i+1
    endloop
endfunction
function Next takes nothing returns nothing
    local integer s=0
    if round>=0 then
        call Report()
    endif
    call Wipe()
    set round=round+1
    if round>=@N@ then
        call PreloadGenClear()
        call PreloadGenStart()
        loop
            exitwhen s>=nline
            call Preload(lines[s])
            set s=s+1
        endloop
        call Preload("PROBE done S end")
        call PreloadGenEnd("hx_geo.txt")
        return
    endif
@SPAWN@
    call TimerStart(CreateTimer(),2.0,false,function Fire)
    call TimerStart(GetExpiredTimer(),9.0,false,function Next)
endfunction
function main takes nothing returns nothing
    call InitBlizzard()
    call SetTimeOfDayScale(0)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY,12)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(clock,100000,false,null)
    call TriggerAddAction(dmg,function OnDmg)
    call TimerStart(CreateTimer(),0.1,true,function OnHeal)
    call TimerStart(CreateTimer(),1.0,false,function Next)
endfunction
function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, -1500.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
'''


def main():
    spawn, fire = [], []
    for r, row in enumerate(ROUNDS):
        spawn.append(f"    if round=={r} then")
        fire.append(f"        if round=={r} then")
        for s, (hero, code, order, shape, rad, off) in enumerate(row):
            own = "true" if code == "ANhs" or r == OWN else "false"
            spawn += [f"        set caster[{s}]=CreateUnit(Player(0),'{hero}',AX({s}),0,0)",
                      f"        call SetHeroLevel(caster[{s}],10,false)",
                      f"        call SelectHeroSkill(caster[{s}],'{code}')",
                      f"        call UnitRemoveAbility(caster[{s}],'Aatk')",
                      f"        call BlzSetUnitMaxMana(caster[{s}],1000)",
                      f"        call SetUnitState(caster[{s}],UNIT_STATE_MANA,1000)",
                      f"        call Ring({s},AX({s})+{off},{rad},{own})"]
            if shape == "unit":  # the target in the middle of the ring
                spawn += [f"        set centre[{s}]=CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE),'hfoo',AX({s})+{off},0,0)",
                          f"        call UnitRemoveAbility(centre[{s}],'Aatk')", f"        call BlzSetUnitMaxHP(centre[{s}],2000)",
                          f"        call SetWidgetLife(centre[{s}],2000)"]
            else:
                spawn += [f"        set centre[{s}]=CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE),'nshe',AX({s})+{off},0,0)",
                          f"        call ShowUnit(centre[{s}],false)"] if off else [f"        set centre[{s}]=caster[{s}]"]
            go = {"none": f"IssueImmediateOrder(caster[s],\"{order}\")",
                  "point": f"IssuePointOrder(caster[s],\"{order}\",AX(s)+{off},0)",
                  "unit": f"IssueTargetOrder(caster[s],\"{order}\",centre[s])"}[shape]
            fire += [f"            if s=={s} then", f"                set ok={go}", "            endif"]
        spawn.append("    endif")
        fire.append("        endif")
    body = "\n".join(spawn)
    j = J.replace("@SPAWN@", body).replace("@FIRE@", "\n".join(fire)).replace("@N@", str(len(ROUNDS)))
    # each ring unit k sits at radius + OFFS[k]
    j = j.replace("(r+@OFF@)", "(r+Off(k))")
    j = j.replace("function Ring takes", "function Off takes integer k returns real\n    return " +
                  "".join(f"IntegerTertiaryOp(k=={k},{o},0)+" for k, o in enumerate(OFFS)) + "0.0\nendfunction\nfunction Ring takes")
    Path(__file__).with_name("hero-effects-geo.j").write_text(j, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()

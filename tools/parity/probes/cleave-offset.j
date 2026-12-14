// Where Cleaving Attack's area is centred in 1.29.2 (#1729). cleave-shape.j found a circle about 70-100 beyond the
// target, away from the attacker; this tells "a fixed step past the target" from "a fixed step ahead of the
// attacker". A level-5 Pit Lord with Cleaving Attack 3 (Area 200, 80 %) stands 80 north of its paused Footman target
// (n80; cleave-shape.j has it at 120) and attacks for 30 s; paused enemy Footmen fill a grid 70 apart round the
// target, n80g<dx>_<dy> at that offset from it. Every unit's position is logged once it stands. A second set at 160,
// x=-4000, was dropped: the ground there moved most of its Footmen. Lines:
//   p <name> <x> <y> <distance from its target>
//   a <t> <tag>                  a Pit Lord swings
//   h <t> <tag> <name> <damage>  a damage event from a Pit Lord
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/cleave-offset.j
// globals
//     unit array clo_pit
//     unit array clo_main
//     string array clo_tag
//     unit array clo_tgt
//     string array clo_tname
//     integer array clo_tset
//     integer clo_tn = 0
//     timer clo_clock = null
//     trigger clo_hit = null
// endglobals

function CLO_Set takes unit u returns integer
    if u == clo_pit[0] then
        return 0
    endif
    return -1
endfunction

function CLO_TName takes unit u returns string
    local integer i = 0
    loop
        exitwhen i >= clo_tn
        if clo_tgt[i] == u then
            return clo_tname[i]
        endif
        set i = i + 1
    endloop
    return "?"
endfunction

function CLO_OnHit takes nothing returns nothing
    local unit t = GetTriggerUnit()
    local integer s = CLO_Set(GetEventDamageSource())
    if s >= 0 then
        call Preload("PROBE h " + R2S(TimerGetElapsed(clo_clock)) + " " + clo_tag[s] + " " + CLO_TName(t) + " " + R2S(GetEventDamage()))
    endif
    call SetUnitState(t, UNIT_STATE_LIFE, GetUnitState(t, UNIT_STATE_MAX_LIFE))
    set t = null
endfunction

function CLO_OnSwing takes nothing returns nothing
    local integer s = CLO_Set(GetAttacker())
    if s >= 0 then
        call Preload("PROBE a " + R2S(TimerGetElapsed(clo_clock)) + " " + clo_tag[s])
    endif
endfunction

function CLO_Tgt takes real x, real y, string name, integer s returns unit
    local unit u = CreateUnit(Player(1), 'hfoo', x, y, 90.0)
    call PauseUnit(u, true)
    call BlzSetUnitMaxHP(u, 100000)
    call SetUnitState(u, UNIT_STATE_LIFE, 100000.0)
    call BlzSetUnitArmor(u, 0.0)
    call TriggerRegisterUnitEvent(clo_hit, u, EVENT_UNIT_DAMAGED)
    set clo_tgt[clo_tn] = u
    set clo_tname[clo_tn] = name
    set clo_tset[clo_tn] = s
    set clo_tn = clo_tn + 1
    return u
endfunction

function CLO_Setup takes integer s, real x, real dist, string tag returns nothing
    local real y = -2620.0
    local integer gx
    local integer gy = -420
    set clo_tag[s] = tag
    set clo_main[s] = CLO_Tgt(x, y, tag + "main", s)
    loop
        exitwhen gy > 70
        set gx = -280
        loop
            exitwhen gx > 280
            if (gx * gx + gy * gy > 100 * 100) and (gx * gx + (gy - dist) * (gy - dist) > 140 * 140) then
                call CLO_Tgt(x + gx, y + gy, tag + "g" + I2S(gx) + "_" + I2S(gy), s)
            endif
            set gx = gx + 70
        endloop
        set gy = gy + 70
    endloop
    set clo_pit[s] = CreateUnit(Player(0), 'Nplh', x, y + dist, 270.0)
    call SetHeroLevel(clo_pit[s], 5, false)
    call SelectHeroSkill(clo_pit[s], 'ANca')
    call SelectHeroSkill(clo_pit[s], 'ANca')
    call SelectHeroSkill(clo_pit[s], 'ANca')
    call IssueTargetOrder(clo_pit[s], "attack", clo_main[s])
endfunction

function CLO_Where takes nothing returns nothing
    local integer i = 0
    local unit m
    local real dx
    local real dy
    loop
        exitwhen i >= clo_tn
        set m = clo_main[clo_tset[i]]
        set dx = GetUnitX(clo_tgt[i]) - GetUnitX(m)
        set dy = GetUnitY(clo_tgt[i]) - GetUnitY(m)
        call Preload("PROBE p " + clo_tname[i] + " " + R2S(dx) + " " + R2S(dy) + " " + R2S(SquareRoot(dx * dx + dy * dy)))
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i >= 1
        set dx = GetUnitX(clo_pit[i]) - GetUnitX(clo_main[i])
        set dy = GetUnitY(clo_pit[i]) - GetUnitY(clo_main[i])
        call Preload("PROBE p " + clo_tag[i] + "pit " + R2S(dx) + " " + R2S(dy) + " " + R2S(SquareRoot(dx * dx + dy * dy)))
        set i = i + 1
    endloop
    set m = null
endfunction

function CLO_End takes nothing returns nothing
    call CLO_Where()
    call Preload("PROBE done S end")
    call PreloadGenEnd("cleave-offset.txt")
endfunction

function CLO_Go takes nothing returns nothing
    local trigger tr = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(tr, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(tr, function CLO_OnSwing)
    set clo_hit = CreateTrigger()
    call TriggerAddAction(clo_hit, function CLO_OnHit)
    set clo_clock = CreateTimer()
    call TimerStart(clo_clock, 1000.0, false, null)
    call CLO_Setup(0, -3000.0, 80.0, "n80")
    call TimerStart(CreateTimer(), 0.5, false, function CLO_Where)
    call TimerStart(CreateTimer(), 30.0, false, function CLO_End)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set u = null
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 1.0, false, function CLO_Go)
endfunction

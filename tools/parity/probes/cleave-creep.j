// The creep Cleaving Attack's area in 1.29.2 (#1729): ACce has Area 150 where the Pit Lord's ANca has 200, so this
// tells whether the area's centre and radius follow Area. An Overlord (nfov, ACce: 25 %) stands 120 north of a paused
// Footman and attacks it for 30 s; paused enemy Footmen (collision 31)
// fill a grid 70 apart round the target, g<dx>_<dy> at that offset from it (south is negative), leaving the target's
// and the Overlord's own room. Every unit's position is logged once it stands. Lines:
//   p <name> <x> <y> <distance from the target>
//   a <t>                     the Overlord swings
//   h <t> <name> <damage>     a damage event from the Overlord
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/cleave-creep.j
// globals
//     unit cls_pit = null
//     unit cls_main = null
//     unit array cls_tgt
//     string array cls_tname
//     integer cls_tn = 0
//     timer cls_clock = null
//     trigger cls_hit = null
// endglobals

function CLS_TName takes unit u returns string
    local integer i = 0
    loop
        exitwhen i >= cls_tn
        if cls_tgt[i] == u then
            return cls_tname[i]
        endif
        set i = i + 1
    endloop
    return "?"
endfunction

function CLS_OnHit takes nothing returns nothing
    local unit t = GetTriggerUnit()
    if GetEventDamageSource() == cls_pit then
        call Preload("PROBE h " + R2S(TimerGetElapsed(cls_clock)) + " " + CLS_TName(t) + " " + R2S(GetEventDamage()))
    endif
    call SetUnitState(t, UNIT_STATE_LIFE, GetUnitState(t, UNIT_STATE_MAX_LIFE))
    set t = null
endfunction

function CLS_OnSwing takes nothing returns nothing
    if GetAttacker() == cls_pit then
        call Preload("PROBE a " + R2S(TimerGetElapsed(cls_clock)))
    endif
endfunction

function CLS_Tgt takes real x, real y, string name returns unit
    local unit u = CreateUnit(Player(1), 'hfoo', x, y, 90.0)
    call PauseUnit(u, true)
    call BlzSetUnitMaxHP(u, 100000)
    call SetUnitState(u, UNIT_STATE_LIFE, 100000.0)
    call BlzSetUnitArmor(u, 0.0)
    call TriggerRegisterUnitEvent(cls_hit, u, EVENT_UNIT_DAMAGED)
    set cls_tgt[cls_tn] = u
    set cls_tname[cls_tn] = name
    set cls_tn = cls_tn + 1
    return u
endfunction

function CLS_Where takes nothing returns nothing
    local integer i = 0
    local real dx
    local real dy
    loop
        exitwhen i >= cls_tn
        set dx = GetUnitX(cls_tgt[i]) - GetUnitX(cls_main)
        set dy = GetUnitY(cls_tgt[i]) - GetUnitY(cls_main)
        call Preload("PROBE p " + cls_tname[i] + " " + R2S(GetUnitX(cls_tgt[i])) + " " + R2S(GetUnitY(cls_tgt[i])) + " " + R2S(SquareRoot(dx * dx + dy * dy)))
        set i = i + 1
    endloop
    set dx = GetUnitX(cls_pit) - GetUnitX(cls_main)
    set dy = GetUnitY(cls_pit) - GetUnitY(cls_main)
    call Preload("PROBE p attacker " + R2S(GetUnitX(cls_pit)) + " " + R2S(GetUnitY(cls_pit)) + " " + R2S(SquareRoot(dx * dx + dy * dy)))
endfunction

function CLS_End takes nothing returns nothing
    call CLS_Where()
    call Preload("PROBE done S end")
    call PreloadGenEnd("cleave-creep.txt")
endfunction

function CLS_Go takes nothing returns nothing
    local trigger tr = CreateTrigger()
    local integer gx = 0
    local integer gy = -420
    call TriggerRegisterPlayerUnitEvent(tr, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(tr, function CLS_OnSwing)
    set cls_hit = CreateTrigger()
    call TriggerAddAction(cls_hit, function CLS_OnHit)
    set cls_clock = CreateTimer()
    call TimerStart(cls_clock, 1000.0, false, null)
    set cls_main = CLS_Tgt(-3000.0, -2620.0, "main")
    loop
        exitwhen gy > 140
        set gx = -350
        loop
            exitwhen gx > 350
            if (gx * gx + gy * gy > 100 * 100) and (gx * gx + (gy - 120) * (gy - 120) > 160 * 160) then
                call CLS_Tgt(-3000.0 + gx, -2620.0 + gy, "g" + I2S(gx) + "_" + I2S(gy))
            endif
            set gx = gx + 70
        endloop
        set gy = gy + 70
    endloop
    set cls_pit = CreateUnit(Player(0), 'nfov', -3000.0, -2500.0, 270.0)
    call IssueTargetOrder(cls_pit, "attack", cls_main)
    call TimerStart(CreateTimer(), 0.5, false, function CLS_Where)
    call TimerStart(CreateTimer(), 30.0, false, function CLS_End)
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
    call TimerStart(CreateTimer(), 1.0, false, function CLS_Go)
endfunction

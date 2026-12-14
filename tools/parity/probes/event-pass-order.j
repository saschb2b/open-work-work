//===========================================================================
// PROBE (issue #1315): on the event pass, does 1.29.2 run each trigger's condition and then its actions before the
// next trigger's condition? Three units made by CreateUnit enter one region; triggers are registered on it in this
// order: A (condition and action log; A's first action disables B and registers C on the same region), B (condition and
// action log), and later C (condition and action log). Footman and Peasant are made one after the other in a timer; the
// Knight 1 s later. (A trigger whose action slept 0 woke at different points in two retail runs, so it is left out.)
// Run: tools/oww.py parity tools/parity/probes/event-pass-order.j --record
//
// globals
//         region epo_region = null
//         trigger epo_b = null
//         boolean epo_c_made = false
// endglobals
//===========================================================================
function Epo_Name takes unit u returns string
    if GetUnitTypeId(u) == 'hfoo' then
        return "foot"
    elseif GetUnitTypeId(u) == 'hpea' then
        return "pea"
    endif
    return "kni"
endfunction

function Epo_CCond takes nothing returns boolean
    call Preload("PROBE c-cond " + Epo_Name(GetTriggerUnit()))
    return true
endfunction

function Epo_CAct takes nothing returns nothing
    call Preload("PROBE c-act " + Epo_Name(GetTriggerUnit()))
endfunction

function Epo_ACond takes nothing returns boolean
    call Preload("PROBE a-cond " + Epo_Name(GetTriggerUnit()))
    return true
endfunction

function Epo_AAct takes nothing returns nothing
    local trigger c
    call Preload("PROBE a-act " + Epo_Name(GetTriggerUnit()))
    if not epo_c_made then
        set epo_c_made = true
        call DisableTrigger(epo_b)
        set c = CreateTrigger()
        call TriggerRegisterEnterRegion(c, epo_region, null)
        call TriggerAddCondition(c, Condition(function Epo_CCond))
        call TriggerAddAction(c, function Epo_CAct)
    endif
endfunction

function Epo_BCond takes nothing returns boolean
    call Preload("PROBE b-cond " + Epo_Name(GetTriggerUnit()))
    return true
endfunction

function Epo_BAct takes nothing returns nothing
    call Preload("PROBE b-act " + Epo_Name(GetTriggerUnit()))
endfunction

function Epo_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("eventpass1315.txt")
endfunction

function Epo_Knight takes nothing returns nothing
    call Preload("PROBE make kni")
    call CreateUnit(Player(0), 'hkni', 0.0, -100.0, 270.0)
    call Preload("PROBE made kni")
    call TimerStart(CreateTimer(), 1.0, false, function Epo_End)
endfunction

function Epo_Make takes nothing returns nothing
    call Preload("PROBE make foot")
    call CreateUnit(Player(0), 'hfoo', -100.0, -100.0, 270.0)
    call Preload("PROBE make pea")
    call CreateUnit(Player(0), 'hpea', 100.0, -100.0, 270.0)
    call Preload("PROBE made pea")
    call TimerStart(CreateTimer(), 1.0, false, function Epo_Knight)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger a = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set epo_region = CreateRegion()
    call RegionAddRect(epo_region, Rect(-600.0, -600.0, 600.0, 400.0))
    call TriggerRegisterEnterRegion(a, epo_region, null)
    call TriggerAddCondition(a, Condition(function Epo_ACond))
    call TriggerAddAction(a, function Epo_AAct)
    set epo_b = CreateTrigger()
    call TriggerRegisterEnterRegion(epo_b, epo_region, null)
    call TriggerAddCondition(epo_b, Condition(function Epo_BCond))
    call TriggerAddAction(epo_b, function Epo_BAct)
    call TimerStart(CreateTimer(), 1.0, false, function Epo_Make)
endfunction

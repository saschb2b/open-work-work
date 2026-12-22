//===========================================================================
// PROBE: whether a widget's death is reported again when the engine takes its body away: a corpse at the end of its
// decay, a building's wreck, a summoned unit, a Hero that dissipates, an exploded unit, a unit without a corpse, a
// used-up item. war3mapMisc.txt makes every decay 1 s long. Events by id, with the seconds since the kill.
//
// globals
//     string seen = ""
//     unit u = null
//     item it = null
//     integer step = 0
//     trigger listener = null
//     timer clock = null
//     group all = null
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function OnEvent takes nothing returns nothing
    local integer id = GetHandleId(GetTriggerEventId())
    set seen = seen + " " + I2S(id) + "@" + I2S(R2I(TimerGetElapsed(clock) + 0.5))
    if IsUnitHidden(GetTriggerUnit()) then
        set seen = seen + "h"
    endif
endfunction

function Row takes string s returns nothing
    call P(s + ":" + seen + " type " + I2S(GetUnitTypeId(u)))
    set seen = ""
endfunction

function New takes integer id returns nothing
    set u = CreateUnit(Player(15), id, 0.0, 300.0, 0.0)
    call TriggerRegisterDeathEvent(listener, u)
    call TriggerRegisterUnitEvent(listener, u, EVENT_UNIT_DEATH)
    call TriggerRegisterUnitEvent(listener, u, EVENT_UNIT_DECAY)
    set seen = ""
    call TimerStart(clock, 100.0, false, null)
endfunction

function Step takes nothing returns nothing
    set step = step + 1
    if step == 1 then
        call New('hfoo')
        call KillUnit(u)
        call Row("a Footman")
    elseif step == 2 then
        call Row("its end")
        call New('hhou')
        call KillUnit(u)
        call Row("a Farm")
    elseif step == 3 then
        call Row("its end")
        call New('hwat')
        call UnitApplyTimedLife(u, 'BHwe', 0.5)
        call Row("a Water Elemental")
    elseif step == 4 then
        call Row("its end")
        call New('Hpal')
        call KillUnit(u)
        call Row("a Hero")
    elseif step == 5 then
        call Row("its end")
        call New('hfoo')
        call SetUnitExploded(u, true)
        call KillUnit(u)
        call Row("an exploding Footman")
    elseif step == 6 then
        call Row("its end")
        call New('hsor')
        call KillUnit(u)
        call Row("a Sorceress")
    elseif step == 7 then
        call Row("its end")
        call New('hmpr')
        call SetUnitExploded(u, false)
        call UnitAddAbility(u, 'Aloc')
        call KillUnit(u)
        call Row("one with Locust")
    elseif step == 8 then
        call Row("its end")
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("widget-death-end.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set clock = CreateTimer()
    set listener = CreateTrigger()
    call TriggerAddAction(listener, function OnEvent)
    call TimerStart(CreateTimer(), 9.00, true, function Step)
endfunction

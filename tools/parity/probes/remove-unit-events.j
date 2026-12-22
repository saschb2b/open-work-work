//===========================================================================
// PROBE: what RemoveUnit reports: the unit's own events and its player's, by id, with the life read in them, in the
// call and in the 1.5 s after it. Living units, dying ones, a corpse, a building, a Hero with an item.
//
// globals
//     string seen = ""
//     unit u = null
//     integer step = 0
//     trigger listener = null
//     timer clock = null
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function OnEvent takes nothing returns nothing
    local integer id = GetHandleId(GetTriggerEventId())
    local string s = " " + I2S(id) + ":" + I2S(R2I(GetWidgetLife(GetTriggerUnit())))
    if GetTriggerUnit() != u then
        set s = s + "?"
    endif
    if IsUnitHidden(GetTriggerUnit()) then
        set s = s + "h"
    endif
    if GetUnitTypeId(GetTriggerUnit()) == 0 then
        set s = s + "t"
    endif
    if id == 21 or id == 54 then
        if GetDecayingUnit() == u then
            set s = s + "D"
        endif
    endif
    set seen = seen + s
endfunction

function New takes integer id returns nothing
    set u = CreateUnit(Player(15), id, 0.0, 300.0, 0.0)
    call TriggerRegisterDeathEvent(listener, u)
    call TriggerRegisterUnitEvent(listener, u, EVENT_UNIT_DEATH)
    call TriggerRegisterUnitEvent(listener, u, EVENT_UNIT_DECAY)
    call TriggerRegisterUnitEvent(listener, u, EVENT_UNIT_DROP_ITEM)
    call TriggerRegisterUnitStateEvent(listener, u, UNIT_STATE_LIFE, LESS_THAN, 1.0)
    set seen = ""
endfunction

function Row takes string s returns nothing
    call P(s + ":" + seen)
    set seen = ""
endfunction

function Step takes nothing returns nothing
    if step > 0 then
        call Row("later")
    endif
    set step = step + 1
    if step == 1 then
        call New('hfoo')
        call RemoveUnit(u)
        call Row("RemoveUnit")
    elseif step == 2 then
        call New('hfoo')
        call KillUnit(u)
        call Row("KillUnit")
        call RemoveUnit(u)
        call Row("RemoveUnit of the dying")
    elseif step == 3 then
        call New('hfoo')
        call KillUnit(u)
        call Row("KillUnit again")
    elseif step == 6 then
        call RemoveUnit(u)
        call Row("RemoveUnit of the corpse")
    elseif step == 7 then
        call New('hhou')
        call RemoveUnit(u)
        call Row("RemoveUnit of a Farm")
    elseif step == 8 then
        call New('Hpal')
        call UnitAddItemById(u, 'ratf')
        call RemoveUnit(u)
        call Row("RemoveUnit of a Hero with an item")
    elseif step == 9 then
        call New('hfoo')
        call ShowUnit(u, false)
        call RemoveUnit(u)
        call Row("RemoveUnit of a hidden unit")
    elseif step == 10 then
        call New('hmtm')
        call RemoveUnit(u)
        call Row("RemoveUnit of a Mortar Team")
    elseif step == 11 then
        call New('hfoo')
        call SetUnitExploded(u, true)
        call KillUnit(u)
        call Row("KillUnit of an exploding one")
    elseif step == 12 then
        call New('Hpal')
        call KillUnit(u)
        call Row("KillUnit of a Hero")
        call RemoveUnit(u)
        call Row("RemoveUnit of the dying Hero")
    elseif step == 13 then
        call New('hfoo')
        call SetWidgetLife(u, 0.0)
        call Row("SetWidgetLife 0")
        call RemoveUnit(u)
        call Row("RemoveUnit of it")
    elseif step == 14 then
        call New('hfoo')
        call RemoveUnit(u)
        call RemoveUnit(u)
        call Row("RemoveUnit twice")
    elseif step == 15 then
        call New('hfoo')
        call RemoveUnit(u)
        call KillUnit(u)
        call Row("KillUnit of the removed")
    elseif step == 16 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("remove-unit-events.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set listener = CreateTrigger()
    call TriggerAddAction(listener, function OnEvent)
    call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_DECAY, null)
    call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_DROP_ITEM, null)
    set clock = CreateTimer()
    call TimerStart(clock, 1.50, true, function Step)
endfunction

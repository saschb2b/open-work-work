//===========================================================================
// PROBE: whether a trigger on the unit itself, not on its player, hears what comes after RemoveUnit: the off order of
// its Defend (75) and the drops of its bag (85). "L" is the level of Defend read in the event, "=" the order.
//
// globals
//     string seen = ""
//     unit u = null
//     integer step = 0
//     trigger listener = null
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function OnEvent takes nothing returns nothing
    local integer id = GetHandleId(GetTriggerEventId())
    local string s = " " + I2S(id) + ":" + I2S(R2I(GetWidgetLife(GetTriggerUnit())))
    set s = s + "L" + I2S(GetUnitAbilityLevel(GetTriggerUnit(), 'Adef'))
    if id == 38 or id == 75 then
        set s = s + "=" + I2S(GetIssuedOrderId())
    endif
    set seen = seen + s
endfunction

function New takes integer id returns nothing
    set u = CreateUnit(Player(15), id, 0.0, 300.0, 0.0)
    call TriggerRegisterUnitEvent(listener, u, EVENT_UNIT_DROP_ITEM)
    call TriggerRegisterUnitEvent(listener, u, EVENT_UNIT_ISSUED_ORDER)
    call TriggerRegisterUnitEvent(listener, u, EVENT_UNIT_DEATH)
    call TriggerRegisterDeathEvent(listener, u)
    call UnitAddAbility(u, 'Adef')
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
        call New('Hpal')
        call UnitAddItemById(u, 'ratf')
        call UnitAddItemById(u, 'ratf')
        set seen = ""
        call RemoveUnit(u)
        call Row("RemoveUnit of a Hero with two items")
    elseif step == 4 then
        call New('hfoo')
        call RemoveUnit(u)
        call KillUnit(u)
        call Row("KillUnit after RemoveUnit")
    elseif step == 5 then
        call New('hfoo')
        call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
        call KillUnit(u)
        call Row("KillUnit with the player's as well")
        call RemoveUnit(u)
        call Row("RemoveUnit of it")
    elseif step == 6 then
        call New('hfoo')
        call RemoveUnit(u)
        call Row("RemoveUnit with the player's as well")
    elseif step == 7 then
        call New('Hpal')
        call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_DROP_ITEM, null)
        call UnitAddItemById(u, 'ratf')
        call UnitAddItemById(u, 'ratf')
        set seen = ""
        call RemoveUnit(u)
        call KillUnit(u)
        call Row("KillUnit after RemoveUnit of a Hero with two items")
    elseif step == 8 then
        call New('Hpal')
        call UnitAddItemById(u, 'ratf')
        call KillUnit(u)
        call Row("KillUnit of a Hero with an item")
    elseif step == 9 then
        call RemoveUnit(u)
        call Row("RemoveUnit of it")
    elseif step == 10 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("remove-own-events.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set listener = CreateTrigger()
    call TriggerAddAction(listener, function OnEvent)
    call TimerStart(CreateTimer(), 1.50, true, function Step)
endfunction

//===========================================================================
// PROBE: the order in which a removed unit's last events come: its life limit, its widget's death, the off order of
// its Defend and the drops of its bag, with the life, whether it is hidden and the level of Defend a trigger reads.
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
    if IsUnitHidden(GetTriggerUnit()) then
        set s = s + "h"
    endif
    set s = s + "L" + I2S(GetUnitAbilityLevel(GetTriggerUnit(), 'Adef'))
    if id == 38 or id == 75 then
        set s = s + "=" + I2S(GetIssuedOrderId())
    endif
    if IsUnitInGroup(GetTriggerUnit(), bj_lastCreatedGroup) then
        set s = s + "g"
    endif
    set seen = seen + s
endfunction

function New takes integer id returns nothing
    set u = CreateUnit(Player(15), id, 0.0, 300.0, 0.0)
    call TriggerRegisterDeathEvent(listener, u)
    call TriggerRegisterUnitEvent(listener, u, EVENT_UNIT_DEATH)
    call TriggerRegisterUnitEvent(listener, u, EVENT_UNIT_DROP_ITEM)
    call TriggerRegisterUnitStateEvent(listener, u, UNIT_STATE_LIFE, LESS_THAN, 1.0)
    call UnitAddAbility(u, 'Adef')
    call GroupAddUnit(bj_lastCreatedGroup, u)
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
        call New('Hpal')
        call UnitAddItemById(u, 'ratf')
        call UnitAddItemById(u, 'ratf')
        set seen = ""
        call RemoveUnit(u)
        call Row("RemoveUnit of a Hero with two items")
    elseif step == 3 then
        call New('hfoo')
        call KillUnit(u)
        call Row("KillUnit")
        call RemoveUnit(u)
        call Row("RemoveUnit of the dying")
    elseif step == 4 then
        call New('Hpal')
        call UnitAddItemById(u, 'ratf')
        call KillUnit(u)
        call Row("KillUnit of a Hero")
        call RemoveUnit(u)
        call Row("RemoveUnit of it")
    elseif step == 5 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("remove-order.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set bj_lastCreatedGroup = CreateGroup()
    set listener = CreateTrigger()
    call TriggerAddAction(listener, function OnEvent)
    call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_DROP_ITEM, null)
    call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TimerStart(CreateTimer(), 1.50, true, function Step)
endfunction

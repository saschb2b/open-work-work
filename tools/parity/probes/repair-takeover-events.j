// The events of a helper who takes a building site over from its first builder, and of the ones left over (#3355). One Farm,
// its builder and three helpers; the builder is told to stop at 6.0 s, the new first builder at 8.5 s.
// Rows: the seconds to hundredths, who (b the builder, 1 to 3 the helpers), then
//   spell NAME CODE target U point P now ID   a spell event, the unit and the place it names, the order the worker reads
//   order ID now ID                           an order event
// Run: tools/oww.py parity repair-takeover-events --ensure --timeout 300 --stock MAP (a flat map)
//
// globals
//     unit array rte_who
//     unit rte_site = null
//     timer rte_clock = null
//     boolean rte_on = false
//     integer rte_first = 0
// endglobals

function RTE_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function RTE_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function RTE_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("repair-takeover-events.txt")
endfunction

function RTE_Which takes unit u returns string
    local integer k = 0
    loop
        exitwhen k > 3
        if rte_who[k] == u then
            if k == 0 then
                return "b"
            endif
            return I2S(k)
        endif
        set k = k + 1
    endloop
    if u == rte_site then
        return "site"
    elseif u == null then
        return "none"
    endif
    return "other"
endfunction

function RTE_Row takes string s returns nothing
    call Preload("PROBE " + R2SW(TimerGetElapsed(rte_clock), 1, 2) + " " + RTE_Which(GetTriggerUnit()) + " " + s + " now " + I2S(GetUnitCurrentOrder(GetTriggerUnit())))
endfunction

function RTE_Spell takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "ENDCAST"
    local string p = "0"
    if not rte_on then
        return
    endif
    if e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set s = "CHANNEL"
    elseif e == EVENT_PLAYER_UNIT_SPELL_CAST then
        set s = "CAST"
    elseif e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        set s = "EFFECT"
        if RTE_Which(GetTriggerUnit()) != "b" then
            set rte_first = S2I(RTE_Which(GetTriggerUnit()))
        endif
    elseif e == EVENT_PLAYER_UNIT_SPELL_FINISH then
        set s = "FINISH"
    endif
    if GetSpellTargetX() != 0.0 or GetSpellTargetY() != 0.0 then
        set p = "set"
    endif
    call RTE_Row("spell " + s + " " + I2S(GetSpellAbilityId()) + " target " + RTE_Which(GetSpellTargetUnit()) + " point " + p)
endfunction

function RTE_Order takes nothing returns nothing
    if rte_on then
        call RTE_Row("order " + I2S(GetIssuedOrderId()) + " target " + RTE_Which(GetOrderTargetUnit()))
    endif
endfunction

function RTE_FindSite takes nothing returns nothing
    if IsUnitType(GetEnumUnit(), UNIT_TYPE_STRUCTURE) then
        set rte_site = GetEnumUnit()
    endif
endfunction

function RTE_Help takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(0), null)
    call ForGroup(g, function RTE_FindSite)
    call DestroyGroup(g)
    call IssueTargetOrder(rte_who[1], "repair", rte_site)
    call IssueTargetOrder(rte_who[2], "repair", rte_site)
    call IssueTargetOrder(rte_who[3], "repair", rte_site)
endfunction

function RTE_Leave takes nothing returns nothing
    set rte_on = true
    call IssueImmediateOrder(rte_who[0], "stop")
endfunction

function RTE_Next takes nothing returns nothing
    call IssueImmediateOrder(rte_who[rte_first], "stop")
endfunction

function RTE_Finish takes nothing returns nothing
    set rte_on = false
    call RTE_End()
endfunction

function RTE_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    local trigger o = CreateTrigger()
    local player p = Player(0)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 20000)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER, 20000)
    call SetPlayerState(p, PLAYER_STATE_FOOD_CAP_CEILING, 100)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_SPELL_CAST, null)
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_SPELL_FINISH, null)
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)
    call TriggerAddAction(t, function RTE_Spell)
    call TriggerRegisterPlayerUnitEvent(o, p, EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(o, p, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(o, p, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(o, function RTE_Order)
    set rte_who[0] = CreateUnit(p, 'hpea', -160.0, 0.0, 0.0)
    set rte_who[1] = CreateUnit(p, 'hpea', -20.0, -210.0, 90.0)
    set rte_who[2] = CreateUnit(p, 'hpea', 60.0, -260.0, 90.0)
    set rte_who[3] = CreateUnit(p, 'hpea', 140.0, -310.0, 90.0)
    call IssueBuildOrderById(rte_who[0], 'hhou', 0.0, 0.0)
    set rte_clock = CreateTimer()
    call TimerStart(rte_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 1.5, false, function RTE_Help)
    call TimerStart(CreateTimer(), 6.0, false, function RTE_Leave)
    call TimerStart(CreateTimer(), 8.5, false, function RTE_Next)
    call TimerStart(CreateTimer(), 10.5, false, function RTE_Finish)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function RTE_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function RTE_Run)
endfunction

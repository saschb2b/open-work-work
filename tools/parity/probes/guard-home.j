// #3014: how near an idle unit goes back to its place after fights it took itself, and the `move` home some seconds
// later. Lost Temple's centre creeps are removed first. Rounds of 14 s with three units 1000 apart at y -100, each
// fought by an enemy Footman from 350 north of there (the far one of 1c from 600) from its first to its second time:
//   1 Footmen: a 2 to 4.5 s, then 7 to 9.5 s; b 2 to 4.5 and 4.75 to 7.5 s; c 2 to 4.5 and the far one 4.25 to 7.5 s
//   2 Footmen made 420, 470 and 520 north and put at y -100 by SetUnitY at 1.25 s: 2 to 4.5 s
//   3 the same, made 500 north: a 2 to 3.5 s; b 2 to 6.5 s; c walked there by a move instead, 5 to 7.5 s
//   4 a Player 1's Footman, b a Knight, c an Abomination: 2 to 4.5 s
//   5 a a Gryphon Rider, b a Footman at 150 speed, c a Rifleman: 2 to 4.5 s
// "PROBE ev <round> <ms> <n> <order> <point|target|none>" for each order event, "PROBE ord <round> <ms> <n> <order> <y>
// <x>" when its current order reads another, "PROBE at <round> <ms> <n> <y> <x>" every second from 3 s on.
// globals
//     unit array gh_unit
//     unit array gh_foe
//     integer array gh_order
//     real array gh_x
//     real array gh_off
//     integer gh_ms = 0
//     integer gh_round = 1
// endglobals

function Gh_Where takes integer n returns string
    return I2S(R2I(GetUnitY(gh_unit[n]) + 100.0)) + " " + I2S(R2I(GetUnitX(gh_unit[n]) - gh_x[n]))
endfunction

function Gh_Event takes nothing returns nothing
    local string kind = "none"
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set kind = "point"
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set kind = "target"
    endif
    if GetUnitUserData(GetTriggerUnit()) > 0 then
        call Preload("PROBE ev " + I2S(gh_round) + " " + I2S(gh_ms) + " " + I2S(GetUnitUserData(GetTriggerUnit())) + " " + I2S(GetIssuedOrderId()) + " " + kind)
    endif
endfunction

function Gh_Side takes integer n returns integer
    if gh_round == 4 and n == 1 then
        return 1
    endif
    return 0
endfunction

function Gh_Fight takes integer n, integer slot, integer from, integer to, real away returns nothing
    if gh_ms == from then
        set gh_foe[slot * 3 + n] = CreateUnit(Player(1 - Gh_Side(n)), 'hfoo', gh_x[n], away - 100.0, 270.0)
    elseif gh_ms == to then
        call RemoveUnit(gh_foe[slot * 3 + n])
        set gh_foe[slot * 3 + n] = null
    endif
endfunction

function Gh_Step takes integer n returns nothing
    local integer order
    if gh_round == 3 and n == 3 then
        if gh_ms == 1250 then
            call IssuePointOrder(gh_unit[n], "move", gh_x[n], -100.0)
        endif
        call Gh_Fight(n, 0, 5000, 7500, 350.0)
    else
        if gh_ms == 1250 and gh_off[n] > 0.0 then
            call SetUnitY(gh_unit[n], -100.0)
        endif
        if gh_round == 3 then
            call Gh_Fight(n, 0, 2000, 500 + 3000 * n, 350.0)
        else
            call Gh_Fight(n, 0, 2000, 4500, 350.0)
        endif
    endif
    if gh_round == 1 and n == 1 then
        call Gh_Fight(n, 1, 7000, 9500, 350.0)
    elseif gh_round == 1 and n == 2 then
        call Gh_Fight(n, 1, 4750, 7500, 350.0)
    elseif gh_round == 1 then
        call Gh_Fight(n, 1, 4250, 7500, 600.0)
    endif
    set order = GetUnitCurrentOrder(gh_unit[n])
    if order != gh_order[n] then
        set gh_order[n] = order
        call Preload("PROBE ord " + I2S(gh_round) + " " + I2S(gh_ms) + " " + I2S(n) + " " + I2S(order) + " " + Gh_Where(n))
    endif
    if gh_ms >= 3000 and ModuloInteger(gh_ms, 1000) == 0 then
        call Preload("PROBE at " + I2S(gh_round) + " " + I2S(gh_ms) + " " + I2S(n) + " " + Gh_Where(n))
    endif
endfunction

function Gh_Kind takes integer n returns integer
    if gh_round == 4 and n == 2 then
        return 'hkni'
    elseif gh_round == 4 and n == 3 then
        return 'uabo'
    elseif gh_round == 5 and n == 1 then
        return 'hgry'
    elseif gh_round == 5 and n == 3 then
        return 'hrif'
    endif
    return 'hfoo'
endfunction

function Gh_Make takes nothing returns nothing
    local integer n = 1
    loop
        exitwhen n > 3
        if gh_unit[n] != null then
            call RemoveUnit(gh_unit[n])
        endif
        set gh_off[n] = 0.0
        if gh_round == 2 then
            set gh_off[n] = 370.0 + 50.0 * I2R(n)
        elseif gh_round == 3 then
            set gh_off[n] = 500.0
        endif
        set gh_x[n] = -2250.0 + 1000.0 * I2R(n)
        set gh_unit[n] = CreateUnit(Player(Gh_Side(n)), Gh_Kind(n), gh_x[n], gh_off[n] - 100.0, 90.0)
        call SetUnitUserData(gh_unit[n], n)
        if gh_round == 5 and n == 2 then
            call SetUnitMoveSpeed(gh_unit[n], 150.0)
        endif
        set gh_order[n] = 0
        set n = n + 1
    endloop
    set gh_ms = 0
endfunction

function Gh_Tick takes nothing returns nothing
    local integer n = 1
    set gh_ms = gh_ms + 250
    loop
        exitwhen n > 3
        call Gh_Step(n)
        set n = n + 1
    endloop
    if gh_ms == 14000 then
        set gh_round = gh_round + 1
        if gh_round == 6 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("guard-home.txt")
            call PauseTimer(GetExpiredTimer())
        else
            call Gh_Make()
        endif
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local unit u
    local integer p = 0
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 2500.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetOwningPlayer(u) == Player(PLAYER_NEUTRAL_AGGRESSIVE) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    loop
        exitwhen p > 1
        call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
        set p = p + 1
    endloop
    call TriggerAddAction(t, function Gh_Event)
    call Gh_Make()
    call TimerStart(CreateTimer(), 0.25, true, function Gh_Tick)
endfunction

// #3014: from how far an idle unit goes back after a fight it took itself, whether it fights on the way, and the `move`
// home of one a script put far off. Lost Temple's centre creeps are removed first. Rounds of 14 s with three Footmen
// 1000 apart at y -100; an enemy Footman comes up 350 north of there at 2 s:
//   1 it stands paused a 226, b 230 and c 234 north instead until 4.5 s, so that the unit fights 78 to 90 north
//   2 b and c it is put 400 farther north at 3 s and removed once the unit has gone 350; for b another comes up 300 north
//     of the unit when it is back at 250 and is removed 2.5 s later; a paused 238 north until 4.5 s
//   3 no enemy, made a 520, b 600 and c 900 north and put at y -100 by SetUnitY at 1.25 s
//   4 made 600 north and put there the same way: a enemy until 4.5 s, b until 6.5 s, c no enemy, told to stop at 1.5 s
// "PROBE ev <round> <ms> <n> <order> <point|target|none>" for each order event, "PROBE ord <round> <ms> <n> <order> <y>
// <x>" when its current order reads another, "PROBE at <round> <ms> <n> <y> <x>" every second.
// globals
//     unit array gf_unit
//     unit array gf_foe
//     integer array gf_order
//     integer array gf_phase
//     real array gf_x
//     real array gf_off
//     integer gf_ms = 0
//     integer gf_round = 1
//     integer gf_again = 0
// endglobals

function Gf_North takes integer n returns real
    return GetUnitY(gf_unit[n]) + 100.0
endfunction

function Gf_Where takes integer n returns string
    return I2S(R2I(Gf_North(n))) + " " + I2S(R2I(GetUnitX(gf_unit[n]) - gf_x[n]))
endfunction

function Gf_Event takes nothing returns nothing
    local string kind = "none"
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set kind = "point"
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set kind = "target"
    endif
    if GetUnitUserData(GetTriggerUnit()) > 0 then
        call Preload("PROBE ev " + I2S(gf_round) + " " + I2S(gf_ms) + " " + I2S(GetUnitUserData(GetTriggerUnit())) + " " + I2S(GetIssuedOrderId()) + " " + kind)
    endif
endfunction

function Gf_Foe takes integer n, real north returns nothing
    set gf_foe[n] = CreateUnit(Player(1), 'hfoo', gf_x[n], north - 100.0, 270.0)
endfunction

function Gf_Gone takes integer n returns nothing
    call Preload("PROBE gone " + I2S(gf_round) + " " + I2S(gf_ms) + " " + I2S(n) + " " + Gf_Where(n))
    call RemoveUnit(gf_foe[n])
    set gf_foe[n] = null
    set gf_phase[n] = gf_phase[n] + 1
endfunction

function Gf_Chase takes integer n returns nothing
    if n == 1 or gf_round == 1 then
        if gf_ms == 2000 then
            call PauseUnit(gf_foe[n], true)
        elseif gf_ms == 4500 then
            call Gf_Gone(n)
        endif
        return
    endif
    if gf_ms == 3000 then
        call SetUnitY(gf_foe[n], 650.0)
    endif
    if gf_phase[n] == 2 and gf_ms == gf_again + 2500 then
        call Gf_Gone(n)
    elseif gf_phase[n] == 0 and gf_foe[n] != null and Gf_North(n) >= 350.0 then
        call Gf_Gone(n)
    elseif n == 2 and gf_phase[n] == 1 and Gf_North(n) <= 250.0 then
        call Gf_Foe(n, Gf_North(n) + 300.0)
        set gf_phase[n] = 2
        set gf_again = gf_ms
        call Preload("PROBE second " + I2S(gf_round) + " " + I2S(gf_ms) + " " + I2S(n) + " " + Gf_Where(n))
    endif
endfunction

function Gf_Step takes integer n returns nothing
    local integer order
    if gf_ms == 1250 and gf_off[n] > 0.0 then
        call SetUnitY(gf_unit[n], -100.0)
    elseif gf_ms == 1500 and gf_round == 4 and n == 3 then
        call IssueImmediateOrder(gf_unit[n], "stop")
    elseif gf_ms == 2000 and gf_round != 3 and not (gf_round == 4 and n == 3) then
        if gf_round == 1 then
            call Gf_Foe(n, 222.0 + 4.0 * I2R(n))
        elseif gf_round == 2 and n == 1 then
            call Gf_Foe(n, 238.0)
        else
            call Gf_Foe(n, 350.0)
        endif
    endif
    if gf_round < 3 then
        call Gf_Chase(n)
    elseif gf_round == 4 and gf_foe[n] != null and gf_ms == 2500 + 2000 * n then
        call Gf_Gone(n)
    endif
    set order = GetUnitCurrentOrder(gf_unit[n])
    if order != gf_order[n] then
        set gf_order[n] = order
        call Preload("PROBE ord " + I2S(gf_round) + " " + I2S(gf_ms) + " " + I2S(n) + " " + I2S(order) + " " + Gf_Where(n))
    endif
    if ModuloInteger(gf_ms, 1000) == 0 then
        call Preload("PROBE at " + I2S(gf_round) + " " + I2S(gf_ms) + " " + I2S(n) + " " + Gf_Where(n))
    endif
endfunction

function Gf_Make takes nothing returns nothing
    local integer n = 1
    loop
        exitwhen n > 3
        if gf_unit[n] != null then
            call RemoveUnit(gf_unit[n])
        endif
        if gf_foe[n] != null then
            call RemoveUnit(gf_foe[n])
            set gf_foe[n] = null
        endif
        set gf_off[n] = 0.0
        if gf_round == 4 or (gf_round == 3 and n == 2) then
            set gf_off[n] = 600.0
        elseif gf_round == 3 and n == 1 then
            set gf_off[n] = 520.0
        elseif gf_round == 3 then
            set gf_off[n] = 900.0
        endif
        set gf_x[n] = -2250.0 + 1000.0 * I2R(n)
        set gf_unit[n] = CreateUnit(Player(0), 'hfoo', gf_x[n], gf_off[n] - 100.0, 90.0)
        call SetUnitUserData(gf_unit[n], n)
        set gf_order[n] = 0
        set gf_phase[n] = 0
        set n = n + 1
    endloop
    set gf_ms = 0
endfunction

function Gf_Tick takes nothing returns nothing
    local integer n = 1
    set gf_ms = gf_ms + 50
    loop
        exitwhen n > 3
        call Gf_Step(n)
        set n = n + 1
    endloop
    if gf_ms == 14000 then
        set gf_round = gf_round + 1
        if gf_round == 5 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("guard-home-far.txt")
            call PauseTimer(GetExpiredTimer())
        else
            call Gf_Make()
        endif
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local unit u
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
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Gf_Event)
    call Gf_Make()
    call TimerStart(CreateTimer(), 0.05, true, function Gf_Tick)
endfunction

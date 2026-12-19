// #3014: which place a player's idle unit remembers and goes back to. Lost Temple's centre creeps are removed first.
// Three rounds of 14 s with six units of Player 0 each, 500 apart (the third of round 3 is Player 1's).
//   round 1, an enemy Footman comes up 350 north of each at 3 s and is removed at 5.5 s: 1 left alone; 2 move, 3 attack
//   and 4 smart to a point 150 north at 0.5 s; 5 move at a unit 450 north that is removed at 2 s; 6 left alone, its
//   enemy has 1 life and falls to it
//   round 2, SetUnitY puts them north by 50, 100, 200, 300, 500 and 500 at 2 s, the sixth told to stop before it
//   round 3, by 500 at 3 s: 1 hold position before it, 2 a Peasant, 3 a Footman of Player 1, 4 after a finished move 150
//   north, 5 after a move that a stop broke off, 6 after RemoveGuardPosition
// "PROBE ev <round> <ms> <n> <order> <point|target|none>" for each order event, and every second
// "PROBE at <round> <ms> <n> <order> <y from where it was made> <x from there>".
// globals
//     unit array gp_unit
//     unit array gp_foe
//     real array gp_x
//     real array gp_y
//     integer gp_ms = 0
//     integer gp_round = 1
// endglobals

function Gp_Event takes nothing returns nothing
    local string kind = "none"
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set kind = "point"
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set kind = "target"
    endif
    if GetUnitUserData(GetTriggerUnit()) > 0 then
        call Preload("PROBE ev " + I2S(gp_round) + " " + I2S(gp_ms) + " " + I2S(GetUnitUserData(GetTriggerUnit())) + " " + I2S(GetIssuedOrderId()) + " " + kind)
    endif
endfunction

function Gp_Foe takes integer n returns nothing
    set gp_foe[n] = CreateUnit(Player(1), 'hfoo', GetUnitX(gp_unit[n]), GetUnitY(gp_unit[n]) + 350.0, 270.0)
    if n == 6 then
        call SetWidgetLife(gp_foe[n], 1.0)
    endif
endfunction

function Gp_Lift takes integer n, real away returns nothing
    call SetUnitY(gp_unit[n], GetUnitY(gp_unit[n]) + away)
endfunction

function Gp_Round1 takes integer n returns nothing
    if gp_ms == 500 and n == 2 then
        call IssuePointOrder(gp_unit[n], "move", gp_x[n], gp_y[n] + 150.0)
    elseif gp_ms == 500 and n == 3 then
        call IssuePointOrder(gp_unit[n], "attack", gp_x[n], gp_y[n] + 150.0)
    elseif gp_ms == 500 and n == 4 then
        call IssuePointOrder(gp_unit[n], "smart", gp_x[n], gp_y[n] + 150.0)
    elseif gp_ms == 500 and n == 5 then
        set gp_foe[n] = CreateUnit(Player(0), 'hfoo', gp_x[n], gp_y[n] + 550.0, 270.0)
        call IssueTargetOrder(gp_unit[n], "move", gp_foe[n])
    elseif gp_ms == 2000 and n == 5 then
        call RemoveUnit(gp_foe[n])
    elseif gp_ms == 3000 then
        call Gp_Foe(n)
    elseif gp_ms == 5500 then
        call RemoveUnit(gp_foe[n])
    endif
endfunction

function Gp_Round2 takes integer n returns nothing
    if gp_ms == 500 and n == 6 then
        call IssueImmediateOrder(gp_unit[n], "stop")
    elseif gp_ms == 2000 then
        if n == 1 then
            call Gp_Lift(n, 50.0)
        elseif n < 5 then
            call Gp_Lift(n, 100.0 * I2R(n - 1))
        else
            call Gp_Lift(n, 500.0)
        endif
    endif
endfunction

function Gp_Round3 takes integer n returns nothing
    if gp_ms == 500 and n == 1 then
        call IssueImmediateOrder(gp_unit[n], "holdposition")
    elseif gp_ms == 500 and (n == 4 or n == 5) then
        call IssuePointOrder(gp_unit[n], "move", gp_x[n], gp_y[n] + 150.0)
    elseif gp_ms == 750 and n == 5 then
        call IssueImmediateOrder(gp_unit[n], "stop")
    elseif gp_ms == 500 and n == 6 then
        call RemoveGuardPosition(gp_unit[n])
    elseif gp_ms == 3000 then
        call Gp_Lift(n, 500.0)
    endif
endfunction

function Gp_Make takes nothing returns nothing
    local integer n = 1
    local integer id
    local player owner
    loop
        exitwhen n > 6
        if gp_unit[n] != null then
            call RemoveUnit(gp_unit[n])
        endif
        set id = 'hfoo'
        set owner = Player(0)
        if gp_round == 3 and n == 2 then
            set id = 'hpea'
        elseif gp_round == 3 and n == 3 then
            set owner = Player(1)
        endif
        set gp_x[n] = -1750.0 + 500.0 * I2R(n)
        set gp_y[n] = -600.0
        set gp_unit[n] = CreateUnit(owner, id, gp_x[n], gp_y[n], 90.0)
        call SetUnitUserData(gp_unit[n], n)
        set n = n + 1
    endloop
    set gp_ms = 0
endfunction

function Gp_Tick takes nothing returns nothing
    local integer n = 1
    set gp_ms = gp_ms + 250
    loop
        exitwhen n > 6
        if gp_round == 1 then
            call Gp_Round1(n)
        elseif gp_round == 2 then
            call Gp_Round2(n)
        else
            call Gp_Round3(n)
        endif
        if ModuloInteger(gp_ms, 1000) == 0 then
            call Preload("PROBE at " + I2S(gp_round) + " " + I2S(gp_ms) + " " + I2S(n) + " " + I2S(GetUnitCurrentOrder(gp_unit[n])) + " " + I2S(R2I(GetUnitY(gp_unit[n]) - gp_y[n])) + " " + I2S(R2I(GetUnitX(gp_unit[n]) - gp_x[n])))
        endif
        set n = n + 1
    endloop
    if gp_ms == 14000 then
        set gp_round = gp_round + 1
        if gp_round == 4 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("guard-place.txt")
            call PauseTimer(GetExpiredTimer())
        else
            call Gp_Make()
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
    call TriggerAddAction(t, function Gp_Event)
    call Gp_Make()
    call TimerStart(CreateTimer(), 0.25, true, function Gp_Tick)
endfunction

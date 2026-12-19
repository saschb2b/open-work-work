// #3004: what SetUnitPosition does to the order a unit carries out. Lost Temple's centre creeps are removed first. Each
// Player 0 unit below gets its order at 0.5 s and is set on the spot where it stands at 1.5 s:
//   1 none  2 move  3 smart  4 attack-move  5 patrol  6 move at a Footman  7 smart at a Footman  8 attack a Farm
//   9 holdposition  10 a Peasant harvests a tree  11 move, by SetUnitX and SetUnitY  12 move, by SetUnitPositionLoc
//   13 a Peasant builds a Farm  14 an Archmage's blizzard  15 patrol at a Footman  16 none, set 96 north of its spot
//   17 move, then paused  18 move, then hidden  19 move, then killed  20 a Barracks that trains  21 a Guard Tower
// "PROBE set <n> <order before> <order right after>", "PROBE ev <ms> <n> <order id> cur=<current order inside> y=<its y>"
// for every immediate order event, and 0.5 s later "PROBE end <n> <order> <distance walked since>".
// globals
//     unit array tp_unit
//     integer tp_ms = 0
//     real array tp_x
//     real array tp_y
//     destructable tp_tree = null
// endglobals

function Tp_Event takes nothing returns nothing
    call Preload("PROBE ev " + I2S(tp_ms) + " " + I2S(GetUnitUserData(GetTriggerUnit())) + " " + I2S(GetIssuedOrderId()) + " cur=" + I2S(GetUnitCurrentOrder(GetTriggerUnit())) + " y=" + I2S(R2I(GetUnitY(GetTriggerUnit()))))
endfunction

function Tp_Order takes nothing returns nothing
    call IssuePointOrder(tp_unit[2], "move", GetUnitX(tp_unit[2]), 1200.0)
    call IssuePointOrder(tp_unit[3], "smart", GetUnitX(tp_unit[3]), 1200.0)
    call IssuePointOrder(tp_unit[4], "attack", GetUnitX(tp_unit[4]), 1200.0)
    call IssuePointOrder(tp_unit[5], "patrol", GetUnitX(tp_unit[5]), 1200.0)
    call IssueTargetOrder(tp_unit[6], "move", tp_unit[30])
    call IssueTargetOrder(tp_unit[7], "smart", tp_unit[30])
    call IssueTargetOrder(tp_unit[8], "attack", tp_unit[31])
    call IssueImmediateOrder(tp_unit[9], "holdposition")
    call IssueTargetOrder(tp_unit[10], "harvest", tp_tree)
    call IssuePointOrder(tp_unit[11], "move", GetUnitX(tp_unit[11]), 1200.0)
    call IssuePointOrder(tp_unit[12], "move", GetUnitX(tp_unit[12]), 1200.0)
    call IssueBuildOrder(tp_unit[13], "hhou", GetUnitX(tp_unit[13]), 1000.0)
    call IssuePointOrder(tp_unit[14], "blizzard", GetUnitX(tp_unit[14]), 0.0)
    call IssueTargetOrder(tp_unit[15], "patrol", tp_unit[30])
    call IssuePointOrder(tp_unit[17], "move", GetUnitX(tp_unit[17]), 1200.0)
    call IssuePointOrder(tp_unit[18], "move", GetUnitX(tp_unit[18]), 1200.0)
    call IssuePointOrder(tp_unit[19], "move", GetUnitX(tp_unit[19]), 1200.0)
    call IssueImmediateOrderById(tp_unit[20], 'hfoo')
endfunction

function Tp_Set takes integer n returns nothing
    local integer before = GetUnitCurrentOrder(tp_unit[n])
    local location p = GetUnitLoc(tp_unit[n])
    if n == 11 then
        call SetUnitX(tp_unit[n], GetUnitX(tp_unit[n]))
        call SetUnitY(tp_unit[n], GetUnitY(tp_unit[n]))
    elseif n == 12 then
        call SetUnitPositionLoc(tp_unit[n], p)
    elseif n == 16 then
        call SetUnitPosition(tp_unit[n], GetUnitX(tp_unit[n]), GetUnitY(tp_unit[n]) + 96.0)
    else
        call SetUnitPosition(tp_unit[n], GetUnitX(tp_unit[n]), GetUnitY(tp_unit[n]))
    endif
    call RemoveLocation(p)
    call Preload("PROBE set " + I2S(n) + " " + I2S(before) + " " + I2S(GetUnitCurrentOrder(tp_unit[n])))
    set tp_x[n] = GetUnitX(tp_unit[n])
    set tp_y[n] = GetUnitY(tp_unit[n])
endfunction

function Tp_Tick takes nothing returns nothing
    local integer n = 1
    local real dx
    local real dy
    set tp_ms = tp_ms + 250
    if tp_ms == 500 then
        call Tp_Order()
    elseif tp_ms == 1250 then
        call PauseUnit(tp_unit[17], true)
        call ShowUnit(tp_unit[18], false)
        call KillUnit(tp_unit[19])
    elseif tp_ms == 1500 or tp_ms == 2000 then
        loop
            exitwhen n > 21
            if tp_ms == 1500 then
                call Tp_Set(n)
            else
                set dx = GetUnitX(tp_unit[n]) - tp_x[n]
                set dy = GetUnitY(tp_unit[n]) - tp_y[n]
                call Preload("PROBE end " + I2S(n) + " " + I2S(GetUnitCurrentOrder(tp_unit[n])) + " " + I2S(R2I(SquareRoot(dx * dx + dy * dy) + 0.5)))
            endif
            set n = n + 1
        endloop
    endif
    if tp_ms == 2000 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("teleport-orders.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Tp_Make takes integer n, integer id, integer player, real x, real y returns nothing
    set tp_unit[n] = CreateUnit(Player(player), id, x, y, 90.0)
    call SetUnitUserData(tp_unit[n], n)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local integer n = 1
    local integer id
    local trigger t = CreateTrigger()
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
        exitwhen n > 21
        set id = 'hfoo'
        if n == 10 or n == 13 then
            set id = 'hpea'
        elseif n == 14 then
            set id = 'Hamg'
        elseif n == 20 then
            set id = 'hbar'
        elseif n == 21 then
            set id = 'hgtw'
        endif
        if n > 19 then
            call Tp_Make(n, id, 0, -7000.0 + 320.0 * I2R(n), -1100.0)
        else
            call Tp_Make(n, id, 0, -1900.0 + 200.0 * I2R(n), -600.0)
        endif
        set n = n + 1
    endloop
    call SelectHeroSkill(tp_unit[14], 'AHbz')
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 1000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 1000)
    call Tp_Make(30, 'hfoo', 0, 0.0, 900.0)
    call Tp_Make(31, 'hhou', 1, 0.0, 300.0)
    set tp_tree = CreateDestructable('LTlt', 400.0, 200.0, 270.0, 1.0, 0)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function Tp_Event)
    call TimerStart(CreateTimer(), 0.25, true, function Tp_Tick)
endfunction

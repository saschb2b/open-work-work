// When a helper of a building site takes over from its first builder (#3355). Twelve players, each with a Farm that a
// Peasant builds, told to stop at 6.0 s, 6.1 s … 7.1 s, the same picture for each of them. Two rounds: one helper, then three
// helpers who come from different distances. Rows: the round, the case, then
//   begin K T     helper K begins the repair at T seconds (his spell effect event)
//   leave T       the first builder is told to stop
//   event K T ID  an order of helper K after that
//   pay T G L     the gold and lumber the player spent since the round's 5.0 s, when it changed after the builder left
//   life T N      the building's life every 0.1 s from the leave to 1.2 s after it, in one row
// Run: tools/oww.py parity repair-takeover --ensure --timeout 300 --stock MAP (a flat map)
//
// globals
//     unit array rto_who
//     unit array rto_site
//     integer array rto_gold
//     integer array rto_wood
//     boolean array rto_left
//     string array rto_life
//     integer rto_round = 0
//     integer rto_helpers = 1
//     integer rto_i = 0
//     timer rto_clock = null
// endglobals

function RTO_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function RTO_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function RTO_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("repair-takeover.txt")
endfunction

function RTO_Time takes nothing returns string
    return R2SW(TimerGetElapsed(rto_clock), 1, 3)
endfunction

function RTO_Row takes integer i, string s returns nothing
    call Preload("PROBE " + I2S(rto_round) + " " + I2S(i) + " " + s)
endfunction

function RTO_Which takes unit u returns integer
    local integer i = GetPlayerId(GetOwningPlayer(u))
    local integer k = 0
    loop
        exitwhen k > 3
        if rto_who[i * 4 + k] == u then
            return k
        endif
        set k = k + 1
    endloop
    return 0
endfunction

function RTO_Begin takes nothing returns nothing
    local integer k = RTO_Which(GetTriggerUnit())
    local integer i = GetPlayerId(GetOwningPlayer(GetTriggerUnit()))
    if k > 0 then
        call RTO_Row(i, "begin " + I2S(k) + " " + RTO_Time())
    endif
endfunction

function RTO_Order takes nothing returns nothing
    local integer k = RTO_Which(GetTriggerUnit())
    local integer i = GetPlayerId(GetOwningPlayer(GetTriggerUnit()))
    if k > 0 and rto_left[i] then
        call RTO_Row(i, "event " + I2S(k) + " " + RTO_Time() + " " + I2S(GetIssuedOrderId()))
    endif
endfunction

function RTO_FindSite takes nothing returns nothing
    if IsUnitType(GetEnumUnit(), UNIT_TYPE_STRUCTURE) then
        set rto_site[rto_i] = GetEnumUnit()
    endif
endfunction

function RTO_Look takes nothing returns nothing
    local integer i = 0
    local player p
    loop
        exitwhen i == 12
        set p = Player(i)
        if rto_left[i] and (GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD) != rto_gold[i] or GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER) != rto_wood[i]) then
            set rto_gold[i] = GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD)
            set rto_wood[i] = GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER)
            call RTO_Row(i, "pay " + RTO_Time() + " " + I2S(20000 - rto_gold[i]) + " " + I2S(20000 - rto_wood[i]))
        endif
        set i = i + 1
    endloop
endfunction

function RTO_Lives takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 12
        if rto_left[i] and StringLength(rto_life[i]) < 120 then
            set rto_life[i] = rto_life[i] + " " + R2SW(GetUnitState(rto_site[i], UNIT_STATE_LIFE), 1, 1)
        endif
        set i = i + 1
    endloop
endfunction

function RTO_Case takes integer i returns nothing
    local real x = -1200.0 + 800.0 * ModuloInteger(i, 4)
    local real y = 900.0 - 900.0 * (i / 4)
    local integer k = 1
    local player p = Player(i)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 20000)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER, 20000)
    call SetPlayerState(p, PLAYER_STATE_FOOD_CAP_CEILING, 100)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    set rto_left[i] = false
    set rto_life[i] = ""
    set rto_who[i * 4] = CreateUnit(p, 'hpea', x - 160.0, y, 0.0)
    loop
        exitwhen k > rto_helpers
        set rto_who[i * 4 + k] = CreateUnit(p, 'hpea', x - 100.0 + 80.0 * k, y - 160.0 - 50.0 * k, 90.0)
        set k = k + 1
    endloop
    call IssueBuildOrderById(rto_who[i * 4], 'hhou', x, y)
endfunction

function RTO_Help takes nothing returns nothing
    local integer k
    local group g
    set rto_i = 0
    loop
        exitwhen rto_i == 12
        set g = CreateGroup()
        call GroupEnumUnitsOfPlayer(g, Player(rto_i), null)
        call ForGroup(g, function RTO_FindSite)
        call DestroyGroup(g)
        set k = 1
        loop
            exitwhen k > rto_helpers
            call IssueTargetOrder(rto_who[rto_i * 4 + k], "repair", rto_site[rto_i])
            set k = k + 1
        endloop
        set rto_i = rto_i + 1
    endloop
endfunction

function RTO_Watch takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 12
        call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_GOLD, 20000)
        call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_LUMBER, 20000)
        set rto_gold[i] = 20000
        set rto_wood[i] = 20000
        set i = i + 1
    endloop
    set rto_i = 0
endfunction

function RTO_Leave takes nothing returns nothing
    local integer i = rto_i
    set rto_i = i + 1
    if i < 11 then
        call TimerStart(GetExpiredTimer(), 0.1, false, function RTO_Leave)
    endif
    set rto_gold[i] = GetPlayerState(Player(i), PLAYER_STATE_RESOURCE_GOLD)
    set rto_wood[i] = GetPlayerState(Player(i), PLAYER_STATE_RESOURCE_LUMBER)
    set rto_left[i] = true
    call RTO_Row(i, "leave " + RTO_Time() + " pay " + I2S(20000 - rto_gold[i]) + " " + I2S(20000 - rto_wood[i]))
    call IssueImmediateOrder(rto_who[i * 4], "stop")
    set rto_life[i] = R2SW(GetUnitState(rto_site[i], UNIT_STATE_LIFE), 1, 1)
endfunction

function RTO_Start takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 12
        call RTO_Case(i)
        set i = i + 1
    endloop
    call TimerStart(rto_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 1.5, false, function RTO_Help)
    call TimerStart(CreateTimer(), 5.0, false, function RTO_Watch)
    call TimerStart(CreateTimer(), 6.0, false, function RTO_Leave)
endfunction

function RTO_Finish takes nothing returns nothing
    local integer i = 0
    local integer k
    loop
        exitwhen i == 12
        call RTO_Row(i, "life " + rto_life[i])
        set k = 0
        loop
            exitwhen k > 3
            if rto_who[i * 4 + k] != null then
                call RemoveUnit(rto_who[i * 4 + k])
            endif
            set k = k + 1
        endloop
        call RemoveUnit(rto_site[i])
        set i = i + 1
    endloop
    set rto_round = rto_round + 1
    if rto_round == 2 then
        call RTO_End()
        return
    endif
    set rto_helpers = 3
    call TimerStart(CreateTimer(), 0.5, false, function RTO_Start)
    call TimerStart(GetExpiredTimer(), 10.0, false, function RTO_Finish)
endfunction

function RTO_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    local trigger b = CreateTrigger()
    local integer i = 0
    local integer j
    loop
        exitwhen i > 11
        set j = 0
        loop
            exitwhen j > 11
            if i != j then
                call SetPlayerAlliance(Player(i), Player(j), ALLIANCE_PASSIVE, true)
            endif
            set j = j + 1
        endloop
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(b, Player(i), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
        set i = i + 1
    endloop
    call TriggerAddAction(t, function RTO_Order)
    call TriggerAddAction(b, function RTO_Begin)
    set rto_clock = CreateTimer()
    call RTO_Start()
    call TimerStart(CreateTimer(), 0.01, true, function RTO_Look)
    call TimerStart(CreateTimer(), 0.1, true, function RTO_Lives)
    call TimerStart(CreateTimer(), 9.0, false, function RTO_Finish)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function RTO_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function RTO_Run)
endfunction

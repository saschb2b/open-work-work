// What a building site does after a helper has taken it over from its first builder (#3355). Twelve players at once, each
// with a Farm that a Peasant builds, three helpers from 1.5 s on (case 8: one) and an idle Peasant. The builder is told to
// stop at 6.0 s. At 8.0 s, when a helper has taken over (he is N, the others are L and M):
//   0 nothing more   1 L stops   2 L and M stop   3 the idle one helps   4 L stops and helps again at 8.5 s
//   5 the first builder helps   6 N stops   7 nothing, but the builder was told to repair right after his stop at 6.0 s
//   8 the idle one helps (one helper before)   9 L gets the repair order once more
//   10 the builder was paused at 6.0 s, not stopped, and goes on   11 L had stopped at 5.0 s
// Rows: the case, then
//   begin K T     worker K (0 the builder, 1 to 3 the helpers, 4 the idle one) begins the repair at T seconds
//   event K T ID  an order from 5.9 s on
//   pay T G L     the gold and lumber spent since 5.0 s, when it changed
//   life A        the building's life every 0.25 s from A seconds on, twelve values
// Run: tools/oww.py parity repair-takeover-more --ensure --timeout 300 --stock MAP (a flat map)
//
// globals
//     unit array rtm_who
//     unit array rtm_site
//     integer array rtm_gold
//     integer array rtm_wood
//     integer array rtm_first
//     string array rtm_life
//     integer rtm_i = 0
//     integer rtm_n = 0
//     boolean rtm_on = false
//     timer rtm_clock = null
// endglobals

function RTM_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function RTM_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function RTM_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("repair-takeover-more.txt")
endfunction

function RTM_Time takes nothing returns string
    return R2SW(TimerGetElapsed(rtm_clock), 1, 3)
endfunction

function RTM_Row takes integer i, string s returns nothing
    call Preload("PROBE " + I2S(i) + " " + s)
endfunction

function RTM_Which takes unit u returns integer
    local integer i = GetPlayerId(GetOwningPlayer(u))
    local integer k = 0
    loop
        exitwhen k > 4
        if rtm_who[i * 5 + k] == u then
            return k
        endif
        set k = k + 1
    endloop
    return -1
endfunction

function RTM_Begin takes nothing returns nothing
    local integer k = RTM_Which(GetTriggerUnit())
    local integer i = GetPlayerId(GetOwningPlayer(GetTriggerUnit()))
    call RTM_Row(i, "begin " + I2S(k) + " " + RTM_Time())
    if rtm_on and rtm_first[i] == 0 and k > 0 and k < 4 then
        set rtm_first[i] = k
    endif
endfunction

function RTM_Order takes nothing returns nothing
    if rtm_on then
        call RTM_Row(GetPlayerId(GetOwningPlayer(GetTriggerUnit())), "event " + I2S(RTM_Which(GetTriggerUnit())) + " " + RTM_Time() + " " + I2S(GetIssuedOrderId()))
    endif
endfunction

function RTM_FindSite takes nothing returns nothing
    if IsUnitType(GetEnumUnit(), UNIT_TYPE_STRUCTURE) then
        set rtm_site[rtm_i] = GetEnumUnit()
    endif
endfunction

function RTM_Look takes nothing returns nothing
    local integer i = 0
    local player p
    loop
        exitwhen i == 12
        set p = Player(i)
        if rtm_on and (GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD) != rtm_gold[i] or GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER) != rtm_wood[i]) then
            set rtm_gold[i] = GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD)
            set rtm_wood[i] = GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER)
            call RTM_Row(i, "pay " + RTM_Time() + " " + I2S(20000 - rtm_gold[i]) + " " + I2S(20000 - rtm_wood[i]))
        endif
        set i = i + 1
    endloop
endfunction

function RTM_Lives takes nothing returns nothing
    local integer i = 0
    if rtm_n == 0 then
        call TimerStart(GetExpiredTimer(), 0.25, true, function RTM_Lives)
    endif
    loop
        exitwhen i == 12
        if ModuloInteger(rtm_n, 12) == 0 then
            if rtm_n > 0 then
                call RTM_Row(i, rtm_life[i])
            endif
            set rtm_life[i] = "life " + R2SW(TimerGetElapsed(rtm_clock), 1, 2)
        endif
        set rtm_life[i] = rtm_life[i] + " " + R2SW(GetUnitState(rtm_site[i], UNIT_STATE_LIFE), 1, 1)
        set i = i + 1
    endloop
    set rtm_n = rtm_n + 1
endfunction

function RTM_Case takes integer i returns nothing
    local real x = -1200.0 + 800.0 * ModuloInteger(i, 4)
    local real y = 900.0 - 900.0 * (i / 4)
    local integer k = 1
    local player p = Player(i)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 20000)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER, 20000)
    call SetPlayerState(p, PLAYER_STATE_FOOD_CAP_CEILING, 100)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    set rtm_first[i] = 0
    set rtm_who[i * 5] = CreateUnit(p, 'hpea', x - 160.0, y, 0.0)
    loop
        exitwhen k > 3
        if k == 1 or i != 8 then
            set rtm_who[i * 5 + k] = CreateUnit(p, 'hpea', x - 100.0 + 80.0 * k, y - 160.0 - 50.0 * k, 90.0)
        endif
        set k = k + 1
    endloop
    set rtm_who[i * 5 + 4] = CreateUnit(p, 'hpea', x, y + 180.0, 270.0)
    call IssueBuildOrderById(rtm_who[i * 5], 'hhou', x, y)
endfunction

function RTM_Help takes nothing returns nothing
    local integer k
    local group g
    set rtm_i = 0
    loop
        exitwhen rtm_i == 12
        set g = CreateGroup()
        call GroupEnumUnitsOfPlayer(g, Player(rtm_i), null)
        call ForGroup(g, function RTM_FindSite)
        call DestroyGroup(g)
        set k = 1
        loop
            exitwhen k > 3
            if rtm_who[rtm_i * 5 + k] != null then
                call IssueTargetOrder(rtm_who[rtm_i * 5 + k], "repair", rtm_site[rtm_i])
            endif
            set k = k + 1
        endloop
        set rtm_i = rtm_i + 1
    endloop
endfunction

function RTM_Watch takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 12
        call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_GOLD, 20000)
        call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_LUMBER, 20000)
        set rtm_gold[i] = 20000
        set rtm_wood[i] = 20000
        set i = i + 1
    endloop
    call IssueImmediateOrder(rtm_who[11 * 5 + 1], "stop")
endfunction

function RTM_Leave takes nothing returns nothing
    local integer i = 0
    set rtm_on = true
    loop
        exitwhen i == 12
        if i == 10 then
            call PauseUnit(rtm_who[i * 5], true)
        else
            call IssueImmediateOrder(rtm_who[i * 5], "stop")
        endif
        if i == 7 then
            call IssueTargetOrder(rtm_who[i * 5], "repair", rtm_site[i])
        endif
        set i = i + 1
    endloop
endfunction

// The helpers who did not take over: the first of them, or the second.
function RTM_Left takes integer i, integer nth returns unit
    local integer k = 1
    loop
        exitwhen k > 3
        if k != rtm_first[i] then
            if nth == 0 then
                return rtm_who[i * 5 + k]
            endif
            set nth = nth - 1
        endif
        set k = k + 1
    endloop
    return null
endfunction

function RTM_Then takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 12
        call RTM_Row(i, "first " + I2S(rtm_first[i]))
        set i = i + 1
    endloop
    call IssueImmediateOrder(RTM_Left(1, 0), "stop")
    call IssueImmediateOrder(RTM_Left(2, 0), "stop")
    call IssueImmediateOrder(RTM_Left(2, 1), "stop")
    call IssueTargetOrder(rtm_who[3 * 5 + 4], "repair", rtm_site[3])
    call IssueImmediateOrder(RTM_Left(4, 0), "stop")
    call IssueTargetOrder(rtm_who[5 * 5], "repair", rtm_site[5])
    call IssueImmediateOrder(rtm_who[6 * 5 + rtm_first[6]], "stop")
    call IssueTargetOrder(rtm_who[8 * 5 + 4], "repair", rtm_site[8])
    call IssueTargetOrder(RTM_Left(9, 0), "repair", rtm_site[9])
    call PauseUnit(rtm_who[10 * 5], false)
endfunction

function RTM_Again takes nothing returns nothing
    call IssueTargetOrder(RTM_Left(4, 0), "repair", rtm_site[4])
endfunction

function RTM_Finish takes nothing returns nothing
    set rtm_on = false
    call RTM_End()
endfunction

function RTM_Run takes nothing returns nothing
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
        call RTM_Case(i)
        set i = i + 1
    endloop
    call TriggerAddAction(t, function RTM_Order)
    call TriggerAddAction(b, function RTM_Begin)
    set rtm_clock = CreateTimer()
    call TimerStart(rtm_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 1.5, false, function RTM_Help)
    call TimerStart(CreateTimer(), 5.0, false, function RTM_Watch)
    call TimerStart(CreateTimer(), 5.25, false, function RTM_Lives)
    call TimerStart(CreateTimer(), 6.0, false, function RTM_Leave)
    call TimerStart(CreateTimer(), 8.0, false, function RTM_Then)
    call TimerStart(CreateTimer(), 8.5, false, function RTM_Again)
    call TimerStart(CreateTimer(), 0.01, true, function RTM_Look)
    call TimerStart(CreateTimer(), 14.4, false, function RTM_Finish)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function RTM_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function RTM_Run)
endfunction

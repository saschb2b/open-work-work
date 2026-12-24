// What the helpers of a building that goes up do when its first builder leaves it (#3355). Eleven cases at once, each
// with a player of its own (all allied), a Peasant who builds and one to four who are told at 1.5 s to repair his site.
// At 6 s:
//   stop-1 to stop-4   the builder is told to stop, with one, two, three and four helpers
//   move, die, gone    he walks off, is killed, is removed, with two helpers
//   pause              he is paused, with two helpers
//   helper             a helper of three is told to stop
//   tower, hall        stop with two helpers at a Scout Tower and at a Town Hall
// Rows from 5.9 s to 9 s: the case, the seconds to hundredths, who (b the builder, 1 to 4 the helpers), then
//   event ID          an order of his, with "site" when it aims at the building
//   now ID            the order he reads, when it changed (looked at every 0.05 s)
//   pay G L life N    the player's gold and lumber spent since 5.9 s and the building's life, when the gold or lumber did
// Run: tools/oww.py parity repair-leader --ensure --timeout 300 --stock MAP (a flat map)
//
// globals
//     string array rld_name
//     unit array rld_who
//     unit array rld_site
//     integer array rld_helpers
//     integer array rld_was
//     integer array rld_gold
//     integer array rld_wood
//     integer rld_cases = 0
//     integer rld_i = 0
//     timer rld_clock = null
//     boolean rld_on = false
// endglobals

function RLD_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function RLD_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function RLD_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("repair-leader.txt")
endfunction

function RLD_Time takes nothing returns string
    return R2SW(TimerGetElapsed(rld_clock), 1, 2)
endfunction

function RLD_Name takes integer k returns string
    if k == 0 then
        return "b"
    endif
    return I2S(k)
endfunction

function RLD_Row takes integer i, string s returns nothing
    call Preload("PROBE " + rld_name[i] + " " + RLD_Time() + " " + s)
endfunction

function RLD_Order takes nothing returns nothing
    local integer i = GetPlayerId(GetTriggerPlayer())
    local integer k = 0
    local string s = ""
    if not rld_on or i >= rld_cases then
        return
    endif
    loop
        exitwhen k > 4
        if GetTriggerUnit() == rld_who[i * 5 + k] then
            if GetOrderTarget() != null and GetOrderTargetUnit() == rld_site[i] then
                set s = " site"
            endif
            call RLD_Row(i, RLD_Name(k) + " event " + I2S(GetIssuedOrderId()) + s)
        endif
        set k = k + 1
    endloop
endfunction

function RLD_FindSite takes nothing returns nothing
    if IsUnitType(GetEnumUnit(), UNIT_TYPE_STRUCTURE) then
        set rld_site[rld_i] = GetEnumUnit()
    endif
endfunction

function RLD_Look takes nothing returns nothing
    local integer i = 0
    local integer k
    local integer id
    local player p
    if not rld_on then
        return
    endif
    loop
        exitwhen i == rld_cases
        set k = 0
        loop
            exitwhen k > rld_helpers[i]
            set id = GetUnitCurrentOrder(rld_who[i * 5 + k])
            if id != rld_was[i * 5 + k] then
                set rld_was[i * 5 + k] = id
                call RLD_Row(i, RLD_Name(k) + " now " + I2S(id))
            endif
            set k = k + 1
        endloop
        set p = Player(i)
        if GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD) != rld_gold[i] or GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER) != rld_wood[i] then
            set rld_gold[i] = GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD)
            set rld_wood[i] = GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER)
            call RLD_Row(i, "pay " + I2S(20000 - rld_gold[i]) + " " + I2S(20000 - rld_wood[i]) + " life " + R2SW(GetUnitState(rld_site[i], UNIT_STATE_LIFE), 1, 1))
        endif
        set i = i + 1
    endloop
endfunction

function RLD_Case takes string name, integer id, integer helpers returns nothing
    local integer i = rld_cases
    local real x = -1200.0 + 800.0 * ModuloInteger(i, 4)
    local real y = 900.0 - 900.0 * (i / 4)
    local integer k = 1
    local player p = Player(i)
    set rld_name[i] = name
    set rld_helpers[i] = helpers
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 20000)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER, 20000)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    call SetPlayerState(p, PLAYER_STATE_FOOD_CAP_CEILING, 100)
    set rld_who[i * 5] = CreateUnit(p, 'hpea', x - 160.0, y, 0.0)
    loop
        exitwhen k > helpers
        set rld_who[i * 5 + k] = CreateUnit(p, 'hpea', x - 100.0 + 80.0 * k, y - 220.0, 90.0)
        set k = k + 1
    endloop
    call IssueBuildOrderById(rld_who[i * 5], id, x, y)
    set rld_cases = i + 1
endfunction

function RLD_Help takes nothing returns nothing
    local integer k
    local group g
    set rld_i = 0
    loop
        exitwhen rld_i == rld_cases
        set g = CreateGroup()
        call GroupEnumUnitsOfPlayer(g, Player(rld_i), null)
        call ForGroup(g, function RLD_FindSite)
        call DestroyGroup(g)
        set k = 1
        loop
            exitwhen k > rld_helpers[rld_i]
            call IssueTargetOrder(rld_who[rld_i * 5 + k], "repair", rld_site[rld_i])
            set k = k + 1
        endloop
        set rld_i = rld_i + 1
    endloop
endfunction

function RLD_Watch takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == rld_cases
        call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_GOLD, 20000)
        call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_LUMBER, 20000)
        set rld_gold[i] = 20000
        set rld_wood[i] = 20000
        call RLD_Row(i, "begin life " + R2SW(GetUnitState(rld_site[i], UNIT_STATE_LIFE), 1, 1))
        set i = i + 1
    endloop
    set rld_on = true
endfunction

function RLD_Leave takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == rld_cases
        call RLD_Row(i, "leaves")
        if rld_name[i] == "move" then
            call IssuePointOrder(rld_who[i * 5], "move", GetUnitX(rld_who[i * 5]) - 200.0, GetUnitY(rld_who[i * 5]) + 200.0)
        elseif rld_name[i] == "die" then
            call KillUnit(rld_who[i * 5])
        elseif rld_name[i] == "gone" then
            call RemoveUnit(rld_who[i * 5])
        elseif rld_name[i] == "pause" then
            call PauseUnit(rld_who[i * 5], true)
        elseif rld_name[i] == "helper" then
            call IssueImmediateOrder(rld_who[i * 5 + 2], "stop")
        else
            call IssueImmediateOrder(rld_who[i * 5], "stop")
        endif
        set i = i + 1
    endloop
endfunction

function RLD_Finish takes nothing returns nothing
    local integer i = 0
    set rld_on = false
    loop
        exitwhen i == rld_cases
        call RLD_Row(i, "end pay " + I2S(20000 - GetPlayerState(Player(i), PLAYER_STATE_RESOURCE_GOLD)) + " " + I2S(20000 - GetPlayerState(Player(i), PLAYER_STATE_RESOURCE_LUMBER)) + " life " + R2SW(GetUnitState(rld_site[i], UNIT_STATE_LIFE), 1, 1))
        set i = i + 1
    endloop
    call RLD_End()
endfunction

function RLD_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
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
        set i = i + 1
    endloop
    call TriggerAddAction(t, function RLD_Order)
    call RLD_Case("stop-1", 'hhou', 1)
    call RLD_Case("stop-2", 'hhou', 2)
    call RLD_Case("stop-3", 'hhou', 3)
    call RLD_Case("stop-4", 'hhou', 4)
    call RLD_Case("move", 'hhou', 2)
    call RLD_Case("die", 'hhou', 2)
    call RLD_Case("gone", 'hhou', 2)
    call RLD_Case("pause", 'hhou', 2)
    call RLD_Case("helper", 'hhou', 3)
    call RLD_Case("tower", 'hwtw', 2)
    call RLD_Case("hall", 'htow', 2)
    set rld_clock = CreateTimer()
    call TimerStart(rld_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 1.5, false, function RLD_Help)
    call TimerStart(CreateTimer(), 5.9, false, function RLD_Watch)
    call TimerStart(CreateTimer(), 0.05, true, function RLD_Look)
    call TimerStart(CreateTimer(), 6.0, false, function RLD_Leave)
    call TimerStart(CreateTimer(), 9.0, false, function RLD_Finish)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function RLD_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function RLD_Run)
endfunction

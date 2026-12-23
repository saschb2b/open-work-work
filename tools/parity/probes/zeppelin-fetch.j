// PROBE (#3002, #3327, #3340): a unit that sends itself aboard a Goblin Zeppelin ("smart" or "board"): how the Zeppelin
// comes to fetch it, in which order it takes several, and what the orders of both change. Places are relative to the
// Zeppelin's first one, x east and y north. Every row has the case, then t, the hundredths of a second since its orders, then
//   r and what the order calls returned
//   o, p, t: an order event without a target, at a point and at a target: the unit, the order's id, the unit it names
//   s whenever it changes, looked at every 0.02 s: the holder's order, the units aboard, each other unit's order
//   at, every half second: the holder's place, then the first unit's
// Run: tools/oww.py parity zeppelin-fetch --ensure --timeout 600
//
// globals
//     integer zfe_case = 0
//     integer zfe_tick = 0
//     unit zfe_a = null
//     unit array zfe_u
//     integer zfe_n = 0
//     real zfe_x = -250.0
//     real zfe_y = 3000.0
//     timer zfe_clock = null
//     string zfe_last = ""
//     string zfe_said = ""
//     boolean zfe_quiet = true
// endglobals

function ZFE_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function ZFE_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function ZFE_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("zeppelin-fetch.txt")
endfunction

function ZFE_Log takes string s returns nothing
    call Preload("PROBE " + I2S(zfe_case) + " t=" + I2S(R2I(TimerGetElapsed(zfe_clock) * 100.0 + 0.5)) + " " + s)
endfunction

function ZFE_Name takes unit u returns string
    local integer i = 0
    if u == null then
        return "none"
    elseif u == zfe_a then
        return "holder"
    endif
    loop
        exitwhen i == zfe_n
        if u == zfe_u[i] then
            return "u" + I2S(i)
        endif
        set i = i + 1
    endloop
    return "other"
endfunction

function ZFE_Order takes nothing returns nothing
    local string s = "o "
    if zfe_quiet then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t "
    endif
    call ZFE_Log(s + ZFE_Name(GetTriggerUnit()) + " " + I2S(GetIssuedOrderId()) + " at " + ZFE_Name(GetOrderTargetUnit()))
endfunction

function ZFE_On takes player p, playerunitevent e returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, function ZFE_Order)
    set t = null
endfunction

function ZFE_State takes nothing returns string
    local string s = "s " + I2S(GetUnitCurrentOrder(zfe_a)) + " in"
    local integer i = 0
    loop
        exitwhen i == zfe_n
        if IsUnitInTransport(zfe_u[i], zfe_a) then
            set s = s + " u" + I2S(i)
        endif
        set i = i + 1
    endloop
    set s = s + " now"
    set i = 0
    loop
        exitwhen i == zfe_n
        set s = s + " " + I2S(GetUnitCurrentOrder(zfe_u[i]))
        set i = i + 1
    endloop
    return s
endfunction

function ZFE_Look takes nothing returns nothing
    local string s
    if zfe_quiet then
        return
    endif
    set s = ZFE_State()
    if s != zfe_last then
        set zfe_last = s
        call ZFE_Log(s)
    endif
endfunction

function ZFE_Place takes unit u returns string
    return I2S(R2I(GetUnitX(u) - zfe_x)) + "," + I2S(R2I(GetUnitY(u) - zfe_y))
endfunction

function ZFE_Wipe takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function ZFE_Tidy takes nothing returns nothing
    local group g = CreateGroup()
    loop
        exitwhen zfe_n == 0
        set zfe_n = zfe_n - 1
        call RemoveUnit(zfe_u[zfe_n])
    endloop
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function ZFE_Wipe)
    call DestroyGroup(g)
    set g = null
endfunction

function ZFE_Make takes integer id, real x, real y returns nothing
    set zfe_u[zfe_n] = CreateUnit(Player(0), id, zfe_x + x, zfe_y + y, 0.0)
    set zfe_n = zfe_n + 1
endfunction

function ZFE_Send takes integer i, string order returns nothing
    set zfe_said = zfe_said + " " + ZFE_B(IssueTargetOrder(zfe_u[i], order, zfe_a))
endfunction

// The units of a case. They stand for a second before the orders.
function ZFE_Scene takes nothing returns boolean
    local integer c = zfe_case
    local integer id = 'nzep'
    if c == 20 or c == 21 then
        set id = 'otrb'
    elseif c == 24 then
        set id = 'egol'
    endif
    set zfe_a = CreateUnit(Player(0), id, zfe_x, zfe_y, 0.0)
    if c == 1 or c == 2 then
        call ZFE_Make('hfoo', -1500.0, 0.0)
    elseif c == 3 then
        call ZFE_Make('hfoo', -300.0, 0.0)
        call ZFE_Make('hfoo', -700.0, 0.0)
    elseif c == 4 then
        call ZFE_Make('hfoo', -700.0, 0.0)
        call ZFE_Make('hfoo', -300.0, 0.0)
    elseif c == 5 then
        call ZFE_Make('hfoo', -500.0, 0.0)
        call ZFE_Make('hfoo', 500.0, 0.0)
    elseif c == 6 then
        call ZFE_Make('hfoo', 500.0, 0.0)
        call ZFE_Make('hfoo', -500.0, 0.0)
        call ZFE_Make('hfoo', 0.0, -600.0)
        call ZFE_Make('hfoo', 0.0, 400.0)
    elseif c == 18 then
        call ZFE_Make('hmtt', 0.0, 150.0)
        call ZFE_Make('hmtt', 0.0, -150.0)
        call ZFE_Make('hfoo', -500.0, 0.0)
        call IssueTargetOrder(zfe_a, "load", zfe_u[0])
        call IssueTargetOrder(zfe_u[1], "smart", zfe_a)
    elseif c == 20 or c == 21 then
        call ZFE_Make('opeo', -700.0, 0.0)
    elseif c == 24 then
        call SetResourceAmount(zfe_a, 5000)
        call ZFE_Make('ewsp', -700.0, 0.0)
    elseif c <= 23 then
        call ZFE_Make('hfoo', -700.0, 0.0)
    else
        return false
    endif
    if c == 11 then
        call IssuePointOrder(zfe_a, "move", zfe_x + 1500.0, zfe_y)
    elseif c == 12 then
        call IssuePointOrder(zfe_a, "patrol", zfe_x + 700.0, zfe_y)
    elseif c == 13 then
        call IssueImmediateOrder(zfe_a, "holdposition")
    elseif c == 19 then
        call SetUnitOwner(zfe_a, Player(1), true)
        call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_ALLIED_VISION)
        call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_ALLIED_VISION)
    endif
    return true
endfunction

// The orders of a case, at 0 s.
function ZFE_Orders takes nothing returns nothing
    local integer c = zfe_case
    if c == 2 or c == 20 or c == 24 then
        call ZFE_Send(0, "board")
    elseif c == 3 or c == 4 or c == 5 then
        call ZFE_Send(0, "smart")
        call ZFE_Send(1, "smart")
    elseif c == 6 then
        call ZFE_Send(0, "smart")
        call ZFE_Send(1, "smart")
        call ZFE_Send(2, "smart")
        call ZFE_Send(3, "smart")
    elseif c == 18 then
        call ZFE_Send(2, "smart")
    elseif c == 22 then
        call IssuePointOrder(zfe_u[0], "move", zfe_x + 700.0, zfe_y - 400.0)
        call ZFE_Send(0, "smart")
    else
        call ZFE_Send(0, "smart")
    endif
    if c == 14 then
        call PauseUnit(zfe_a, true)
    endif
endfunction

// What a case does 0.5 s after its orders.
function ZFE_Then takes nothing returns nothing
    local integer c = zfe_case
    if c == 7 then
        call IssuePointOrder(zfe_u[0], "move", zfe_x - 1200.0, zfe_y)
    elseif c == 8 then
        call IssueImmediateOrder(zfe_u[0], "stop")
    elseif c == 9 then
        call IssuePointOrder(zfe_a, "move", zfe_x + 600.0, zfe_y)
    elseif c == 10 then
        call IssueImmediateOrder(zfe_a, "stop")
    elseif c == 14 then
        call PauseUnit(zfe_a, false)
    elseif c == 15 then
        call KillUnit(zfe_u[0])
    elseif c == 16 then
        call SetUnitX(zfe_u[0], zfe_x - 1200.0)
    elseif c == 17 then
        call IssueImmediateOrder(zfe_u[0], "holdposition")
    elseif c == 23 then
        call PauseUnit(zfe_u[0], true)
    endif
endfunction

function ZFE_Tick takes nothing returns nothing
    set zfe_tick = zfe_tick + 1
    if zfe_tick == 2 then
        set zfe_said = "r"
        set zfe_last = ""
        call TimerStart(zfe_clock, 1000.0, false, null)
        set zfe_quiet = false
        call ZFE_Orders()
        call ZFE_Log(zfe_said)
        call ZFE_Look()
    elseif zfe_tick == 3 then
        call ZFE_Then()
    endif
    if zfe_tick >= 3 and zfe_tick <= 12 then
        call ZFE_Log("at " + ZFE_Place(zfe_a) + " " + ZFE_Place(zfe_u[0]))
    endif
    if zfe_tick == 13 then
        set zfe_quiet = true
        call ZFE_Tidy()
    endif
    if zfe_tick == 14 or zfe_case == 0 then
        set zfe_tick = 0
        set zfe_case = zfe_case + 1
        if not ZFE_Scene() then
            call PauseTimer(GetExpiredTimer())
            call ZFE_End()
        endif
    endif
endfunction

function ZFE_Run takes nothing returns nothing
    set zfe_clock = CreateTimer()
    call ZFE_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER)
    call ZFE_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER)
    call ZFE_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER)
    call ZFE_On(Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER)
    call TimerStart(CreateTimer(), 0.02, true, function ZFE_Look)
    call TimerStart(CreateTimer(), 0.5, true, function ZFE_Tick)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function ZFE_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function ZFE_Run)
endfunction

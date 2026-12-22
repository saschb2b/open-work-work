// PROBE (issue #3286): a holder paused or stopped while the units a script's "unload" named still wait to leave. The map's
// own units go first. Every line has t, the hundredths of a second since the case's orders, then
//   o, p, t: an order event without a target, at a point and at a target: the unit, the order's id, GetUnitCurrentOrder
//   s whenever it changes, looked at every 0.02 s: the holder's order, which of the two units are aboard, their orders
//   pause and go when the holder is paused and let go
// Cases: "zpause" pauses a Goblin Zeppelin right after the orders at both its Footmen, "zlate" 0.2 s after them, when the
// first is out; both are let go at 2.0 s. "bpause" is "zpause" with an Orc Burrow and two Peons, "bstop" gives the Burrow
// a "stop" right after the orders instead.
// Run: tools/oww.py parity hold-unload-pause --ensure --timeout 300
//
// globals
//     integer hup_case = -1
//     integer hup_step = 0
//     unit hup_a = null
//     unit array hup_u
//     real hup_x = 0.0
//     real hup_y = 0.0
//     timer hup_clock = null
//     timer hup_wait = null
//     timer hup_tick = null
//     timer hup_late = null
//     string hup_last = ""
//     boolean hup_quiet = true
// endglobals

function Hup_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(R2I(TimerGetElapsed(hup_clock) * 100.0 + 0.5)) + " " + s)
endfunction

function Hup_Name takes unit u returns string
    if u == hup_u[0] then
        return "u0"
    elseif u == hup_u[1] then
        return "u1"
    elseif u == hup_a then
        return "holder"
    endif
    return "other"
endfunction

function Hup_Order takes nothing returns nothing
    local string s = "o "
    if hup_quiet then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t "
    endif
    call Hup_Log(s + Hup_Name(GetTriggerUnit()) + " " + I2S(GetIssuedOrderId()) + " now " + I2S(GetUnitCurrentOrder(GetTriggerUnit())))
endfunction

function Hup_On takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Hup_In takes integer i returns string
    if IsUnitInTransport(hup_u[i], hup_a) then
        return " u" + I2S(i) + " in " + I2S(GetUnitCurrentOrder(hup_u[i]))
    endif
    return " u" + I2S(i) + " out " + I2S(GetUnitCurrentOrder(hup_u[i]))
endfunction

function Hup_Look takes nothing returns nothing
    local string s = "s now " + I2S(GetUnitCurrentOrder(hup_a)) + Hup_In(0) + Hup_In(1)
    if not hup_quiet and s != hup_last then
        set hup_last = s
        call Hup_Log(s)
    endif
endfunction

function Hup_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// A unit aboard is in no rect.
function Hup_Clear takes nothing returns nothing
    local group g = CreateGroup()
    call RemoveUnit(hup_u[0])
    call RemoveUnit(hup_u[1])
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Hup_RemoveOne)
    call DestroyGroup(g)
    set g = null
endfunction

function Hup_Title takes integer i returns string
    return SubString("zpause  zlate   bstop   bpause  ", i * 8, i * 8 + 8)
endfunction

function Hup_Make takes integer id, real x, real y returns unit
    return CreateUnit(Player(0), id, hup_x + x, hup_y + y, 0.0)
endfunction

function Hup_Scene takes integer i returns real
    if i > 1 then
        set hup_a = Hup_Make('otrb', 0.0, 0.0)
        set hup_u[0] = Hup_Make('opeo', 220.0, 0.0)
        set hup_u[1] = Hup_Make('opeo', 0.0, 220.0)
        call IssueTargetOrder(hup_u[0], "smart", hup_a)
        call IssueTargetOrder(hup_u[1], "smart", hup_a)
        return 3.0
    endif
    set hup_a = Hup_Make('nzep', 0.0, 0.0)
    set hup_u[0] = Hup_Make('hfoo', 100.0, 0.0)
    set hup_u[1] = Hup_Make('hfoo', 0.0, 100.0)
    call IssueTargetOrder(hup_a, "load", hup_u[0])
    return 1.0
endfunction

function Hup_Go takes nothing returns nothing
    call Hup_Log("go")
    call PauseUnit(hup_a, false)
endfunction

function Hup_Pause takes nothing returns nothing
    call Hup_Log("pause")
    call PauseUnit(hup_a, true)
    call TimerStart(hup_late, 2.0 - TimerGetElapsed(hup_clock), false, function Hup_Go)
endfunction

function Hup_Both takes nothing returns nothing
    set hup_last = "s now " + I2S(GetUnitCurrentOrder(hup_a)) + Hup_In(0) + Hup_In(1)
    call TimerStart(hup_clock, 1000.0, false, null)
    call Hup_Log("before " + hup_last)
    set hup_quiet = false
    call IssueTargetOrder(hup_a, "unload", hup_u[0])
    call IssueTargetOrder(hup_a, "unload", hup_u[1])
    if hup_case == 1 then
        call TimerStart(hup_late, 0.2, false, function Hup_Pause)
    elseif hup_case == 2 then
        call IssueImmediateOrder(hup_a, "stop")
    else
        call Hup_Pause()
    endif
endfunction

function Hup_Next takes nothing returns nothing
    local real wait = 0.0
    if hup_case >= 0 and hup_step == 0 then
        set hup_step = 1
        set wait = 1.0
        if hup_case < 2 then
            call IssueTargetOrder(hup_a, "load", hup_u[1])
            set wait = 1.5
        endif
    elseif hup_case >= 0 and hup_step == 1 then
        set hup_step = 2
        call Hup_Both()
        set wait = 5.0
    endif
    if wait == 0.0 then
        set hup_quiet = true
        call Hup_Clear()
        set hup_case = hup_case + 1
        set hup_step = 0
        if hup_case > 3 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("holdunloadpause.txt")
            return
        endif
        call Preload("PROBE case " + I2S(hup_case) + " " + Hup_Title(hup_case))
        set wait = Hup_Scene(hup_case)
    endif
    call TimerStart(hup_wait, wait, false, function Hup_Next)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set hup_clock = CreateTimer()
    set hup_wait = CreateTimer()
    set hup_tick = CreateTimer()
    set hup_late = CreateTimer()
    set hup_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set hup_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call Hup_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, function Hup_Order)
    call Hup_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Hup_Order)
    call Hup_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Hup_Order)
    call TimerStart(hup_tick, 0.02, true, function Hup_Look)
    call Hup_Next()
endfunction

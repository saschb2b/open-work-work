// PROBE (issue #3298): the seats a large unit takes in a hold (UnitData's cargoSize). A Goblin Zeppelin has eight; a Siege
// Engine takes 4, a Mortar Team 2, a Footman 1. The map's own units go first. Every line has t, the hundredths of a
// second since the case's order, then
//   order and what the order call returned
//   o, p, t: an order event without a target, at a point and at a target: the unit, the order's id, the unit it names
//   s whenever it changes, looked at every 0.02 s: the holder's order, the units aboard, the order of the one that asks
//   at the end: how far that one stands from the holder
// Cases, "aboard" first and then who asks:
//   full     two Siege Engines; the Zeppelin's "load" at a Footman
//   fullsm   the same; the Footman's "smart" at the Zeppelin
//   five     a Siege Engine and a Footman; "load" at a second Siege Engine
//   fivesm   the same; that Siege Engine's "smart"
//   seven    a Siege Engine, a Mortar Team and a Footman; "load" at a second Mortar Team
//   sevenft  the same; "load" at a second Footman, the last seat
//   race     a Siege Engine; a second one, 800 away, walks aboard by "smart" while a Footman takes a seat
//   raceld   the same, the Zeppelin flying to it by "load"
// Run: tools/oww.py parity hold-seats --ensure --timeout 300
//
// globals
//     integer hse_case = -1
//     integer hse_step = 0
//     unit hse_a = null
//     unit array hse_u
//     integer hse_n = 0
//     real hse_x = 0.0
//     real hse_y = 0.0
//     timer hse_clock = null
//     timer hse_wait = null
//     timer hse_tick = null
//     string hse_last = ""
//     boolean hse_quiet = true
// endglobals

function Hse_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(R2I(TimerGetElapsed(hse_clock) * 100.0 + 0.5)) + " " + s)
endfunction

function Hse_Name takes unit u returns string
    local integer i = 0
    if u == null then
        return "none"
    elseif u == hse_a then
        return "holder"
    endif
    loop
        exitwhen i == hse_n
        if u == hse_u[i] then
            return "u" + I2S(i)
        endif
        set i = i + 1
    endloop
    return "other"
endfunction

function Hse_Order takes nothing returns nothing
    local string s = "o "
    if hse_quiet then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t "
    endif
    call Hse_Log(s + Hse_Name(GetTriggerUnit()) + " " + I2S(GetIssuedOrderId()) + " at " + Hse_Name(GetOrderTargetUnit()))
endfunction

function Hse_On takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

// The last unit made is the one that asks.
function Hse_State takes nothing returns string
    local string s = "s now " + I2S(GetUnitCurrentOrder(hse_a)) + " in"
    local integer i = 0
    loop
        exitwhen i == hse_n
        if IsUnitInTransport(hse_u[i], hse_a) then
            set s = s + " u" + I2S(i)
        endif
        set i = i + 1
    endloop
    return s + " asks " + I2S(GetUnitCurrentOrder(hse_u[hse_n - 1]))
endfunction

function Hse_Look takes nothing returns nothing
    local string s
    if hse_quiet then
        return
    endif
    set s = Hse_State()
    if s != hse_last then
        set hse_last = s
        call Hse_Log(s)
    endif
endfunction

function Hse_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// A unit aboard is in no rect.
function Hse_Clear takes nothing returns nothing
    local group g = CreateGroup()
    loop
        exitwhen hse_n == 0
        set hse_n = hse_n - 1
        call RemoveUnit(hse_u[hse_n])
    endloop
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Hse_RemoveOne)
    call DestroyGroup(g)
    set g = null
endfunction

function Hse_Title takes integer i returns string
    return SubString("full    fullsm  five    fivesm  seven   sevenft race    raceld  ", i * 8, i * 8 + 8)
endfunction

function Hse_Make takes integer id, real x, real y returns nothing
    set hse_u[hse_n] = CreateUnit(Player(0), id, hse_x + x, hse_y + y, 0.0)
    set hse_n = hse_n + 1
endfunction

function Hse_Scene takes integer i returns nothing
    set hse_a = CreateUnit(Player(0), 'nzep', hse_x, hse_y, 0.0)
    call Hse_Make('hmtt', 0.0, 150.0)
    if i <= 1 then
        call Hse_Make('hmtt', 0.0, -150.0)
    elseif i <= 3 then
        call Hse_Make('hfoo', 0.0, -120.0)
    elseif i <= 5 then
        call Hse_Make('hmtm', 0.0, -120.0)
        call Hse_Make('hfoo', -130.0, 0.0)
    endif
endfunction

function Hse_Asks takes integer i returns nothing
    if i <= 1 then
        call Hse_Make('hfoo', 300.0, 0.0)
    elseif i <= 3 then
        call Hse_Make('hmtt', 300.0, 0.0)
    elseif i == 4 then
        call Hse_Make('hmtm', 300.0, 0.0)
    elseif i == 5 then
        call Hse_Make('hfoo', 300.0, 0.0)
    else
        call Hse_Make('hfoo', 0.0, -200.0)
        call Hse_Make('hmtt', 800.0, 0.0)
    endif
endfunction

function Hse_Said takes boolean b returns nothing
    if b then
        call Hse_Log("order true")
    else
        call Hse_Log("order false")
    endif
endfunction

function Hse_Ask takes integer i returns nothing
    call TimerStart(hse_clock, 1000.0, false, null)
    set hse_last = Hse_State()
    call Hse_Log("before " + hse_last)
    set hse_quiet = false
    if i == 1 or i == 3 or i == 6 then
        call Hse_Said(IssueTargetOrder(hse_u[hse_n - 1], "smart", hse_a))
    else
        call Hse_Said(IssueTargetOrder(hse_a, "load", hse_u[hse_n - 1]))
    endif
    if i >= 6 then
        call Hse_Said(IssueTargetOrder(hse_u[hse_n - 2], "smart", hse_a))
    endif
endfunction

function Hse_End takes nothing returns nothing
    local real dx = GetUnitX(hse_u[hse_n - 1]) - GetUnitX(hse_a)
    local real dy = GetUnitY(hse_u[hse_n - 1]) - GetUnitY(hse_a)
    call Hse_Log("at " + I2S(R2I(SquareRoot(dx * dx + dy * dy) + 0.5)))
endfunction

// Steps: the holder and those that go aboard, one "load" 1.5 s after the other, then the unit that asks.
function Hse_Next takes nothing returns nothing
    local real wait = 1.5
    if hse_case >= 0 and hse_step < hse_n and hse_quiet then
        call IssueTargetOrder(hse_a, "load", hse_u[hse_step])
        set hse_step = hse_step + 1
    elseif hse_case >= 0 and hse_quiet then
        call Hse_Asks(hse_case)
        call Hse_Ask(hse_case)
        set wait = 7.0
    else
        if hse_case >= 0 then
            call Hse_End()
        endif
        set hse_quiet = true
        call Hse_Clear()
        set hse_case = hse_case + 1
        set hse_step = 0
        if hse_case > 7 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("holdseats.txt")
            return
        endif
        call Preload("PROBE case " + I2S(hse_case) + " " + Hse_Title(hse_case))
        call Hse_Scene(hse_case)
        set wait = 0.5
    endif
    call TimerStart(hse_wait, wait, false, function Hse_Next)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set hse_clock = CreateTimer()
    set hse_wait = CreateTimer()
    set hse_tick = CreateTimer()
    set hse_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set hse_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call Hse_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, function Hse_Order)
    call Hse_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Hse_Order)
    call Hse_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Hse_Order)
    call TimerStart(hse_tick, 0.02, true, function Hse_Look)
    call Hse_Next()
endfunction

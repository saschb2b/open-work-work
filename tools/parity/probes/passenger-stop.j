// PROBE (issue #3073): what a passenger hears when the unit that holds it goes. The map's own units go first. Each case
// fills a holder, then kills or removes it, or leaves the Gold Mine one load. Logged with the seconds since that moment:
//   order   an order event of Player 1 or Neutral Hostile: the unit, the order, and whether it is hidden (-) or in the hold
//   back    when the native returns, then "end" three seconds later, nine for that mine, with the passenger's order
// Run: tools/oww.py parity passenger-stop --ensure --timeout 160
//
// globals
//     integer pst_case = -1
//     timer pst_clock = null
//     timer pst_step = null
//     group pst_units = null
//     unit pst_a = null
//     unit pst_b = null
//     unit pst_c = null
//     boolean pst_log = false
//     real pst_x = 0.0
//     real pst_y = 0.0
// endglobals

function Pst_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(pst_clock), 1, 1) + " " + s)
endfunction

function Pst_Name takes unit u returns string
    local string s
    if u == null then
        return "?"
    endif
    set s = UnitId2String(GetUnitTypeId(u))
    if GetUnitState(u, UNIT_STATE_LIFE) <= 0.0 then
        set s = s + "+"
    endif
    if IsUnitHidden(u) then
        set s = s + "-"
    endif
    if IsUnitLoaded(u) then
        set s = s + " in"
    endif
    return s
endfunction

function Pst_Order takes nothing returns nothing
    if pst_log then
        call Pst_Log("order " + Pst_Name(GetTriggerUnit()) + " " + OrderId2String(GetIssuedOrderId()))
    endif
endfunction

function Pst_On takes player p returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function Pst_Order)
    set t = null
endfunction

function Pst_Make takes player p, integer id, real x, real y returns unit
    local unit u = CreateUnit(p, id, pst_x + x, pst_y + y, 270.0)
    call GroupAddUnit(pst_units, u)
    return u
endfunction

function Pst_Title takes integer i returns string
    if i < 4 then
        return SubString("zepkill   zepremove burrkill  burrremov ", i * 10, i * 10 + 10)
    endif
    return SubString("minekill  mineempty kodokill  kodoremov ", (i - 4) * 10, (i - 4) * 10 + 10)
endfunction

function Pst_Scene takes integer i returns nothing
    set pst_c = null
    if i < 2 then
        set pst_a = Pst_Make(Player(0), 'nzep', 0.0, 0.0)
        set pst_b = Pst_Make(Player(0), 'ogru', 100.0, 0.0)
        call IssueTargetOrder(pst_a, "load", pst_b)
    elseif i < 4 then
        set pst_a = Pst_Make(Player(0), 'otrb', 0.0, 0.0)
        set pst_b = Pst_Make(Player(0), 'opeo', 200.0, 0.0)
        call IssueTargetOrder(pst_b, "smart", pst_a)
    elseif i < 6 then
        set pst_c = Pst_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', 0.0, 0.0)
        call SetResourceAmount(pst_c, 5000)
        set pst_a = Pst_Make(Player(0), 'etol', 0.0, 640.0)
        set pst_b = Pst_Make(Player(0), 'ewsp', 400.0, 0.0)
        call IssueTargetOrder(pst_a, "entangleinstant", pst_c)
    else
        set pst_a = Pst_Make(Player(0), 'okod', 0.0, 0.0)
        set pst_b = Pst_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ogru', 200.0, 0.0)
        call IssueTargetOrder(pst_a, "devour", pst_b)
    endif
endfunction

function Pst_FindMine takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) == 'egol' then
        set pst_a = GetEnumUnit()
        call GroupAddUnit(pst_units, pst_a)
    endif
endfunction

// Cases 4 and 5 send the Wisp in once the mine is entangled.
function Pst_Enter takes nothing returns nothing
    local group g = CreateGroup()
    if pst_case == 4 or pst_case == 5 then
        call GroupEnumUnitsInRange(g, pst_x, pst_y, 1000.0, null)
        call ForGroup(g, function Pst_FindMine)
        call IssueTargetOrder(pst_b, "harvest", pst_a)
    endif
    call DestroyGroup(g)
    set g = null
endfunction

function Pst_Begin takes nothing returns nothing
    call TimerStart(pst_clock, 1000.0, false, null)
    call Preload("PROBE case " + I2S(pst_case) + " " + Pst_Title(pst_case) + Pst_Name(pst_a) + " holds " + Pst_Name(pst_b))
    set pst_log = true
    if pst_case == 5 then
        call SetResourceAmount(pst_c, 10)
    elseif pst_case == 1 or pst_case == 3 or pst_case == 7 then
        call RemoveUnit(pst_a)
    else
        call KillUnit(pst_a)
    endif
    call Pst_Log("back " + Pst_Name(pst_b))
    if pst_case == 5 then
        call TimerStart(pst_step, 9.0, false, null)
    else
        call TimerStart(pst_step, 3.0, false, null)
    endif
endfunction

function Pst_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Pst_Next takes nothing returns nothing
    if pst_case >= 0 then
        call Pst_Log("end " + Pst_Name(pst_b) + " order=" + OrderId2String(GetUnitCurrentOrder(pst_b)))
        set pst_log = false
        call ForGroup(pst_units, function Pst_RemoveOne)
        call GroupClear(pst_units)
        call GroupEnumUnitsInRange(pst_units, pst_x, pst_y, 1500.0, null)
        call ForGroup(pst_units, function Pst_RemoveOne)
        call GroupClear(pst_units)
    endif
    set pst_case = pst_case + 1
    if pst_case > 7 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("passengerstop.txt")
        return
    endif
    call Pst_Scene(pst_case)
    if pst_case == 4 or pst_case == 5 then
        call TimerStart(CreateTimer(), 4.0, false, function Pst_Enter)
        call TimerStart(CreateTimer(), 9.0, false, function Pst_Begin)
    else
        call TimerStart(CreateTimer(), 4.0, false, function Pst_Begin)
    endif
endfunction

function Pst_RemoveAll takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Pst_RemoveOne)
    call DestroyGroup(g)
    set g = null
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set pst_clock = CreateTimer()
    set pst_step = CreateTimer()
    set pst_units = CreateGroup()
    set pst_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set pst_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call Pst_RemoveAll()
    call Pst_On(Player(0))
    call Pst_On(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call TriggerRegisterTimerExpireEvent(t, pst_step)
    call TriggerAddAction(t, function Pst_Next)
    call Pst_Next()
    set t = null
endfunction

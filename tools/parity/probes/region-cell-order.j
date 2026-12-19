//===========================================================================
// PROBE (#3071): which of several regions comes first for one unit in 1.29.2 when their areas were added in pieces.
// Every case makes regions A, B and C, each with an enter filter (f), an enter action (e) and a leave action (l), in the
// order A, B, C, and then puts a Footman into the west half, into the east half and out again with SetUnitPosition.
//   base     A, B, C get the whole rect in that order
//   halves   A the east half, B the whole, A the west half
//   again    A, B, C, then the same rect once more for A
//   clear    A, B, C, then A is cleared there and gets it again
//   cell     A, B, C, then A gets the one cell of each place with RegionAddCell
//   clearall A, B, C, then B is cleared in the west half alone
//   three    two Footmen and a Peasant are put in by one script, then two walk over the west edge side by side and back
// Run: tools/oww.py parity region-cell-order --ensure --timeout 90
//
// globals
//     integer rco_case = 0
//     integer rco_step = 0
//     region array rco_region
//     trigger array rco_trigger
//     integer rco_triggers = 0
//     unit rco_a = null
//     unit rco_b = null
//     unit rco_c = null
//     timer rco_wait = null
//     rect rco_west = null
//     rect rco_east = null
//     rect rco_all = null
// endglobals
//===========================================================================
function Rco_Log takes string s, unit u returns nothing
    call Preload("PROBE " + s + " " + UnitId2String(GetUnitTypeId(u)))
endfunction

function Rco_FA takes nothing returns boolean
    call Rco_Log("f A", GetFilterUnit())
    return true
endfunction

function Rco_FB takes nothing returns boolean
    call Rco_Log("f B", GetFilterUnit())
    return true
endfunction

function Rco_FC takes nothing returns boolean
    call Rco_Log("f C", GetFilterUnit())
    return true
endfunction

function Rco_EA takes nothing returns nothing
    call Rco_Log("e A", GetTriggerUnit())
endfunction

function Rco_EB takes nothing returns nothing
    call Rco_Log("e B", GetTriggerUnit())
endfunction

function Rco_EC takes nothing returns nothing
    call Rco_Log("e C", GetTriggerUnit())
endfunction

function Rco_LA takes nothing returns nothing
    call Rco_Log("l A", GetTriggerUnit())
endfunction

function Rco_LB takes nothing returns nothing
    call Rco_Log("l B", GetTriggerUnit())
endfunction

function Rco_LC takes nothing returns nothing
    call Rco_Log("l C", GetTriggerUnit())
endfunction

function Rco_Trigger takes code action returns trigger
    set rco_trigger[rco_triggers] = CreateTrigger()
    call TriggerAddAction(rco_trigger[rco_triggers], action)
    set rco_triggers = rco_triggers + 1
    return rco_trigger[rco_triggers - 1]
endfunction

function Rco_On takes integer i, code filter, code enter, code leave returns nothing
    set rco_region[i] = CreateRegion()
    call TriggerRegisterEnterRegion(Rco_Trigger(enter), rco_region[i], Filter(filter))
    call TriggerRegisterLeaveRegion(Rco_Trigger(leave), rco_region[i], null)
endfunction

function Rco_Title takes integer i returns string
    return SubString("base    halves  again   clear   cell    clearallthree   ", i * 8, i * 8 + 8)
endfunction

function Rco_Areas takes integer i returns nothing
    if i == 1 then
        call RegionAddRect(rco_region[0], rco_east)
        call RegionAddRect(rco_region[1], rco_all)
        call RegionAddRect(rco_region[0], rco_west)
        return
    endif
    call RegionAddRect(rco_region[0], rco_all)
    call RegionAddRect(rco_region[1], rco_all)
    call RegionAddRect(rco_region[2], rco_all)
    if i == 2 then
        call RegionAddRect(rco_region[0], rco_all)
    elseif i == 3 then
        call RegionClearRect(rco_region[0], rco_all)
        call RegionAddRect(rco_region[0], rco_all)
    elseif i == 4 then
        call RegionAddCell(rco_region[0], -240.0, 16.0)
        call RegionAddCell(rco_region[0], 272.0, 16.0)
    elseif i == 5 then
        call RegionClearRect(rco_region[1], rco_west)
    endif
endfunction

function Rco_Put takes string s, real x returns nothing
    call Preload("PROBE put " + s)
    call SetUnitPosition(rco_a, x, 16.0)
    call Preload("PROBE back")
endfunction

// One step of a case; false when it is over.
function Rco_Do takes integer i, integer n returns boolean
    if i == 6 then
        if n == 0 then
            call Preload("PROBE make")
            set rco_a = CreateUnit(Player(0), 'hfoo', -240.0, 16.0, 0.0)
            set rco_b = CreateUnit(Player(0), 'hpea', -240.0, -240.0, 0.0)
            set rco_c = CreateUnit(Player(0), 'hkni', -240.0, 240.0, 0.0)
            call Preload("PROBE made")
            return true
        elseif n == 1 then
            call RemoveUnit(rco_b)
            call SetUnitPosition(rco_a, -800.0, -100.0)
            call SetUnitPosition(rco_c, -800.0, 100.0)
            call SetUnitMoveSpeed(rco_c, GetUnitMoveSpeed(rco_a))
            call SetUnitFacing(rco_a, 0.0)
            call SetUnitFacing(rco_c, 0.0)
            return true
        elseif n == 2 then
            call Preload("PROBE walk in")
            call IssuePointOrder(rco_a, "move", -300.0, -100.0)
            call IssuePointOrder(rco_c, "move", -300.0, 100.0)
            return true
        elseif n == 6 then
            call Preload("PROBE walk out")
            call IssuePointOrder(rco_a, "move", -900.0, -100.0)
            call IssuePointOrder(rco_c, "move", -900.0, 100.0)
            return true
        endif
        return n < 10
    endif
    if n == 0 then
        set rco_a = CreateUnit(Player(0), 'hfoo', -1500.0, 16.0, 0.0)
        return true
    elseif n == 1 then
        call Rco_Put("west", -240.0)
        return true
    elseif n == 2 then
        call Rco_Put("out", -1500.0)
        return true
    elseif n == 3 then
        call Rco_Put("east", 272.0)
        return true
    elseif n == 4 then
        call Rco_Put("out", 1500.0)
        return true
    endif
    return false
endfunction

function Rco_Next takes nothing returns nothing
    if rco_step == 0 then
        if rco_case > 6 then
            call PauseTimer(rco_wait)
            call Preload("PROBE done S end")
            call PreloadGenEnd("regioncellorder.txt")
            return
        endif
        call Preload("PROBE case " + I2S(rco_case) + " " + Rco_Title(rco_case))
        call Rco_On(0, function Rco_FA, function Rco_EA, function Rco_LA)
        call Rco_On(1, function Rco_FB, function Rco_EB, function Rco_LB)
        call Rco_On(2, function Rco_FC, function Rco_EC, function Rco_LC)
        call Rco_Areas(rco_case)
    endif
    if Rco_Do(rco_case, rco_step) then
        set rco_step = rco_step + 1
        return
    endif
    loop
        exitwhen rco_triggers == 0
        set rco_triggers = rco_triggers - 1
        call DestroyTrigger(rco_trigger[rco_triggers])
    endloop
    call RemoveRegion(rco_region[0])
    call RemoveRegion(rco_region[1])
    call RemoveRegion(rco_region[2])
    call RemoveUnit(rco_a)
    call RemoveUnit(rco_c)
    set rco_case = rco_case + 1
    set rco_step = 0
endfunction

function Rco_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Rco_RemoveOne)
    call DestroyGroup(g)
    set rco_west = Rect(-512.0, -512.0, 0.0, 512.0)
    set rco_east = Rect(0.0, -512.0, 512.0, 512.0)
    set rco_all = Rect(-512.0, -512.0, 512.0, 512.0)
    set rco_wait = CreateTimer()
    call TimerStart(rco_wait, 0.5, true, function Rco_Next)
    set g = null
endfunction

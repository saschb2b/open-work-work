//===========================================================================
// PROBE (#3071): in which order 1.29.2 runs the region triggers of one moment. Regions A (west half) and B (east half) lie
// side by side, C covers both and was added last. Each has an enter filter (f), an enter action (e), a leave filter (g)
// and a leave action (l), registered A, B, C, the leave trigger first. Units are named by their number. t is the time in
// hundredths of a second since the case began.
//   swap      unit 1 is put from A into B and back into A, inside C all the time
//   walkswap  it walks from A into B
//   mixed     one script makes unit 1 in A and unit 2 in B; the next makes 1 in B and 2 in A
//   movers    one script puts unit 1 in, unit 2 out, unit 3 in
//   walkers   four Footmen walk in side by side, then out, then in again
//   order     a script puts unit 1 in, orders it (o is the order trigger), puts unit 2 in and kills it (d)
//   shuffled  as walkers, but ordered in as 3, 1, 4, 2 and out as 2, 4, 1, 3
// Run: tools/oww.py parity region-moment-order --ensure --timeout 120
//
// globals
//     integer rmo_case = -1
//     integer rmo_step = 0
//     region array rmo_region
//     unit array rmo_unit
//     timer rmo_clock = null
//     timer rmo_wait = null
// endglobals
//===========================================================================
function Rmo_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(R2I(TimerGetElapsed(rmo_clock) * 100.0 + 0.5)) + " " + s)
endfunction

function Rmo_Name takes unit u returns string
    return I2S(GetUnitUserData(u))
endfunction

function Rmo_FA takes nothing returns boolean
    call Rmo_Log("f A " + Rmo_Name(GetFilterUnit()))
    return true
endfunction

function Rmo_FB takes nothing returns boolean
    call Rmo_Log("f B " + Rmo_Name(GetFilterUnit()))
    return true
endfunction

function Rmo_FC takes nothing returns boolean
    call Rmo_Log("f C " + Rmo_Name(GetFilterUnit()))
    return true
endfunction

function Rmo_GA takes nothing returns boolean
    call Rmo_Log("g A " + Rmo_Name(GetFilterUnit()))
    return true
endfunction

function Rmo_GB takes nothing returns boolean
    call Rmo_Log("g B " + Rmo_Name(GetFilterUnit()))
    return true
endfunction

function Rmo_GC takes nothing returns boolean
    call Rmo_Log("g C " + Rmo_Name(GetFilterUnit()))
    return true
endfunction

function Rmo_EA takes nothing returns nothing
    call Rmo_Log("e A " + Rmo_Name(GetTriggerUnit()))
endfunction

function Rmo_EB takes nothing returns nothing
    call Rmo_Log("e B " + Rmo_Name(GetTriggerUnit()))
endfunction

function Rmo_EC takes nothing returns nothing
    call Rmo_Log("e C " + Rmo_Name(GetTriggerUnit()))
endfunction

function Rmo_LA takes nothing returns nothing
    call Rmo_Log("l A " + Rmo_Name(GetTriggerUnit()))
endfunction

function Rmo_LB takes nothing returns nothing
    call Rmo_Log("l B " + Rmo_Name(GetTriggerUnit()))
endfunction

function Rmo_LC takes nothing returns nothing
    call Rmo_Log("l C " + Rmo_Name(GetTriggerUnit()))
endfunction

function Rmo_Order takes nothing returns nothing
    if rmo_case == 5 then
        call Rmo_Log("o " + Rmo_Name(GetTriggerUnit()))
    endif
endfunction

function Rmo_Death takes nothing returns nothing
    call Rmo_Log("d " + Rmo_Name(GetTriggerUnit()))
endfunction

function Rmo_On takes integer i, code filter, code enter, code unfilter, code leave returns nothing
    local trigger t = CreateTrigger()
    set rmo_region[i] = CreateRegion()
    call TriggerRegisterLeaveRegion(t, rmo_region[i], Filter(unfilter))
    call TriggerAddAction(t, leave)
    set t = CreateTrigger()
    call TriggerRegisterEnterRegion(t, rmo_region[i], Filter(filter))
    call TriggerAddAction(t, enter)
    set t = null
endfunction

// Made far away with its number, so that the enter filters know it; made at the spot it has none yet (0).
function Rmo_Make takes integer i, real x, real y returns nothing
    set rmo_unit[i] = CreateUnit(Player(0), 'hfoo', x, y, 0.0)
    call SetUnitUserData(rmo_unit[i], i)
endfunction

function Rmo_Put takes integer i, real x returns nothing
    call SetUnitPosition(rmo_unit[i], x, GetUnitY(rmo_unit[i]))
endfunction

function Rmo_Walk takes integer i, real x returns nothing
    call IssuePointOrder(rmo_unit[i], "move", x, GetUnitY(rmo_unit[i]))
endfunction

function Rmo_Title takes integer i returns string
    return SubString("swap    walkswapmixed   movers  walkers order   shuffled", i * 8, i * 8 + 8)
endfunction

// One step of a case; the seconds until the next, 0 when the case is over.
function Rmo_Do takes integer i, integer n returns real
    local integer k
    if n == 0 then
        if i == 2 then
            call Rmo_Log("make 1 west 2 east")
            call Rmo_Make(1, -240.0, 0.0)
            call Rmo_Make(2, 240.0, 0.0)
            call Rmo_Log("back")
            return 0.5
        endif
        set k = 1
        loop
            exitwhen k > 4
            call Rmo_Make(k, -900.0, -320.0 + 128.0 * k)
            set k = k + 1
        endloop
        return 0.5
    endif
    if i == 0 then
        if n == 1 then
            call Rmo_Put(1, -240.0)
            return 0.5
        elseif n == 2 then
            call Rmo_Log("to B")
            call Rmo_Put(1, 240.0)
            call Rmo_Log("back")
            return 0.5
        elseif n == 3 then
            call Rmo_Log("to A")
            call Rmo_Put(1, -240.0)
            call Rmo_Log("back")
            return 0.5
        endif
    elseif i == 1 then
        if n == 1 then
            call Rmo_Put(1, -240.0)
            return 0.5
        elseif n == 2 then
            call Rmo_Log("walk")
            call Rmo_Walk(1, 240.0)
            return 3.0
        endif
    elseif i == 2 then
        if n == 1 then
            call RemoveUnit(rmo_unit[1])
            call RemoveUnit(rmo_unit[2])
            return 0.5
        elseif n == 2 then
            call Rmo_Log("make 1 east 2 west")
            call Rmo_Make(1, 240.0, 0.0)
            call Rmo_Make(2, -240.0, 0.0)
            call Rmo_Log("back")
            return 0.5
        endif
    elseif i == 3 then
        if n == 1 then
            call Rmo_Put(2, -240.0)
            return 0.5
        elseif n == 2 then
            call Rmo_Log("1 in 2 out 3 in")
            call Rmo_Put(1, -240.0)
            call Rmo_Put(2, -900.0)
            call Rmo_Put(3, -240.0)
            call Rmo_Log("back")
            return 0.5
        endif
    elseif i == 4 then
        if n <= 4 then
            set k = 1
            loop
                exitwhen k > 4
                if n == 1 then
                    call SetUnitPosition(rmo_unit[k], -700.0, -320.0 + 128.0 * k)
                    call SetUnitFacing(rmo_unit[k], 0.0)
                elseif n == 3 then
                    call Rmo_Walk(k, -700.0)
                else
                    call Rmo_Walk(k, -300.0)
                endif
                set k = k + 1
            endloop
            call Rmo_Log("walk")
            return 3.0
        endif
    elseif i == 5 then
        if n == 1 then
            call Rmo_Log("put 1, order 1, put 2, kill 2")
            call Rmo_Put(1, -240.0)
            call IssueImmediateOrder(rmo_unit[1], "holdposition")
            call Rmo_Put(2, -240.0)
            call KillUnit(rmo_unit[2])
            call Rmo_Log("back")
            return 0.5
        endif
    elseif i == 6 then
        if n == 1 then
            set k = 1
            loop
                exitwhen k > 4
                call SetUnitPosition(rmo_unit[k], -700.0, -320.0 + 128.0 * k)
                call SetUnitFacing(rmo_unit[k], 0.0)
                set k = k + 1
            endloop
            return 1.0
        elseif n == 2 then
            call Rmo_Log("walk")
            call Rmo_Walk(3, -300.0)
            call Rmo_Walk(1, -300.0)
            call Rmo_Walk(4, -300.0)
            call Rmo_Walk(2, -300.0)
            return 3.0
        elseif n == 3 then
            call Rmo_Log("walk")
            call Rmo_Walk(2, -700.0)
            call Rmo_Walk(4, -700.0)
            call Rmo_Walk(1, -700.0)
            call Rmo_Walk(3, -700.0)
            return 3.0
        endif
    endif
    return 0.0
endfunction

function Rmo_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Rmo_Next takes nothing returns nothing
    local real wait = 0.0
    local group g
    if rmo_case >= 0 then
        set wait = Rmo_Do(rmo_case, rmo_step)
        set rmo_step = rmo_step + 1
    endif
    if wait == 0.0 then
        set rmo_case = rmo_case + 1
        set rmo_step = 0
        if rmo_case > 6 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("regionmomentorder.txt")
            return
        endif
        call Preload("PROBE case " + I2S(rmo_case) + " " + Rmo_Title(rmo_case))
        call TimerStart(rmo_clock, 1000.0, false, null)
        set g = CreateGroup()
        call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
        call ForGroup(g, function Rmo_RemoveOne)
        call DestroyGroup(g)
        set g = null
        set wait = 0.5
    endif
    call TimerStart(rmo_wait, wait, false, function Rmo_Next)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set rmo_clock = CreateTimer()
    set rmo_wait = CreateTimer()
    call Rmo_On(0, function Rmo_FA, function Rmo_EA, function Rmo_GA, function Rmo_LA)
    call Rmo_On(1, function Rmo_FB, function Rmo_EB, function Rmo_GB, function Rmo_LB)
    call Rmo_On(2, function Rmo_FC, function Rmo_EC, function Rmo_GC, function Rmo_LC)
    call RegionAddRect(rmo_region[0], Rect(-512.0, -512.0, -32.0, 512.0))
    call RegionAddRect(rmo_region[1], Rect(0.0, -512.0, 512.0, 512.0))
    call RegionAddRect(rmo_region[2], Rect(-512.0, -512.0, 512.0, 512.0))
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function Rmo_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function Rmo_Death)
    call Rmo_Next()
    set t = null
endfunction

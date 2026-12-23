// PROBE (#3338): when a Haunted Gold Mine that runs out dies, with one and with five Acolytes, and what is left. 25 gold are
// left when the Acolytes are at work. Rows: the case, then for each second a word when it changed: second, id, gold, "h"
// hidden, "x" dead, "a" with the number of Acolytes that still have an order.
// Run: tools/oww.py parity mine-last-gold --stock "$PWD/build/flat.w3x" --ensure --timeout 200
//
// globals
//     unit array mlg_own
//     string array mlg_name
//     string array mlg_log
//     string array mlg_old
//     group array mlg_crew
//     real array mlg_cx
//     real array mlg_cy
//     integer mlg_n = 0
//     integer mlg_at = 0
//     integer mlg_tick = 0
//     integer mlg_busy = 0
//     string mlg_now = ""
// endglobals

function MLG_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function MLG_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function MLG_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("mine-last-gold.txt")
endfunction

function MLG_Case takes string name, real x, real y, integer crew returns nothing
    local integer k = 0
    local unit u
    set mlg_n = mlg_n + 1
    set mlg_name[mlg_n] = name
    set mlg_log[mlg_n] = ""
    set mlg_old[mlg_n] = ""
    set mlg_own[mlg_n] = CreateBlightedGoldmine(Player(1), x, y, 270.0)
    set mlg_cx[mlg_n] = GetUnitX(mlg_own[mlg_n])
    set mlg_cy[mlg_n] = GetUnitY(mlg_own[mlg_n])
    set mlg_crew[mlg_n] = CreateGroup()
    loop
        exitwhen k == crew
        set u = CreateUnit(Player(1), 'uaco', mlg_cx[mlg_n] - 300.0, mlg_cy[mlg_n] - 200.0 + 100.0 * k, 0.0)
        call GroupAddUnit(mlg_crew[mlg_n], u)
        call IssueTargetOrderById(u, 852018, mlg_own[mlg_n])
        set k = k + 1
    endloop
    set u = null
endfunction

function MLG_List takes nothing returns boolean
    local unit u = GetFilterUnit()
    local integer id = GetUnitTypeId(u)
    if id == 'ugol' or id == 'ngol' then
        set mlg_now = mlg_now + " " + SubString(UnitId2String(id), 0, 1) + I2S(GetResourceAmount(u))
        if IsUnitHidden(u) then
            set mlg_now = mlg_now + "h"
        endif
        if GetWidgetLife(u) < 0.41 then
            set mlg_now = mlg_now + "x"
        endif
    endif
    set u = null
    return false
endfunction

function MLG_Count takes nothing returns nothing
    if GetUnitCurrentOrder(GetEnumUnit()) != 0 then
        set mlg_busy = mlg_busy + 1
    endif
endfunction

function MLG_Look takes nothing returns nothing
    local group g = CreateGroup()
    set mlg_tick = mlg_tick + 1
    if mlg_tick == 8 then
        call SetResourceAmount(mlg_own[1], 25)
        call SetResourceAmount(mlg_own[2], 25)
        call SetResourceAmount(mlg_own[3], 0)
    endif
    set mlg_at = 1
    loop
        exitwhen mlg_at > mlg_n
        set mlg_now = ""
        set mlg_busy = 0
        call GroupEnumUnitsInRange(g, mlg_cx[mlg_at], mlg_cy[mlg_at], 200.0, Condition(function MLG_List))
        call ForGroup(mlg_crew[mlg_at], function MLG_Count)
        set mlg_now = mlg_now + " a" + I2S(mlg_busy)
        if mlg_now != mlg_old[mlg_at] then
            set mlg_old[mlg_at] = mlg_now
            set mlg_log[mlg_at] = mlg_log[mlg_at] + " " + I2S(mlg_tick) + "s" + mlg_now + ";"
        endif
        set mlg_at = mlg_at + 1
    endloop
    call DestroyGroup(g)
    set g = null
    if mlg_tick == 60 then
        set mlg_at = 1
        loop
            exitwhen mlg_at > mlg_n
            call Preload("PROBE " + mlg_name[mlg_at] + SubString(mlg_log[mlg_at], 0, 220))
            set mlg_at = mlg_at + 1
        endloop
        call MLG_End()
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function MLG_Run takes nothing returns nothing
    call MLG_Case("one", -1984.0, 1472.0, 1)
    call MLG_Case("five", -384.0, 1472.0, 5)
    call MLG_Case("two, set to 0 at work", 1216.0, 1472.0, 2)
    call TimerStart(CreateTimer(), 1.0, true, function MLG_Look)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function MLG_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function MLG_Run)
endfunction

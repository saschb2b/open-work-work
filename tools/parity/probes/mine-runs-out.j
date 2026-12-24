// PROBE (#3338): where CreateBlightedGoldmine puts its mine (open ground, off the grid, on a Gold Mine, on another of its
// own, on a Farm), and what stands there when the last gold of a Haunted and an Entangled Gold Mine is taken, or when a
// script sets it to 0. All belong to Player(1). Rows: the case, then id, place from the point asked for, gold, "h" hidden,
// "x" dead, at the start, 4 s, 8 s, 14 s and 22 s after 25 gold were left.
// Run: tools/oww.py parity mine-runs-out --stock "$PWD/build/flat.w3x" --ensure --timeout 200
//
// globals
//     unit array mro_own
//     string array mro_name
//     string array mro_log
//     real array mro_cx
//     real array mro_cy
//     integer mro_n = 0
//     integer mro_at = 0
// endglobals

function MRO_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function MRO_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function MRO_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("mine-runs-out.txt")
endfunction

function MRO_Case takes string name, real x, real y returns nothing
    set mro_n = mro_n + 1
    set mro_name[mro_n] = name
    set mro_cx[mro_n] = x
    set mro_cy[mro_n] = y
    set mro_log[mro_n] = ""
endfunction

function MRO_Native takes nothing returns nothing
    set mro_own[mro_n] = CreateBlightedGoldmine(Player(1), mro_cx[mro_n], mro_cy[mro_n], 270.0)
endfunction

function MRO_Mine takes integer gold returns unit
    local unit u = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', mro_cx[mro_n], mro_cy[mro_n], 270.0)
    call SetResourceAmount(u, gold)
    return u
endfunction

function MRO_Find takes nothing returns boolean
    local integer id = GetUnitTypeId(GetFilterUnit())
    if id == 'egol' and GetWidgetLife(GetFilterUnit()) > 0.405 then
        set mro_own[mro_at] = GetFilterUnit()
    endif
    return false
endfunction

function MRO_List takes nothing returns boolean
    local unit u = GetFilterUnit()
    local integer id = GetUnitTypeId(u)
    if id == 'ugol' or id == 'egol' or id == 'ngol' then
        set mro_log[mro_at] = mro_log[mro_at] + " " + SubString(UnitId2String(id), 0, 1) + I2S(R2I(GetUnitX(u) - mro_cx[mro_at])) + "," + I2S(R2I(GetUnitY(u) - mro_cy[mro_at])) + "=" + I2S(GetResourceAmount(u))
        if IsUnitHidden(u) then
            set mro_log[mro_at] = mro_log[mro_at] + "h"
        endif
        if GetWidgetLife(u) < 0.41 then
            set mro_log[mro_at] = mro_log[mro_at] + "x"
        endif
    endif
    set u = null
    return false
endfunction

function MRO_Look takes nothing returns nothing
    local group g = CreateGroup()
    set mro_at = 1
    loop
        exitwhen mro_at > mro_n
        set mro_log[mro_at] = mro_log[mro_at] + " |"
        call GroupEnumUnitsInRange(g, mro_cx[mro_at], mro_cy[mro_at], 420.0, Condition(function MRO_List))
        set mro_at = mro_at + 1
    endloop
    call DestroyGroup(g)
    set g = null
endfunction

function MRO_Last takes nothing returns nothing
    call MRO_Look()
    set mro_at = 1
    loop
        exitwhen mro_at > mro_n
        call Preload("PROBE " + mro_name[mro_at] + SubString(mro_log[mro_at], 0, 220))
        set mro_at = mro_at + 1
    endloop
    call MRO_End()
endfunction

function MRO_Act takes nothing returns nothing
    local group g = CreateGroup()
    set mro_at = 6
    loop
        exitwhen mro_at > 9
        if mro_own[mro_at] == null then
            call GroupEnumUnitsInRange(g, mro_cx[mro_at], mro_cy[mro_at], 200.0, Condition(function MRO_Find))
        endif
        set mro_at = mro_at + 1
    endloop
    call DestroyGroup(g)
    set g = null
    call SetResourceAmount(mro_own[6], 25)
    call SetResourceAmount(mro_own[7], 25)
    call SetResourceAmount(mro_own[8], 0)
    call SetResourceAmount(mro_own[9], 0)
    call IssueImmediateOrderById(CreateUnit(Player(1), 'uaco', mro_cx[6] - 300.0, mro_cy[6], 0.0), 852021)
    call IssueTargetOrder(CreateUnit(Player(1), 'ewsp', mro_cx[7] - 250.0, mro_cy[7], 0.0), "smart", mro_own[7])
    call IssueTargetOrder(CreateUnit(Player(1), 'ewsp', mro_cx[7] - 250.0, mro_cy[7] - 100.0, 0.0), "harvest", mro_own[7])
    call IssueImmediateOrderById(CreateUnit(Player(1), 'uaco', mro_cx[8] - 300.0, mro_cy[8], 0.0), 852021)
    call IssueTargetOrder(CreateUnit(Player(1), 'ewsp', mro_cx[9] - 250.0, mro_cy[9], 0.0), "smart", mro_own[9])
    call MRO_Look()
    call TimerStart(CreateTimer(), 4.0, false, function MRO_Look)
    call TimerStart(CreateTimer(), 8.0, false, function MRO_Look)
    call TimerStart(CreateTimer(), 14.0, false, function MRO_Look)
    call TimerStart(CreateTimer(), 22.0, false, function MRO_Last)
endfunction

function MRO_Run takes nothing returns nothing
    call MRO_Case("open ground", -2200.0, 1500.0)
    call MRO_Native()
    call MRO_Case("off the grid", -1087.0, 1523.0)
    call MRO_Native()
    call MRO_Case("on a Gold Mine", 0.0, 1500.0)
    call MRO_Mine(4000)
    call MRO_Native()
    call MRO_Case("on its own", 1100.0, 1500.0)
    call MRO_Native()
    call MRO_Native()
    call MRO_Case("on a Farm", 2200.0, 1500.0)
    call CreateUnit(Player(1), 'hhou', mro_cx[mro_n], mro_cy[mro_n], 270.0)
    call MRO_Native()
    call MRO_Case("Haunted, 25 left", -2200.0, -300.0)
    call MRO_Native()
    call MRO_Case("Entangled, 25 left", -1100.0, -300.0)
    call IssueTargetOrder(CreateUnit(Player(1), 'etol', mro_cx[mro_n], mro_cy[mro_n] + 640.0, 270.0), "entangleinstant", MRO_Mine(5000))
    call MRO_Case("Haunted, set to 0", 0.0, -300.0)
    call MRO_Native()
    call MRO_Case("Entangled, set to 0", 1100.0, -300.0)
    call IssueTargetOrder(CreateUnit(Player(1), 'etol', mro_cx[mro_n], mro_cy[mro_n] + 640.0, 270.0), "entangleinstant", MRO_Mine(5000))
    call TimerStart(CreateTimer(), 8.0, false, function MRO_Act)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function MRO_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function MRO_Run)
endfunction

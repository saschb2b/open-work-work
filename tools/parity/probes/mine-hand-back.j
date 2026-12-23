// PROBE (#3338): what becomes of the gold of a Haunted or Entangled Gold Mine that a script removes, that is cancelled or
// that runs out, and what CreateBlightedGoldmine leaves behind on open ground. All belong to Player(1).
// Rows: the case, then what stands there before the event, 0.1 s, 2 s and 6 s after it: id, gold, "h" hidden, "x" dead.
// Run: tools/oww.py parity mine-hand-back --stock "$PWD/build/flat.w3x" --ensure --timeout 200
//
// globals
//     unit array mhb_under
//     unit array mhb_own
//     string array mhb_name
//     string array mhb_log
//     real array mhb_cx
//     real array mhb_cy
//     integer mhb_n = 0
//     integer mhb_at = 0
//     integer mhb_tick = 0
// endglobals

function MHB_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function MHB_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function MHB_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("mine-hand-back.txt")
endfunction

function MHB_Case takes string name, real x, real y, integer gold returns nothing
    set mhb_n = mhb_n + 1
    set mhb_name[mhb_n] = name
    set mhb_cx[mhb_n] = x
    set mhb_cy[mhb_n] = y
    set mhb_log[mhb_n] = ""
    if gold > 0 then
        set mhb_under[mhb_n] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', x, y, 270.0)
        call SetResourceAmount(mhb_under[mhb_n], gold)
    endif
endfunction

function MHB_Entangle takes nothing returns nothing
    call IssueTargetOrder(CreateUnit(Player(1), 'etol', mhb_cx[mhb_n], mhb_cy[mhb_n] + 640.0, 270.0), "entangleinstant", mhb_under[mhb_n])
endfunction

function MHB_Build takes nothing returns nothing
    call SetBlight(Player(1), mhb_cx[mhb_n], mhb_cy[mhb_n], 500.0, true)
    call IssueTargetOrderById(CreateUnit(Player(1), 'uaco', mhb_cx[mhb_n] - 250.0, mhb_cy[mhb_n], 0.0), 'ugol', mhb_under[mhb_n])
endfunction

function MHB_Find takes nothing returns boolean
    local integer id = GetUnitTypeId(GetFilterUnit())
    if (id == 'ugol' or id == 'egol') and GetWidgetLife(GetFilterUnit()) > 0.405 then
        set mhb_own[mhb_at] = GetFilterUnit()
    endif
    return false
endfunction

function MHB_List takes nothing returns boolean
    local integer id = GetUnitTypeId(GetFilterUnit())
    if id == 'ugol' or id == 'egol' or id == 'ngol' then
        set mhb_log[mhb_at] = mhb_log[mhb_at] + " " + UnitId2String(id) + I2S(GetResourceAmount(GetFilterUnit()))
        if IsUnitHidden(GetFilterUnit()) then
            set mhb_log[mhb_at] = mhb_log[mhb_at] + "h"
        endif
        if GetWidgetLife(GetFilterUnit()) < 0.41 then
            set mhb_log[mhb_at] = mhb_log[mhb_at] + "x"
        endif
    endif
    return false
endfunction

function MHB_Look takes nothing returns nothing
    local group g = CreateGroup()
    set mhb_at = 1
    loop
        exitwhen mhb_at > mhb_n
        set mhb_log[mhb_at] = mhb_log[mhb_at] + " |"
        call GroupEnumUnitsInRange(g, mhb_cx[mhb_at], mhb_cy[mhb_at], 200.0, Condition(function MHB_List))
        set mhb_log[mhb_at] = mhb_log[mhb_at] + " own" + I2S(GetResourceAmount(mhb_own[mhb_at]))
        set mhb_at = mhb_at + 1
    endloop
    call DestroyGroup(g)
    set g = null
endfunction

function MHB_Last takes nothing returns nothing
    call MHB_Look()
    set mhb_at = 1
    loop
        exitwhen mhb_at > mhb_n
        call Preload("PROBE " + mhb_name[mhb_at] + SubString(mhb_log[mhb_at], 0, 220))
        set mhb_at = mhb_at + 1
    endloop
    call MHB_End()
endfunction

function MHB_Act takes nothing returns nothing
    local group g = CreateGroup()
    set mhb_at = 1
    loop
        exitwhen mhb_at > mhb_n
        call GroupEnumUnitsInRange(g, mhb_cx[mhb_at], mhb_cy[mhb_at], 200.0, Condition(function MHB_Find))
        set mhb_at = mhb_at + 1
    endloop
    call DestroyGroup(g)
    set g = null
    set mhb_at = 1
    loop
        exitwhen mhb_at > mhb_n
        call SetResourceAmount(mhb_own[mhb_at], 3000 + mhb_at)
        set mhb_at = mhb_at + 1
    endloop
    call MHB_Look()
    call RemoveUnit(mhb_own[1])
    call RemoveUnit(mhb_own[2])
    call IssueImmediateOrderById(mhb_own[3], 851976)
    call KillUnit(mhb_own[4])
    call RemoveUnit(mhb_own[5])
    call SetResourceAmount(mhb_own[6], 0)
    call SetResourceAmount(mhb_own[7], 0)
    call KillUnit(mhb_under[8])
    call RemoveUnit(mhb_under[9])
    call SetResourceAmount(mhb_own[10], 5)
    call IssueTargetOrderById(CreateUnit(Player(1), 'ewsp', mhb_cx[10] - 200.0, mhb_cy[10], 0.0), 852021, mhb_own[10])
    call TimerStart(CreateTimer(), 0.1, false, function MHB_Look)
    call TimerStart(CreateTimer(), 2.0, false, function MHB_Look)
    call TimerStart(CreateTimer(), 6.0, false, function MHB_Look)
    call TimerStart(CreateTimer(), 12.0, false, function MHB_Last)
endfunction

function MHB_Run takes nothing returns nothing
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 9000)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, 9000)
    call MHB_Case("entangled, removed", -2200.0, 1500.0, 5000)
    call MHB_Entangle()
    call MHB_Case("building, removed", -1100.0, 1500.0, 5000)
    call MHB_Build()
    call MHB_Case("building, cancelled", 0.0, 1500.0, 5000)
    call MHB_Build()
    call MHB_Case("native on open ground, killed", 1100.0, 1500.0, 0)
    set mhb_own[mhb_n] = CreateBlightedGoldmine(Player(1), mhb_cx[mhb_n], mhb_cy[mhb_n], 270.0)
    call MHB_Case("native on open ground, removed", 2200.0, 1500.0, 0)
    set mhb_own[mhb_n] = CreateBlightedGoldmine(Player(1), mhb_cx[mhb_n], mhb_cy[mhb_n], 270.0)
    call MHB_Case("native on a mine, set to 0", -2200.0, -300.0, 4000)
    set mhb_own[mhb_n] = CreateBlightedGoldmine(Player(1), mhb_cx[mhb_n], mhb_cy[mhb_n], 270.0)
    call MHB_Case("entangled, set to 0", -1100.0, -300.0, 5000)
    call MHB_Entangle()
    call MHB_Case("entangled, the covered mine killed", 0.0, -300.0, 5000)
    call MHB_Entangle()
    call MHB_Case("native on a mine, the covered mine removed", 1100.0, -300.0, 4000)
    set mhb_own[mhb_n] = CreateBlightedGoldmine(Player(1), mhb_cx[mhb_n], mhb_cy[mhb_n], 270.0)
    call MHB_Case("entangled, 5 left and a Wisp", 2200.0, -300.0, 5000)
    call MHB_Entangle()
    call TimerStart(CreateTimer(), 8.0, false, function MHB_Act)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function MHB_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function MHB_Run)
endfunction

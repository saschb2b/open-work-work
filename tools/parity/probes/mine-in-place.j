// PROBE (#3338): a Haunted Gold Mine made in the place of a mine that a script removes or kills in the same call, and what an
// overlay without gold leaves. Rows: the case, then what stands within 700 at once, 0.1 s and 4 s later: id, offset from the
// first mine, gold, "h" hidden, "x" dead.
// Run: tools/oww.py parity mine-in-place --stock "$PWD/build/flat.w3x" --ensure --timeout 200
//
// globals
//     unit array mip_mine
//     string array mip_name
//     string array mip_log
//     real array mip_cx
//     real array mip_cy
//     integer mip_n = 0
//     integer mip_at = 0
//     string mip_now = ""
// endglobals

function MIP_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function MIP_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function MIP_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("mine-in-place.txt")
endfunction

function MIP_List takes nothing returns boolean
    local unit u = GetFilterUnit()
    local integer id = GetUnitTypeId(u)
    if id == 'ugol' or id == 'ngol' or id == 'egol' then
        set mip_now = mip_now + " " + SubString(UnitId2String(id), 0, 1) + I2S(R2I(GetUnitX(u) - mip_cx[mip_at])) + "," + I2S(R2I(GetUnitY(u) - mip_cy[mip_at])) + "=" + I2S(GetResourceAmount(u))
        if IsUnitHidden(u) then
            set mip_now = mip_now + "h"
        endif
        if GetWidgetLife(u) < 0.41 then
            set mip_now = mip_now + "x"
        endif
    endif
    set u = null
    return false
endfunction

function MIP_Look takes string when returns nothing
    local group g = CreateGroup()
    set mip_at = 1
    loop
        exitwhen mip_at > mip_n
        set mip_now = " " + when
        call GroupEnumUnitsInRange(g, mip_cx[mip_at], mip_cy[mip_at], 700.0, Condition(function MIP_List))
        set mip_log[mip_at] = mip_log[mip_at] + mip_now + ";"
        set mip_at = mip_at + 1
    endloop
    call DestroyGroup(g)
    set g = null
endfunction

function MIP_Case takes string name, boolean haunted, real x, real y returns nothing
    set mip_n = mip_n + 1
    set mip_name[mip_n] = name
    set mip_log[mip_n] = ""
    if haunted then
        set mip_mine[mip_n] = CreateBlightedGoldmine(Player(1), x, y, 270.0)
    else
        set mip_mine[mip_n] = CreateUnit(Player(15), 'ngol', x, y, 270.0)
        call SetResourceAmount(mip_mine[mip_n], 4000)
    endif
    set mip_cx[mip_n] = GetUnitX(mip_mine[mip_n])
    set mip_cy[mip_n] = GetUnitY(mip_mine[mip_n])
endfunction

function MIP_End2 takes nothing returns nothing
    call MIP_Look("4s")
    set mip_at = 1
    loop
        exitwhen mip_at > mip_n
        call Preload("PROBE " + mip_name[mip_at] + SubString(mip_log[mip_at], 0, 200))
        call Preload("PROBE " + mip_name[mip_at] + " more " + SubString(mip_log[mip_at], 200, 400))
        set mip_at = mip_at + 1
    endloop
    call MIP_End()
endfunction

function MIP_Soon takes nothing returns nothing
    call MIP_Look("0.1s")
    call TimerStart(CreateTimer(), 4.0, false, function MIP_End2)
endfunction

function MIP_Do takes nothing returns nothing
    // The melee start's way.
    call RemoveUnit(mip_mine[1])
    call CreateBlightedGoldmine(Player(1), mip_cx[1], mip_cy[1], 270.0)
    // Only the overlay goes.
    call RemoveUnit(mip_mine[2])
    call CreateBlightedGoldmine(Player(1), mip_cx[2], mip_cy[2], 270.0)
    call KillUnit(mip_mine[3])
    call CreateBlightedGoldmine(Player(1), mip_cx[3], mip_cy[3], 270.0)
    call SetResourceAmount(mip_mine[4], 0)
    call RemoveUnit(mip_mine[4])
    call SetResourceAmount(mip_mine[5], 0)
    call KillUnit(mip_mine[5])
    call KillUnit(mip_mine[6])
    call CreateBlightedGoldmine(Player(1), mip_cx[6], mip_cy[6], 270.0)
    call RemoveUnit(mip_mine[7])
    call KillUnit(mip_mine[8])
    call MIP_Look("at once")
    call TimerStart(CreateTimer(), 0.1, false, function MIP_Soon)
endfunction

function MIP_Run takes nothing returns nothing
    call MIP_Case("ngol removed, ugol made", false, -2600.0, 2400.0)
    call MIP_Case("ugol removed, ugol made", true, -800.0, 2400.0)
    call MIP_Case("ugol killed, ugol made", true, 1000.0, 2400.0)
    call MIP_Case("ugol with 0 removed", true, 2600.0, 2400.0)
    call MIP_Case("ugol with 0 killed", true, -2600.0, 600.0)
    call MIP_Case("ngol killed, ugol made", false, -800.0, 600.0)
    call MIP_Case("ugol removed", true, 1000.0, 600.0)
    call MIP_Case("ugol killed", true, 2600.0, 600.0)
    call TimerStart(CreateTimer(), 2.0, false, function MIP_Do)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function MIP_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function MIP_Run)
endfunction

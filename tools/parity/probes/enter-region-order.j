//===========================================================================
// PROBE (issue #3045): in which order the triggers of several regions see one unit. Regions A, B and C are made in
// that order, get their rectangle in the order B, C, A and their triggers in the order C, A, B, then a second one on A
// (a). A Footman and a Peasant are made inside all three by one script, then one is put there, then both walk in from the
// west side by side and out again. f, e and l mark an enter filter, an enter action and a leave action.
// Run: tools/oww.py parity tools/parity/probes/enter-region-order.j --record
//
// globals
//         integer ero_line = 0
//         unit ero_unit = null
//         unit ero_other = null
//         region array ero_region
// endglobals
//===========================================================================
function Ero_Log takes string s returns nothing
    set ero_line = ero_line + 1
    call Preload("PROBE " + I2S(ero_line) + " " + s)
endfunction

function Ero_FA takes nothing returns boolean
    call Ero_Log("f A " + UnitId2String(GetUnitTypeId(GetFilterUnit())))
    return true
endfunction

function Ero_Fa2 takes nothing returns boolean
    call Ero_Log("f a " + UnitId2String(GetUnitTypeId(GetFilterUnit())))
    return true
endfunction

function Ero_FB takes nothing returns boolean
    call Ero_Log("f B " + UnitId2String(GetUnitTypeId(GetFilterUnit())))
    return true
endfunction

function Ero_FC takes nothing returns boolean
    call Ero_Log("f C " + UnitId2String(GetUnitTypeId(GetFilterUnit())))
    return true
endfunction

function Ero_EA takes nothing returns nothing
    call Ero_Log("e A " + UnitId2String(GetUnitTypeId(GetTriggerUnit())))
endfunction

function Ero_Ea2 takes nothing returns nothing
    call Ero_Log("e a " + UnitId2String(GetUnitTypeId(GetTriggerUnit())))
endfunction

function Ero_EB takes nothing returns nothing
    call Ero_Log("e B " + UnitId2String(GetUnitTypeId(GetTriggerUnit())))
endfunction

function Ero_EC takes nothing returns nothing
    call Ero_Log("e C " + UnitId2String(GetUnitTypeId(GetTriggerUnit())))
endfunction

function Ero_LA takes nothing returns nothing
    call Ero_Log("l A " + UnitId2String(GetUnitTypeId(GetTriggerUnit())))
endfunction

function Ero_LB takes nothing returns nothing
    call Ero_Log("l B " + UnitId2String(GetUnitTypeId(GetTriggerUnit())))
endfunction

function Ero_LC takes nothing returns nothing
    call Ero_Log("l C " + UnitId2String(GetUnitTypeId(GetTriggerUnit())))
endfunction

function Ero_On takes integer i, code filter, code enter, code leave returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterEnterRegion(t, ero_region[i], Filter(filter))
    call TriggerAddAction(t, enter)
    if leave != null then
        set t = CreateTrigger()
        call TriggerRegisterLeaveRegion(t, ero_region[i], null)
        call TriggerAddAction(t, leave)
    endif
endfunction

function Ero_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("enterregionorder3045.txt")
endfunction

function Ero_Back takes nothing returns nothing
    call Ero_Log("walks out")
    call IssuePointOrder(ero_unit, "move", -900.0, -100.0)
    call IssuePointOrder(ero_other, "move", -900.0, 100.0)
    call TimerStart(CreateTimer(), 4.0, false, function Ero_End)
endfunction

function Ero_Teleport takes nothing returns nothing
    local unit u = CreateUnit(Player(0), 'hfoo', -900.0, 100.0, 0.0)
    call Ero_Log("set position")
    call SetUnitPosition(u, 0.0, 0.0)
    call Ero_Log("returned")
    call RemoveUnit(u)
endfunction

function Ero_Walk takes nothing returns nothing
    call RemoveUnit(ero_unit)
    call RemoveUnit(ero_other)
    set ero_unit = CreateUnit(Player(0), 'hfoo', -700.0, -100.0, 0.0)
    set ero_other = CreateUnit(Player(0), 'hkni', -700.0, 100.0, 0.0)
    call SetUnitMoveSpeed(ero_other, GetUnitMoveSpeed(ero_unit))
    call Ero_Log("walks in")
    call IssuePointOrder(ero_unit, "move", -200.0, -100.0)
    call IssuePointOrder(ero_other, "move", -200.0, 100.0)
    call TimerStart(CreateTimer(), 3.0, false, function Ero_Back)
endfunction

function Ero_Make takes nothing returns nothing
    call Ero_Log("make")
    set ero_unit = CreateUnit(Player(0), 'hfoo', -100.0, -100.0, 270.0)
    set ero_other = CreateUnit(Player(0), 'hpea', 100.0, -100.0, 270.0)
    call Ero_Log("made")
    call TimerStart(CreateTimer(), 0.5, false, function Ero_Teleport)
    call TimerStart(CreateTimer(), 1.0, false, function Ero_Walk)
endfunction

function Probe_Start takes nothing returns nothing
    local rect r = Rect(-512.0, -512.0, 512.0, 512.0)
    call PreloadGenClear()
    call PreloadGenStart()
    set ero_region[0] = CreateRegion()
    set ero_region[1] = CreateRegion()
    set ero_region[2] = CreateRegion()
    call RegionAddRect(ero_region[1], r)
    call RegionAddRect(ero_region[2], r)
    call RegionAddRect(ero_region[0], r)
    call Ero_On(2, function Ero_FC, function Ero_EC, function Ero_LC)
    call Ero_On(0, function Ero_FA, function Ero_EA, function Ero_LA)
    call Ero_On(1, function Ero_FB, function Ero_EB, function Ero_LB)
    call Ero_On(0, function Ero_Fa2, function Ero_Ea2, null)
    call TimerStart(CreateTimer(), 1.0, false, function Ero_Make)
endfunction

//===========================================================================
// PROBE (issue #1275): when does a region-enter trigger see a unit CreateUnit makes? One trigger registers
// TriggerRegisterEnterRegion with a filter that logs and lets the unit through, a condition that logs and passes, and
// an action that logs; a second registers the same region with a filter that logs and refuses (UnitIndexer's shape).
// The script logs "make" before CreateUnit and "made" after it; the trace is written half a second later.
// Run: tools/oww.py parity tools/parity/probes/create-unit-enter.j --record
//
// globals
//         region cue_region = null
// endglobals
//===========================================================================
function Cue_Filter takes nothing returns boolean
    call Preload("PROBE filter " + UnitId2String(GetUnitTypeId(GetFilterUnit())))
    return true
endfunction

function Cue_Refuse takes nothing returns boolean
    call Preload("PROBE refuse " + UnitId2String(GetUnitTypeId(GetFilterUnit())))
    return false
endfunction

function Cue_Cond takes nothing returns boolean
    call Preload("PROBE cond " + UnitId2String(GetUnitTypeId(GetTriggerUnit())))
    return true
endfunction

function Cue_Act takes nothing returns nothing
    call Preload("PROBE act " + UnitId2String(GetUnitTypeId(GetTriggerUnit())))
endfunction

function Cue_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("createenter1275.txt")
endfunction

function Cue_Make takes nothing returns nothing
    call Preload("PROBE make footman")
    call CreateUnit(Player(0), 'hfoo', -100.0, -100.0, 270.0)
    call Preload("PROBE made footman")
    call Preload("PROBE make peasant")
    call CreateUnit(Player(0), 'hpea', 100.0, -100.0, 270.0)
    call Preload("PROBE made peasant")
    call TimerStart(CreateTimer(), 0.5, false, function Cue_End)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local trigger r = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set cue_region = CreateRegion()
    call RegionAddRect(cue_region, Rect(-600.0, -600.0, 600.0, 400.0))
    call TriggerRegisterEnterRegion(t, cue_region, Filter(function Cue_Filter))
    call TriggerAddCondition(t, Condition(function Cue_Cond))
    call TriggerAddAction(t, function Cue_Act)
    call TriggerRegisterEnterRegion(r, cue_region, Filter(function Cue_Refuse))
    call TriggerAddAction(r, function Cue_Act)
    call TimerStart(CreateTimer(), 1.0, false, function Cue_Make)
endfunction

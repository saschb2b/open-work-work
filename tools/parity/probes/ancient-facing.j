// PROBE (#3250): how a building that can root faces when a script makes it, and one that roots or is built.
// CreateUnit with the angle in the name, the facing 0, 0.1, 0.25, 0.5, 1, 1.5, 2 and 3 s later. "roots" uproots, turns to 90
// and roots again at its place, sampled from the order on; "built" is a Wisp's Ancient Protector, sampled from its end on.
// Run: tools/oww.py parity ancient-facing --stock "$PWD/build/flat.w3x" --ensure --timeout 200
//
// globals
//     timer anf_clock = null
//     unit array anf_u
//     string array anf_name
//     string array anf_log
//     real array anf_from
//     integer anf_n = 0
//     unit anf_wisp = null
// endglobals

function ANF_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function ANF_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function ANF_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("ancient-facing.txt")
endfunction

function ANF_Put takes string name, integer id, real face returns nothing
    set anf_n = anf_n + 1
    set anf_u[anf_n] = CreateUnit(Player(0), id, -2600.0 + 800.0 * ModuloInteger(anf_n, 7), 1900.0 - 800.0 * (anf_n / 7), face)
    set anf_name[anf_n] = name + " " + R2SW(face, 1, 0)
    set anf_from[anf_n] = TimerGetElapsed(anf_clock)
    set anf_log[anf_n] = " " + R2SW(GetUnitFacing(anf_u[anf_n]), 1, 1)
endfunction

function ANF_Look takes nothing returns nothing
    local integer i = 1
    local real t = TimerGetElapsed(anf_clock)
    local real d
    loop
        exitwhen i > anf_n
        set d = t - anf_from[i]
        if anf_u[i] != null and ((d > 0.09 and d < 0.11) or (d > 0.24 and d < 0.26) or (d > 0.49 and d < 0.51) or (d > 0.99 and d < 1.01) or (d > 1.49 and d < 1.51) or (d > 1.99 and d < 2.01) or (d > 2.99 and d < 3.01) or (d > 4.99 and d < 5.01) or (d > 7.99 and d < 8.01)) then
            set anf_log[i] = anf_log[i] + " " + R2SW(d, 1, 2) + "=" + R2SW(GetUnitFacing(anf_u[i]), 1, 1)
        endif
        set i = i + 1
    endloop
endfunction

function ANF_Rows takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > anf_n
        call Preload("PROBE " + anf_name[i] + " |" + anf_log[i])
        set i = i + 1
    endloop
    call ANF_End()
endfunction

function ANF_Built takes nothing returns nothing
    set anf_n = anf_n + 1
    set anf_u[anf_n] = GetConstructedStructure()
    set anf_name[anf_n] = "built"
    set anf_from[anf_n] = TimerGetElapsed(anf_clock)
    set anf_log[anf_n] = " " + R2SW(GetUnitFacing(anf_u[anf_n]), 1, 1)
endfunction

function ANF_Begun takes nothing returns nothing
    call Preload("PROBE begun " + R2SW(GetUnitFacing(GetConstructingStructure()), 1, 1))
    call UnitSetConstructionProgress(GetConstructingStructure(), 99)
endfunction

function ANF_Root takes nothing returns nothing
    set anf_from[1] = TimerGetElapsed(anf_clock)
    set anf_name[1] = "roots, at " + R2SW(GetUnitFacing(anf_u[1]), 1, 1)
    set anf_log[1] = " " + ANF_B(IssuePointOrder(anf_u[1], "root", GetUnitX(anf_u[1]), GetUnitY(anf_u[1])))
endfunction

function ANF_Turn takes nothing returns nothing
    call SetUnitFacing(anf_u[1], 90.0)
    call TimerStart(CreateTimer(), 4.0, false, function ANF_Root)
endfunction

function ANF_Uproot takes nothing returns nothing
    call IssueImmediateOrder(anf_u[1], "unroot")
    call TimerStart(CreateTimer(), 5.0, false, function ANF_Turn)
endfunction

function ANF_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    set anf_clock = CreateTimer()
    call TimerStart(anf_clock, 100.0, false, null)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, null)
    call TriggerAddAction(t, function ANF_Built)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
    call TriggerAddAction(t, function ANF_Begun)
    call ANF_Put("protector", 'etrp', 270.0)
    call ANF_Put("protector", 'etrp', 0.0)
    call ANF_Put("protector", 'etrp', 90.0)
    call ANF_Put("protector", 'etrp', 180.0)
    call ANF_Put("protector", 'etrp', 250.0)
    call ANF_Put("protector", 'etrp', 270.0)
    call ANF_Put("protector", 'etrp', 71.0)
    call ANF_Put("tree of life", 'etol', 0.0)
    call ANF_Put("ancient of war", 'eaom', 180.0)
    call ANF_Put("hunters hall", 'edob', 0.0)
    call ANF_Put("farm", 'hhou', 0.0)
    call ANF_Put("town hall", 'htow', 90.0)
    call ANF_Put("enemy protector", 'etrp', 0.0)
    set anf_wisp = CreateUnit(Player(0), 'ewsp', -2600.0, -1500.0, 0.0)
    call TimerStart(CreateTimer(), 0.05, true, function ANF_Look)
    call IssueBuildOrderById(anf_wisp, 'etrp', -2300.0, -1500.0)
    call TimerStart(CreateTimer(), 4.0, false, function ANF_Uproot)
    call TimerStart(CreateTimer(), 28.0, false, function ANF_Rows)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function ANF_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function ANF_Run)
endfunction

// PROBE (#3250): when an Ancient that a Wisp builds turns to the angle of the rooted, 250: a Protector begun at 270, its
// facing at 0, 1 and 2 s, its progress set to 95 at 2 s, then its facing every 0.25 s until 5 s after its end.
// Run: tools/oww.py parity ancient-built --stock "$PWD/build/flat.w3x" --ensure --timeout 200
//
// globals
//     unit anb_wisp = null
//     unit anb_tree = null
//     integer anb_tick = 0
//     string anb_log = ""
//     boolean anb_done = false
// endglobals

function ANB_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function ANB_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function ANB_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("ancient-built.txt")
endfunction

function ANB_Look takes nothing returns nothing
    set anb_tick = anb_tick + 1
    if anb_tick == 8 then
        call UnitSetConstructionProgress(anb_tree, 95)
    endif
    set anb_log = anb_log + " " + R2SW(GetUnitFacing(anb_tree), 1, 1)
    if anb_tick == 24 or anb_tick == 48 or anb_tick == 72 then
        call Preload("PROBE to " + I2S(anb_tick) + " |" + anb_log)
        set anb_log = ""
    endif
    if anb_tick == 72 then
        call ANB_End()
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function ANB_Built takes nothing returns nothing
    set anb_log = anb_log + " built"
endfunction

function ANB_Begun takes nothing returns nothing
    set anb_tree = GetConstructingStructure()
    call Preload("PROBE begun " + R2SW(GetUnitFacing(anb_tree), 1, 1))
    call TimerStart(CreateTimer(), 0.25, true, function ANB_Look)
endfunction

function ANB_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, null)
    call TriggerAddAction(t, function ANB_Built)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
    call TriggerAddAction(t, function ANB_Begun)
    call CreateUnit(Player(0), 'etol', 1500.0, 1200.0, 270.0)
    call CreateUnit(Player(0), 'edob', 1500.0, 0.0, 270.0)
    set anb_wisp = CreateUnit(Player(0), 'ewsp', -600.0, 0.0, 0.0)
    if not IssueBuildOrderById(anb_wisp, 'etrp', -300.0, 0.0) then
        call Preload("PROBE refused")
        call ANB_End()
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function ANB_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function ANB_Run)
endfunction

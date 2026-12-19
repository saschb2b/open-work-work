//===========================================================================
// PROBE (#2895): how the portrait frames a model camera. h000 to h006 are copies of the Scout Tower with the models
// portrait-frame.py builds, one field of view each. Every 3 s the next step selects one unit alone, the Footman last,
// then h001 speaks with the interface shown and with it hidden. step-shots-driver.py takes a frame in the middle of
// each step. portrait-frame-ready.txt is written as step 0 starts, portrait-frame.txt after the last one. The map: docs/games/warcraft-3/unit-portraits.md#portrait-framing.
//===========================================================================
globals
    constant integer KINDS = 8
    unit array units
    integer step = 0
endglobals

function Step takes nothing returns nothing
    local unit u
    if step >= KINDS + 2 then
        call PreloadGenEnd("portrait-frame.txt")
        return
    endif
    if step >= KINDS then
        call ClearSelection()
        call SetCameraPosition(0.0, -1500.0)
        call ShowInterface(step == KINDS, 0.0)
        call SetCinematicScene('h001', PLAYER_COLOR_RED, "Speaker", "Line", 30.0, 30.0)
        call Preload("PF step=" + I2S(step) + " scene")
        set step = step + 1
        return
    endif
    set u = units[step]
    call ClearSelection()
    call SelectUnit(u, true)
    call SetCameraPosition(GetUnitX(u), GetUnitY(u))
    call Preload("PF step=" + I2S(step) + " unit=" + GetUnitName(u))
    if step == 0 then
        call PreloadGenEnd("portrait-frame-ready.txt")
    endif
    set step = step + 1
endfunction

function Start takes nothing returns nothing
    set units[0] = CreateUnit(Player(0), 'h000', -1280.0, 0.0, 270.0)
    set units[1] = CreateUnit(Player(0), 'h001', -920.0, 0.0, 270.0)
    set units[2] = CreateUnit(Player(0), 'h002', -560.0, 0.0, 270.0)
    set units[3] = CreateUnit(Player(0), 'h003', -200.0, 0.0, 270.0)
    set units[4] = CreateUnit(Player(0), 'h004', 160.0, 0.0, 270.0)
    set units[5] = CreateUnit(Player(0), 'h005', 520.0, 0.0, 270.0)
    set units[6] = CreateUnit(Player(0), 'h006', 880.0, 0.0, 270.0)
    set units[7] = CreateUnit(Player(0), 'hfoo', 1240.0, 0.0, 270.0)
    call TimerStart(CreateTimer(), 3.0, true, function Step)
    call Step()
endfunction

function main takes nothing returns nothing
    call SetDayNightModels("Environment\\DNC\\DNCLordaeron\\DNCLordaeronTerrain\\DNCLordaeronTerrain.mdl", "Environment\\DNC\\DNCLordaeron\\DNCLordaeronUnit\\DNCLordaeronUnit.mdl")
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 2.0, false, function Start)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction

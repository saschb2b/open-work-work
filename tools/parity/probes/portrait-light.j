//===========================================================================
// PROBE (#2889, #2890): how the portrait is lit, at noon and at midnight. h000 to h004 are copies of the Scout Tower
// with the imported models of the case, such as a white sphere with a CAMS camera
// (docs/games/warcraft-3/unit-portraits.md#portrait-light). Every 3 s the next step selects one unit alone, at 12:00 in
// the first round and 0:00 in the second, and step-shots-driver.py takes a frame in the middle of it.
// portrait-light-ready.txt is written as step 0 starts, portrait-light.txt after the last one.
//===========================================================================
globals
    constant integer KINDS = 7
    unit array units
    integer step = 0
endglobals

function Step takes nothing returns nothing
    local unit u
    if step >= 2 * KINDS then
        call PreloadGenEnd("portrait-light.txt")
        return
    endif
    if step == KINDS then
        call SetTimeOfDay(0.0)
    endif
    set u = units[ModuloInteger(step, KINDS)]
    call ClearSelection()
    call SelectUnit(u, true)
    call SetCameraPosition(GetUnitX(u), GetUnitY(u))
    call Preload("PL step=" + I2S(step) + " unit=" + GetUnitName(u) + " hour=" + R2S(GetTimeOfDay()))
    if step == 0 then
        call PreloadGenEnd("portrait-light-ready.txt")
    endif
    set step = step + 1
endfunction

function Start takes nothing returns nothing
    set units[0] = CreateUnit(Player(0), 'nshe', -1280.0, 0.0, 270.0)
    set units[1] = CreateUnit(Player(0), 'h000', -768.0, 0.0, 270.0)
    set units[2] = CreateUnit(Player(0), 'h001', -384.0, 0.0, 270.0)
    set units[3] = CreateUnit(Player(0), 'h002', 0.0, 0.0, 270.0)
    set units[4] = CreateUnit(Player(0), 'h003', 384.0, 0.0, 270.0)
    set units[5] = CreateUnit(Player(0), 'h004', 768.0, 0.0, 270.0)
    set units[6] = CreateUnit(Player(0), 'hfoo', 1280.0, 0.0, 270.0)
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

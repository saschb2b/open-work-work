//===========================================================================
// PROBE (#2034): the Wisp's portrait. Player 0 (red) owns one Wisp, selected alone from 2 s; a second Wisp of
// Player 1 (blue) stands beside it and is selected from 8 s, to see whether the team colour shows in the portrait.
// Ready file wisp-portrait-ready.txt at 2 s, result wisp-portrait.txt at 14 s.
// Shots: STEP_SHOTS=DIR STEP_READY=wisp-portrait-ready.txt STEP_SECONDS=1.5 STEP_COUNT=8 tools/oww.py retail
// wisp-portrait.w3x --size 1024x768 --result wisp-portrait.txt --driver "python3 tools/parity/probes/step-shots-driver.py"
//===========================================================================
globals
    unit red = null
    unit blue = null
endglobals

function Red takes nothing returns nothing
    call SetCameraPosition(0.0, 0.0)
    set red = CreateUnit(Player(0), 'ewsp', -100.0, 0.0, 270.0)
    set blue = CreateUnit(Player(1), 'ewsp', 100.0, 0.0, 270.0)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_SHARED_CONTROL, true)
    call ClearSelection()
    call SelectUnit(red, true)
    call Preload("PR red selected")
    call PreloadGenEnd("wisp-portrait-ready.txt")
endfunction

function Blue takes nothing returns nothing
    call ClearSelection()
    call SelectUnit(blue, true)
    call Preload("PR blue selected")
endfunction

function Done takes nothing returns nothing
    call Preload("PR done")
    call PreloadGenEnd("wisp-portrait.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 2.0, false, function Red)
    call TimerStart(CreateTimer(), 8.0, false, function Blue)
    call TimerStart(CreateTimer(), 14.0, false, function Done)
endfunction

function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call DefineStartLocation(1, 512.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerStartLocation(Player(1), 1)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerColor(Player(1), ConvertPlayerColor(1))
    call SetPlayerRacePreference(Player(0), RACE_PREF_NIGHTELF)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerController(Player(1), MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerTeam(Player(1), 1)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call SetPlayerSlotAvailable(Player(1), MAP_CONTROL_COMPUTER)
    call InitGenericPlayerSlots()
endfunction

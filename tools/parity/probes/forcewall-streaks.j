//===========================================================================
// PROBE (#1943): how tall 1.29.2 draws Forcewall.mdl's particle streaks. Two walls on flat ground, seen side-on,
// with a Footman beside each for scale.
//   2  walls and Footmen placed; the camera looks north, level (angle of attack 352), from 1600 away
//   6  ready file forcewall-ready.txt: the walls have run their 3 s head particles once
//  14  end
// Shots: STEP_SHOTS=DIR STEP_READY=forcewall-ready.txt STEP_SECONDS=1 STEP_COUNT=6 tools/oww.py retail
// forcewall-streaks.w3x --size 1024x768 --result forcewall-streaks.txt
// --driver "python3 tools/parity/probes/step-shots-driver.py"
//===========================================================================
globals
    effect left = null
    effect right = null
endglobals

function Camera takes nothing returns nothing
    call SetCameraField(CAMERA_FIELD_ROTATION, 90.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 352.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1600.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ZOFFSET, 200.0, 0.0)
    call SetCameraField(CAMERA_FIELD_FIELD_OF_VIEW, 70.0, 0.0)
    call SetCameraField(CAMERA_FIELD_FARZ, 5000.0, 0.0)
    call SetCameraPosition(0.0, 0.0)
endfunction

function Setup takes nothing returns nothing
    local unit u
    set left = AddSpecialEffect("Doodads\\Dungeon\\Props\\Forcewall\\Forcewall.mdl", -400.0, 0.0)
    set right = AddSpecialEffect("Doodads\\Dungeon\\Props\\Forcewall\\Forcewall.mdl", 400.0, 0.0)
    set u = CreateUnit(Player(0), 'hfoo', -700.0, 0.0, 270.0)
    call SetUnitTimeScale(u, 0.0)
    set u = CreateUnit(Player(0), 'hfoo', 700.0, 0.0, 270.0)
    call SetUnitTimeScale(u, 0.0)
    call Camera()
    call Preload("PR setup")
endfunction

function Ready takes nothing returns nothing
    call Camera()
    call PreloadGenEnd("forcewall-ready.txt")
endfunction

function Done takes nothing returns nothing
    call Preload("PR done")
    call PreloadGenEnd("forcewall-streaks.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(0.0)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 2.0, false, function Setup)
    call TimerStart(CreateTimer(), 6.0, false, function Ready)
    call TimerStart(CreateTimer(), 14.0, false, function Done)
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
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction

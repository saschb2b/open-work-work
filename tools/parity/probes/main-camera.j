// #3006: which camera a map starts with when its main sets one. SCENE picks what main does (change the 1 below):
//   0 nothing   1 SetCameraField distance 1000   2 CameraSetupApply of distance 1200, attack 320
//   3 SetCameraField distance 1000 over 6 s      4 as 1, then ResetToGameCamera(0)      5 attack 340 over 6 s
// main-camera.txt holds the target distance and the angle of attack at each half second, from GetCameraField. Two
// units stand 600 apart for a picture. Results: docs/games/warcraft-3/camera-zoom.md.
//   maptool -newmap -data War3.mpq -data War3x.mpq -save new.w3x
//   maptool -script new.w3x -data War3.mpq -data War3x.mpq -j main-camera.j -save main-camera.w3x
//   tools/oww.py retail main-camera.w3x --result main-camera.txt --timeout 300 --fullscreen --size 1024x768
globals
    constant integer SCENE = 1
    integer samples = 0
    string array LINE
endglobals

function Sample takes nothing returns nothing
    local integer k = 0
    set LINE[samples] = R2S(samples * 0.5) + " distance " + R2S(GetCameraField(CAMERA_FIELD_TARGET_DISTANCE)) + " attack " + R2S(GetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK) * bj_RADTODEG)
    set samples = samples + 1
    if samples == 18 then
        call PreloadGenClear()
        call PreloadGenStart()
        call Preload("scene " + I2S(SCENE))
        loop
            exitwhen k == samples
            call Preload(LINE[k])
            set k = k + 1
        endloop
        call PreloadGenEnd("main-camera.txt")
    endif
endfunction

function main takes nothing returns nothing
    local camerasetup setup = CreateCameraSetup()
    call InitBlizzard()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call CreateUnit(Player(0), 'hfoo', -300.0, 0.0, 270.0)
    call CreateUnit(Player(0), 'hfoo', 300.0, 0.0, 270.0)
    call SetCameraPosition(0.0, 0.0)
    if SCENE == 1 or SCENE == 4 then
        call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1000.0, 0.0)
    elseif SCENE == 2 then
        call CameraSetupSetField(setup, CAMERA_FIELD_TARGET_DISTANCE, 1200.0, 0.0)
        call CameraSetupSetField(setup, CAMERA_FIELD_ANGLE_OF_ATTACK, 320.0, 0.0)
        call CameraSetupSetDestPosition(setup, 0.0, 0.0, 0.0)
        call CameraSetupApply(setup, true, false)
    elseif SCENE == 3 then
        call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1000.0, 6.0)
    elseif SCENE == 5 then
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 340.0, 6.0)
    endif
    if SCENE == 4 then
        call ResetToGameCamera(0.0)
    endif
    call Sample()
    call TimerStart(CreateTimer(), 0.5, true, function Sample)
endfunction

function config takes nothing returns nothing
    call SetMapName("main camera")
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call DefineStartLocation(1, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerStartLocation(Player(1), 1)
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRacePreference(Player(1), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerRaceSelectable(Player(1), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerController(Player(1), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerTeam(Player(1), 1)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call SetPlayerSlotAvailable(Player(1), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction

// Exponential terrain fog (#991): red SetTerrainFogEx scenes over the same ground from a fixed camera at noon, the
// fog-of-war mask off, one scene every 2 s from 5 s. Scene 0 is the unfogged ground; 1 and 2 are linear fog 0..6000
// and 1000..6000, the depth meter for each pixel; 3..10 are styles 1 and 2 at four densities each; 11..14 repeat
// density 0.0002 with end 12000 and with start 1000. Writes fog-ready.txt at 2 s for step-shots-driver.py
// (STEP_SECONDS=2 STEP_COUNT=15: its shots land near 4, 6, ... 32 s, one inside each scene) and fog-done.txt at 34 s.
// docs/games/warcraft-3/environmental-fog.md has the commands and what 1.29.2 drew.
globals
    integer scene = 0
    integer array fstyle
    real array fstart
    real array fend
    real array fdens
endglobals

function Write takes string name returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload(name)
    call PreloadGenEnd(name)
endfunction

function Row takes integer i, integer style, real zstart, real zend, real density returns nothing
    set fstyle[i] = style
    set fstart[i] = zstart
    set fend[i] = zend
    set fdens[i] = density
endfunction

function NextScene takes nothing returns nothing
    set scene = scene + 1
    if scene <= 14 then
        call SetTerrainFogEx(fstyle[scene], fstart[scene], fend[scene], fdens[scene], 1.0, 0.0, 0.0)
    endif
endfunction

function Camera takes nothing returns nothing
    call SetCameraPosition(0.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1650.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 304.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ROTATION, 90.0, 0.0)
    call SetCameraField(CAMERA_FIELD_FIELD_OF_VIEW, 70.0, 0.0)
    call SetCameraField(CAMERA_FIELD_FARZ, 5000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ZOFFSET, 0.0, 0.0)
endfunction

function Ready takes nothing returns nothing
    call Write("fog-ready.txt")
endfunction

function Done takes nothing returns nothing
    call Write("fog-done.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call FogMaskEnable(false)
    call FogEnable(false)
    call Row(1, 0, 0.0, 6000.0, 0.0)
    call Row(2, 0, 1000.0, 6000.0, 0.0)
    call Row(3, 1, 0.0, 6000.0, 0.00005)
    call Row(4, 1, 0.0, 6000.0, 0.0002)
    call Row(5, 1, 0.0, 6000.0, 0.001)
    call Row(6, 1, 0.0, 6000.0, 0.005)
    call Row(7, 2, 0.0, 6000.0, 0.00005)
    call Row(8, 2, 0.0, 6000.0, 0.0002)
    call Row(9, 2, 0.0, 6000.0, 0.001)
    call Row(10, 2, 0.0, 6000.0, 0.005)
    call Row(11, 1, 0.0, 12000.0, 0.0002)
    call Row(12, 1, 1000.0, 6000.0, 0.0002)
    call Row(13, 2, 0.0, 12000.0, 0.0002)
    call Row(14, 2, 1000.0, 6000.0, 0.0002)
    call Camera()
    call TimerStart(CreateTimer(), 0.5, false, function Camera)
    call TimerStart(CreateTimer(), 2.0, false, function Ready)
    call TimerStart(CreateTimer(), 5.0, false, function NextScene)
    call TimerStart(CreateTimer(), 7.0, false, function NextScene)
    call TimerStart(CreateTimer(), 9.0, false, function NextScene)
    call TimerStart(CreateTimer(), 11.0, false, function NextScene)
    call TimerStart(CreateTimer(), 13.0, false, function NextScene)
    call TimerStart(CreateTimer(), 15.0, false, function NextScene)
    call TimerStart(CreateTimer(), 17.0, false, function NextScene)
    call TimerStart(CreateTimer(), 19.0, false, function NextScene)
    call TimerStart(CreateTimer(), 21.0, false, function NextScene)
    call TimerStart(CreateTimer(), 23.0, false, function NextScene)
    call TimerStart(CreateTimer(), 25.0, false, function NextScene)
    call TimerStart(CreateTimer(), 27.0, false, function NextScene)
    call TimerStart(CreateTimer(), 29.0, false, function NextScene)
    call TimerStart(CreateTimer(), 31.0, false, function NextScene)
    call TimerStart(CreateTimer(), 34.0, false, function Done)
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

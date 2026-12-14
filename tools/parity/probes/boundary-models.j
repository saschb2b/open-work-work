//===========================================================================
// PROBE (#1766): which models 1.29.2 draws black outside the playable area (MiscData [FogOfWar] BoundaryObject=
// 255,0,0,0). Fog off, noon. At the west playable edge: trees (LTlt) of scale 1 at y=840 down to 240, at 128 inside
// and 32, 56, 60, 64, 128 outside; of scale 2 at y=2000 down to 1400, 64, 96, 112, 128 outside; of scale 0.5 at
// y=-1000 down to -1480, 16, 28, 40, 56, 64 outside. Then Footmen and Gryphon Riders asked for at 128 inside and
// 64 or 256 outside (1.29.2 moves a ground unit 48 inside the edge and a flyer onto it). Shots at y 100, 1700, -1240.
//   2  placed; the log gives each one's distance outside the edge (negative inside)
//   5  the units' distances again, then the ready file boundary-models-ready.txt
//  12  end
// Shots: STEP_SHOTS=DIR STEP_READY=boundary-models-ready.txt STEP_SECONDS=1 STEP_COUNT=3 tools/oww.py retail
// boundary-models.w3x --size 1024x768 --result boundary-models.txt
// --driver "python3 tools/parity/probes/step-shots-driver.py"
//===========================================================================
globals
    real edge = 0.0
    unit array probe
endglobals

function Tree takes real out, real y, real scale returns nothing
    call CreateDestructable('LTlt', edge - out, y, 270.0, scale, 0)
    call Preload("PR tree out=" + R2S(out) + " y=" + R2S(y) + " scale=" + R2S(scale))
endfunction

function U takes integer id, real out, real y returns unit
    local unit u = CreateUnit(Player(0), id, edge - out, y, 0.0)
    call SetUnitTimeScale(u, 0.0)
    call Preload("PR unit " + I2S(id) + " out=" + R2S(edge - GetUnitX(u)) + " y=" + R2S(y))
    return u
endfunction

function Camera takes real y returns nothing
    call SetCameraBoundsToRect(GetWorldBounds())
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 2200.0, 0.0)
    call SetCameraPosition(edge, y)
endfunction

function Look2 takes nothing returns nothing
    call Camera(1700.0)
endfunction

function Look3 takes nothing returns nothing
    call Camera(-1240.0)
endfunction

function Setup takes nothing returns nothing
    // GetPlayableMapRect comes from camera bounds this script never sets; the probe map's w3i left margin is 6 tiles.
    set edge = GetRectMinX(GetWorldBounds()) + 768.0
    call Preload("PR edge=" + R2S(edge) + " world=" + R2S(GetRectMinX(GetWorldBounds())))
    call Tree(-128.0, 840.0, 1.0)
    call Tree(32.0, 720.0, 1.0)
    call Tree(56.0, 600.0, 1.0)
    call Tree(60.0, 480.0, 1.0)
    call Tree(64.0, 360.0, 1.0)
    call Tree(128.0, 240.0, 1.0)
    call Tree(64.0, 2000.0, 2.0)
    call Tree(96.0, 1800.0, 2.0)
    call Tree(112.0, 1600.0, 2.0)
    call Tree(128.0, 1400.0, 2.0)
    call Tree(16.0, -1000.0, 0.5)
    call Tree(28.0, -1120.0, 0.5)
    call Tree(40.0, -1240.0, 0.5)
    call Tree(56.0, -1360.0, 0.5)
    call Tree(64.0, -1480.0, 0.5)
    set probe[0] = U('hfoo', -128.0, -150.0)
    set probe[1] = U('hfoo', 64.0, -270.0)
    set probe[2] = U('hfoo', 256.0, -390.0)
    set probe[3] = U('hgry', -128.0, -500.0)
    set probe[4] = U('hgry', 256.0, -620.0)
    call Camera(100.0)
endfunction

function Where takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 4
        call Preload("PR at ready " + I2S(i) + " out=" + R2S(edge - GetUnitX(probe[i])) + " y=" + R2S(GetUnitY(probe[i])))
        set i = i + 1
    endloop
endfunction

function Ready takes nothing returns nothing
    call Where()
    call Camera(100.0)
    call TimerStart(CreateTimer(), 1.5, false, function Look2)
    call TimerStart(CreateTimer(), 3.0, false, function Look3)
    call PreloadGenEnd("boundary-models-ready.txt")
endfunction

function Done takes nothing returns nothing
    call Preload("PR done")
    call PreloadGenEnd("boundary-models.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 2.0, false, function Setup)
    call TimerStart(CreateTimer(), 5.0, false, function Ready)
    call TimerStart(CreateTimer(), 12.0, false, function Done)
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

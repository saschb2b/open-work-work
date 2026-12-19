//===========================================================================
// PROBE (#2945): the shore waves of shore-waves.py's lakes, filmed. The views, in order: the beach lake from above and
// through the player's camera for 24 s each, the same with the fog of war on and off again for 12 s each, the cliff
// lake and the ponds around the depth threshold for 24 s each. shore-waves-ready.txt is written as the first view
// starts, shore-waves.txt after the last.
// How to film both games: docs/games/warcraft-3/terrain-tiles-and-water.md#shore-waves-measured
//===========================================================================
globals
    integer view = 0
endglobals

function Look takes real y, real distance, real angle returns nothing
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, distance, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, angle, 0.0)
    call SetCameraField(CAMERA_FIELD_FARZ, 6000.0, 0.0)
    call SetCameraPosition(0.0, y)
endfunction

function Show takes nothing returns nothing
    local real seconds = 24.0
    if view == 0 then
        call Look(0.0, 1900.0, 271.0)
        call PreloadGenEnd("shore-waves-ready.txt")
    elseif view == 1 then
        call Look(-500.0, 1650.0, 304.0)
    elseif view == 2 then
        call FogEnable(true)
        set seconds = 12.0
    elseif view == 3 then
        call FogEnable(false)
        set seconds = 12.0
    elseif view == 4 then
        call Look(2048.0, 1900.0, 271.0)
    elseif view == 5 then
        call Look(-2048.0, 1900.0, 271.0)
    else
        call PreloadGenEnd("shore-waves.txt")
        return
    endif
    set view = view + 1
    call TimerStart(GetExpiredTimer(), seconds, false, function Show)
endfunction

function Start takes nothing returns nothing
    call ShowInterface(false, 0.0)
    call Show()
endfunction

function main takes nothing returns nothing
    call SetDayNightModels("Environment\\DNC\\DNCLordaeron\\DNCLordaeronTerrain\\DNCLordaeronTerrain.mdl", "Environment\\DNC\\DNCLordaeron\\DNCLordaeronUnit\\DNCLordaeronUnit.mdl")
    call SetCameraBounds(-3000.0, -3000.0, 3000.0, 3000.0, -3000.0, 3000.0, 3000.0, -3000.0)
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

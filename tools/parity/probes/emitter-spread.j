//===========================================================================
// PROBE (#2942): where a PRE2 emitter sends its particles. emitter-spread.py makes the models and reads the picture.
// Three rows of six cases, 160 apart, seen from above. emitter-spread-ready.txt is written once the dots fly,
// emitter-spread.txt after SHOW seconds. The result: docs/games/warcraft-3/mdx-materials.md#line-emitters
//===========================================================================
globals
    constant integer KINDS = 18
    constant real SHOW = 16.0
endglobals

function Done takes nothing returns nothing
    call PreloadGenEnd("emitter-spread.txt")
endfunction

function Ready takes nothing returns nothing
    call PreloadGenEnd("emitter-spread-ready.txt")
endfunction

function Start takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == KINDS
        call AddSpecialEffect("spread" + I2S(i) + ".mdx", (ModuloInteger(i, 6) - 2.5) * 160.0, (1.0 - I2R(i / 6)) * 160.0)
        set i = i + 1
    endloop
    call ShowInterface(false, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1700.0, 0.0)
    call SetCameraField(CAMERA_FIELD_FARZ, 6000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
    call SetCameraPosition(0.0, 0.0)
    call TimerStart(CreateTimer(), 3.0, false, function Ready)
    call TimerStart(CreateTimer(), SHOW, false, function Done)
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

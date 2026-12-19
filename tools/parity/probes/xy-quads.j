//===========================================================================
// PROBE (#2945): how an XY quad particle is turned. xy-quads.py builds the models. Three rows of eight cases, each
// on the origin of a Footman facing 90. Seen from above, through the player's camera, and through it turned by 90
// degrees, SHOW seconds each, from 1500 away: with its OpenGL renderer 1.29.2 loses the flat ones from about 2000.
// xy-quads-ready.txt is written as the first view starts, xy-quads.txt after the last.
// The result: docs/games/warcraft-3/mdx-materials.md#flat-particles
//===========================================================================
globals
    constant integer KINDS = 24
    constant real SHOW = 8.0
    integer view = 0
endglobals

function Place takes integer kind returns nothing
    local real x = (ModuloInteger(kind, 8) - 3.5) * 190.0
    local real y = 190.0 - (kind / 8) * 190.0
    call AddSpecialEffectTarget("xy" + I2S(kind) + ".mdx", CreateUnit(Player(15), 'hfoo', x, y, 90.0), "origin")
endfunction

function Show takes nothing returns nothing
    if view == 3 then
        call PreloadGenEnd("xy-quads.txt")
        return
    endif
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1500.0, 0.0)
    call SetCameraField(CAMERA_FIELD_FARZ, 6000.0, 0.0)
    call SetCameraPosition(0.0, -80.0)
    if view == 0 then
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 271.0, 0.0)
        call PreloadGenEnd("xy-quads-ready.txt")
    else
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 304.0, 0.0)
        call SetCameraField(CAMERA_FIELD_ROTATION, 180.0 - 90.0 * (2 - view), 0.0)
    endif
    set view = view + 1
endfunction

function Start takes nothing returns nothing
    local integer kind = 0
    loop
        exitwhen kind == KINDS
        call Place(kind)
        set kind = kind + 1
    endloop
    call ShowInterface(false, 0.0)
    call TimerStart(CreateTimer(), SHOW, true, function Show)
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

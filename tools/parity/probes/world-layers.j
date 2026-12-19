//===========================================================================
// PROBE (#2942): the order in which the world view draws blended layers and particles. world-layers.py makes the
// models and reads the picture. Ten places in a row, 160 apart, seen from above. MODELS has one letter for each place:
// the number of effects there, made in their order, or U for a unit of alpha 128.
// world-layers-ready.txt is written once the ribbons cover their places, world-layers.txt after SHOW seconds.
// Set SNOW to see where the weather comes in that order.
// The result: docs/games/warcraft-3/mdx-materials.md#the-world-view
//===========================================================================
globals
    constant string MODELS = "11111111111111111111111111222222222UUUU111211111221122211112"
    constant real SHOW = 16.0
    constant boolean SNOW = false
    integer units = 0
endglobals

function UnitType takes integer i returns integer
    if i == 0 then
        return 'hfoo'
    elseif i == 1 then
        return 'hkni'
    elseif i == 2 then
        return 'hrif'
    endif
    return 'hmtm'
endfunction

function Place takes integer i returns nothing
    local real x = (ModuloInteger(i, 10) - 4.5) * 160.0
    local real y = (2.5 - I2R(i / 10)) * 160.0
    local string kind = SubString(MODELS, i, i + 1)
    local integer n = 0
    local unit u
    if kind == "U" then
        set u = CreateUnit(Player(0), UnitType(units), x, y, 0.0)
        call SetUnitVertexColor(u, 255, 255, 255, 128)
        set units = units + 1
        return
    endif
    loop
        exitwhen n == S2I(kind)
        call AddSpecialEffect("wl" + I2S(i) + "_" + I2S(n) + ".mdx", x, y)
        set n = n + 1
    endloop
endfunction

function Done takes nothing returns nothing
    call PreloadGenEnd("world-layers.txt")
endfunction

function Ready takes nothing returns nothing
    call PreloadGenEnd("world-layers-ready.txt")
endfunction

function Start takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == StringLength(MODELS)
        call Place(i)
        set i = i + 1
    endloop
    if SNOW then
        call EnableWeatherEffect(AddWeatherEffect(GetWorldBounds(), 'SNhs'), true)
    endif
    call ShowInterface(false, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1700.0, 0.0)
    call SetCameraField(CAMERA_FIELD_FARZ, 6000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
    call SetCameraPosition(0.0, 0.0)
    call TimerStart(CreateTimer(), 10.5, false, function Ready)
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

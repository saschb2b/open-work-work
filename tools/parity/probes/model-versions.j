//===========================================================================
// PROBE (#2991): which model file 1.29.2 loads for a unit type with model versions (UnitUI.slk fileVerFlags, the Object
// Editor's uver: 1 Reign of Chaos, 2 The Frozen Throne). model-versions.py makes the map and its custom types.
// The record of Preload holds the files the engine loads between the calls, so the lines after "PR make N" are that
// type's. A grid of all of them stands before the camera; each is selected for a second, which shows its portrait. The
// Murloc Huntsman (nmrr) only speaks in a cinematic scene at the end.
// model-versions-ready.txt is written when all stand, model-versions.txt at the end.
// The result: docs/games/warcraft-3/unit-model-versions.md
//===========================================================================
globals
    integer array kinds
    unit array units
    integer count = 0
    integer shown = 0
endglobals

function Add takes integer id returns nothing
    set kinds[count] = id
    set count = count + 1
endfunction

function Next takes nothing returns nothing
    if shown == count then
        call Preload("PR scene")
        call SetCinematicScene('nmrr', GetPlayerColor(Player(0)), "Speaker", "Text", 5.0, 5.0)
        call CinematicModeBJ(true, GetPlayersAll())
        set shown = shown + 1
        return
    elseif shown > count then
        call PreloadGenEnd("model-versions.txt")
        call PauseTimer(GetExpiredTimer())
        return
    endif
    call ClearSelection()
    call SelectUnit(units[shown], true)
    call Preload("PR select " + I2S(shown) + " " + GetUnitName(units[shown]))
    set shown = shown + 1
endfunction

function Show takes nothing returns nothing
    call PreloadGenEnd("model-versions-ready.txt")
    call TimerStart(CreateTimer(), 1.0, true, function Next)
endfunction

function Make takes nothing returns nothing
    local integer i = shown
    if i == count then
        set shown = 0
        call PauseTimer(GetExpiredTimer())
        call TimerStart(CreateTimer(), 3.0, false, function Show)
        return
    endif
    call Preload("PR make " + I2S(i) + " " + GetObjectName(kinds[i]))
    set units[i] = CreateUnit(Player(0), kinds[i], ModuloInteger(i, 8) * 230.0 - 800.0, 560.0 - (i / 8) * 260.0, 270.0)
    call SetUnitAcquireRange(units[i], 0.0)
    call Preload("PR made " + I2S(i) + " " + GetUnitName(units[i]))
    set shown = i + 1
endfunction

function Setup takes nothing returns nothing
    call Preload("PR version " + I2S(GetHandleId(VersionGet())))
    call Add('hgyr')
    call Add('hmpr')
    call Add('hmtt')
    call Add('hrtt')
    call Add('hsor')
    call Add('ocat')
    call Add('ohun')
    call Add('otbk')
    call Add('ebal')
    call Add('Ulic')
    call Add('nfel')
    call Add('nmfs')
    call Add('nmmu')
    call Add('nmpg')
    call Add('nmrl')
    call Add('nmrm')
    call Add('Uktl')
    call Add('ncat')
    call Add('h000')
    call Add('h001')
    call Add('h002')
    call Add('h003')
    call Add('h004')
    call Add('h005')
    call Add('h006')
    call Add('h007')
    call Add('h008')
    call Add('h009')
    call Add('h00A')
    call Add('h00B')
    call Add('h00C')
    call SetCameraPosition(0.0, 50.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1900.0, 0.0)
    call TimerStart(CreateTimer(), 0.2, true, function Make)
endfunction

function main takes nothing returns nothing
    call SetCameraBounds(-3328.0, -3584.0, 3328.0, 3072.0, -3328.0, 3072.0, 3328.0, -3584.0)
    call SetDayNightModels("Environment\\DNC\\DNCLordaeron\\DNCLordaeronTerrain\\DNCLordaeronTerrain.mdl", "Environment\\DNC\\DNCLordaeron\\DNCLordaeronUnit\\DNCLordaeronUnit.mdl")
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 1.0, false, function Setup)
endfunction

function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerStartLocation(Player(1), 0)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerController(Player(1), MAP_CONTROL_NONE)
    call SetPlayerTeam(Player(1), 1)
endfunction

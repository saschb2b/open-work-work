// The colour a cine filter draws at each time of day (#1005): an opaque white filter on White_mask.blp with
// Lordaeron's day/night models, at midnight, then noon (5 s), 18:00 (7 s) and 21:00 (9 s). Writes tint-ready.txt at 2 s
// for step-shots-driver.py (STEP_SECONDS=2 STEP_COUNT=4: its shots land near 4, 6, 8 and 10 s) and tint-done.txt at
// 12 s.
// docs/games/warcraft-3/cine-filter.md has the commands and what 1.29.2 drew.
globals
endglobals

function Write takes string name returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload(name)
    call PreloadGenEnd(name)
endfunction

function WhiteFilter takes nothing returns nothing
    call SetCineFilterTexture("ReplaceableTextures\\CameraMasks\\White_mask.blp")
    call SetCineFilterBlendMode(BLEND_MODE_BLEND)
    call SetCineFilterTexMapFlags(TEXMAP_FLAG_NONE)
    call SetCineFilterStartUV(0, 0, 1, 1)
    call SetCineFilterEndUV(0, 0, 1, 1)
    call SetCineFilterStartColor(255, 255, 255, 255)
    call SetCineFilterEndColor(255, 255, 255, 255)
    call SetCineFilterDuration(0.0)
    call DisplayCineFilter(true)
endfunction

function Noon takes nothing returns nothing
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
endfunction

function Dusk takes nothing returns nothing
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 18.0)
endfunction

function Night takes nothing returns nothing
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 21.0)
endfunction

function Ready takes nothing returns nothing
    call Write("tint-ready.txt")
endfunction

function Done takes nothing returns nothing
    call Write("tint-done.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call SetDayNightModels("Environment\\DNC\\DNCLordaeron\\DNCLordaeronTerrain\\DNCLordaeronTerrain.mdl", "Environment\\DNC\\DNCLordaeron\\DNCLordaeronUnit\\DNCLordaeronUnit.mdl")
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 1.0, false, function WhiteFilter)
    call TimerStart(CreateTimer(), 2.0, false, function Ready)
    call TimerStart(CreateTimer(), 5.0, false, function Noon)
    call TimerStart(CreateTimer(), 7.0, false, function Dusk)
    call TimerStart(CreateTimer(), 9.0, false, function Night)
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

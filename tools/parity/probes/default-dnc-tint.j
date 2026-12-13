// Which day/night light 1.29.2 uses when a map's script never calls SetDayNightModels (#1041): an opaque white cine
// filter, lit as flat ground under the terrain DNC light (docs/games/warcraft-3/cine-filter.md), at midnight until
// 30 s and at noon from 30 s to 60 s. Pack it onto a map whose tileset is not Lordaeron and whose w3i light setting is
// the tileset's (DotA's Felwood terrain) and shoot once in each half; compare with the same probe given
// SetDayNightModels of Lordaeron and of the tileset. Writes dnc-done.txt at 60 s.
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

function Done takes nothing returns nothing
    call Write("dnc-done.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 1.0, false, function WhiteFilter)
    call TimerStart(CreateTimer(), 30.0, false, function Noon)
    call TimerStart(CreateTimer(), 60.0, false, function Done)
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

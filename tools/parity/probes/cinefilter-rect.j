// The rectangle a cine filter covers (#949): an opaque red filter on White_mask.blp, UV 0..1, so a screenshot shows
// the filter's rectangle as pure red. Writes cine-ready.txt at 2 s (step-shots-driver.py shoots after it) and
// cine-done.txt at 10 s.
globals
endglobals

function Write takes string name returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload(name)
    call PreloadGenEnd(name)
endfunction

function RedFilter takes nothing returns nothing
    call SetCineFilterTexture("ReplaceableTextures\\CameraMasks\\White_mask.blp")
    call SetCineFilterBlendMode(BLEND_MODE_BLEND)
    call SetCineFilterTexMapFlags(TEXMAP_FLAG_NONE)
    call SetCineFilterStartUV(0, 0, 1, 1)
    call SetCineFilterEndUV(0, 0, 1, 1)
    call SetCineFilterStartColor(255, 0, 0, 255)
    call SetCineFilterEndColor(255, 0, 0, 255)
    call SetCineFilterDuration(0.0)
    call DisplayCineFilter(true)
endfunction

function Ready takes nothing returns nothing
    call Write("cine-ready.txt")
endfunction

function Done takes nothing returns nothing
    call Write("cine-done.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call TimerStart(CreateTimer(), 1.0, false, function RedFilter)
    call TimerStart(CreateTimer(), 2.0, false, function Ready)
    call TimerStart(CreateTimer(), 10.0, false, function Done)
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

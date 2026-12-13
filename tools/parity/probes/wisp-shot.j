// Two Wisps and a Footman at night on flat ground, camera close over them, for a before/after/retail picture of
// #940. Writes wisp-ready.txt one second in (step-shots-driver.py shoots after it) and wisp-done.txt at 12 s.
globals
endglobals

function Ready takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("ready")
    call PreloadGenEnd("wisp-ready.txt")
endfunction

function Done takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("done")
    call PreloadGenEnd("wisp-done.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
    call SuspendTimeOfDay(true)
    call CreateUnit(Player(0), 'hfoo', -160.0, 0.0, 270.0)
    call CreateUnit(Player(0), 'ewsp', 0.0, 0.0, 270.0)
    call CreateUnit(Player(0), 'ewsp', 160.0, 0.0, 270.0)
    call SetCameraPosition(0.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 900.0, 0.0)
    call TimerStart(CreateTimer(), 1.0, false, function Ready)
    call TimerStart(CreateTimer(), 12.0, false, function Done)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_NIGHTELF)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction

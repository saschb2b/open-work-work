// #1453: a Tavern of Neutral Passive (colour 27, black) beside one of Player 0 (red), with the camera on them, to
// compare the team-colour roof with 1.29.2. tavern.txt is written 6 s in.
//   maptool -newmap -data War3.mpq -data War3x.mpq -data War3xLocal.mpq -save new.w3x
//   maptool -script new.w3x -data War3.mpq -data War3x.mpq -j tavern-team-color.j -save tavern.w3x
//   tools/oww.py retail tavern.w3x --size 1280x720 --do "wait 30; shot tavern"
//   tools/oww.py shot tavern.w3x --size 1280x720 --frame 900
// Results: docs/games/warcraft-3/team-colors.md (Neutral Passive buildings).
function Done takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("TAVERN done")
    call PreloadGenEnd("tavern.txt")
endfunction
function Start takes nothing returns nothing
    call SetCameraPosition(0, 0)
    call TimerStart(CreateTimer(), 5, false, function Done)
endfunction
function main takes nothing returns nothing
    call FogEnable(false)
    call FogMaskEnable(false)
    call CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ntav', -320, 64, 270)
    call CreateUnit(Player(0), 'ntav', 320, 64, 270)
    call InitBlizzard()
    call TimerStart(CreateTimer(), 0.5, false, function Start)
endfunction
function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, -2048.0, 2048.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction

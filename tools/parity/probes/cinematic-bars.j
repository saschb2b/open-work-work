//===========================================================================
// PROBE (#2978): the cinematic bars and other bordered frames. The views, 6 s each: the bars alone, the bars with a
// speaker's scene, the normal interface with a leaderboard and a multiboard, then a script dialog.
// cinematic-bars-ready.txt is written as the first view starts, cinematic-bars.txt after the last.
// How to shoot both games: docs/games/warcraft-3/cinematics.md#cinematic-bars
//===========================================================================
globals
    integer view = 0
    unit speaker = null
    leaderboard scores = null
    multiboard table = null
    dialog question = null
endglobals

function Boards takes nothing returns nothing
    set scores = CreateLeaderboard()
    call LeaderboardSetLabel(scores, "Scores")
    call PlayerSetLeaderboard(Player(0), scores)
    call LeaderboardAddItem(scores, "Player one", 12, Player(0))
    call LeaderboardSetSizeByItemCount(scores, 1)
    call LeaderboardDisplay(scores, true)
    set table = CreateMultiboard()
    call MultiboardSetRowCount(table, 4)
    call MultiboardSetColumnCount(table, 2)
    call MultiboardSetTitleText(table, "Table")
    call MultiboardSetItemsValue(table, "cell")
    call MultiboardSetItemsStyle(table, true, false)
    call MultiboardDisplay(table, true)
    call MultiboardMinimize(table, false)
endfunction

function Show takes nothing returns nothing
    if view == 0 then
        call ShowInterface(false, 0.0)
        call PreloadGenEnd("cinematic-bars-ready.txt")
    elseif view == 1 then
        call SetCinematicScene(GetUnitTypeId(speaker), PLAYER_COLOR_RED, "Footman", "One line of text.", 6.0, 0.0)
    elseif view == 2 then
        call EndCinematicScene()
        call ShowInterface(true, 0.0)
        call Boards()
    elseif view == 3 then
        set question = DialogCreate()
        call DialogSetMessage(question, "A question")
        call DialogAddButton(question, "Yes", 0)
        call DialogAddButton(question, "No", 0)
        call DialogDisplay(Player(0), question, true)
        call PreloadGenEnd("cinematic-bars.txt")
        return
    endif
    set view = view + 1
    call TimerStart(GetExpiredTimer(), 6.0, false, function Show)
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
    set speaker = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 270.0)
    call SetCameraPosition(0.0, 0.0)
    call TimerStart(CreateTimer(), 2.0, false, function Show)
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

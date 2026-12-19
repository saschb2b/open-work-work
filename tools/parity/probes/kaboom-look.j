//===========================================================================
// PROBE (issue #2915): the death a Goblin Sapper and a Clockwerk Goblin play, at 3.0 s of the game time the text shows.
// Front row: killed. Back row: Kaboom! ordered at an own Grunt and at a Neutral Passive one. South: a Sapper for a click.
//===========================================================================
globals
    real clock = 0.0
    texttag tag = null
    unit array who
    boolean array gone
    boolean sent = false
endglobals

function Put takes integer i, integer id, integer p, real x, real y returns nothing
    set who[i] = CreateUnit(Player(p), id, x, y, 270.0)
    call SetUnitX(who[i], x)
    call SetUnitY(who[i], y)
endfunction

function Tick takes nothing returns nothing
    local integer i = 0
    set clock = clock + 0.05
    call SetTextTagText(tag, R2S(clock), 0.03)
    if clock >= 3.0 and not sent then
        set sent = true
        call KillUnit(who[0])
        call KillUnit(who[1])
        call IssueTargetOrder(who[2], "selfdestruct", who[3])
        call IssueTargetOrder(who[4], "selfdestruct", who[5])
    endif
    loop
        exitwhen i > 6
        if not gone[i] and GetWidgetLife(who[i]) < 0.5 then
            set gone[i] = true
            call Preload("PR dead " + I2S(i) + " at " + R2S(clock) + " x " + R2S(GetUnitX(who[i])) + " y " + R2S(GetUnitY(who[i])))
            call PreloadGenEnd("kaboom-look.txt")
        endif
        set i = i + 1
    endloop
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SuspendTimeOfDay(true)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call Put(0, 'ngsp', 0, -500.0, 0.0)
    call Put(1, 'ncgb', 0, 300.0, 0.0)
    call Put(2, 'ngsp', 0, -500.0, 500.0)
    call Put(3, 'ogru', 0, -440.0, 500.0)
    call Put(4, 'ncgb', 0, 300.0, 500.0)
    call Put(5, 'ogru', PLAYER_NEUTRAL_PASSIVE, 360.0, 500.0)
    call Put(6, 'ngsp', 0, -100.0, -150.0)
    call SelectUnit(who[6], true)
    set tag = CreateTextTag()
    call SetTextTagPos(tag, -850.0, 450.0, 0.0)
    call SetTextTagVisibility(tag, true)
    call SetCameraPosition(0.0, 150.0)
    call TimerStart(CreateTimer(), 0.05, true, function Tick)
endfunction

function config takes nothing returns nothing
    call SetPlayers(3)
    call SetTeams(3)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call DefineStartLocation(1, 0.0, 0.0)
    call DefineStartLocation(2, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call SetPlayerStartLocation(Player(1), 1)
    call SetPlayerColor(Player(1), ConvertPlayerColor(1))
    call SetPlayerRacePreference(Player(1), RACE_PREF_ORC)
    call SetPlayerController(Player(1), MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(1), 1)
    call SetPlayerStartLocation(Player(2), 2)
    call SetPlayerColor(Player(2), ConvertPlayerColor(2))
    call SetPlayerRacePreference(Player(2), RACE_PREF_ORC)
    call SetPlayerController(Player(2), MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(2), 2)
    call InitGenericPlayerSlots()
endfunction

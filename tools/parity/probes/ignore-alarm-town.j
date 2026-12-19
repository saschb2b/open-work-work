//===========================================================================
// PROBE (#2868): UnitIgnoreAlarm on a building. World Editor's action for it says "This only affects buildings".
// Run with: tools/oww.py retail MAP --result ignore-alarm-town.txt, the map with ignore-alarm-town.ai imported as
// Scripts\ignore-alarm-town.ai. Player 1 is a computer player that runs it. One scene each 16 s: a Mortar Team of
// Player 0 at x -1000 shells a victim of Player 1 at x 0; three Grunts of Player 1 stand at x 1500, out of every call
// for help. Scenes: 0 an Orc Burrow, 1 the Burrow ignores the alarm, 2 a Grunt, 3 the Grunt ignores the alarm. The log
// gives TownThreatened (through the player's name), the victim's life and one far Grunt's order and x each second.
// The Mortar Team is gone from second 8 on, so the lines after that show how long the town stays threatened.
//===========================================================================
globals
    integer it_scene = 0
    integer it_tick = 0
    unit it_gun = null
    unit it_victim = null
    unit array it_far
endglobals

function IT_Begin takes nothing returns nothing
    local integer i = 0
    if it_scene < 2 then
        set it_victim = CreateUnit(Player(1), 'otrb', 0.0, 0.0, 270.0)
    else
        set it_victim = CreateUnit(Player(1), 'ogru', 0.0, 0.0, 180.0)
    endif
    call SetUnitState(it_victim, UNIT_STATE_MAX_LIFE, 5000.0)
    call SetUnitState(it_victim, UNIT_STATE_LIFE, 5000.0)
    call UnitIgnoreAlarm(it_victim, it_scene == 1 or it_scene == 3)
    loop
        exitwhen i == 3
        set it_far[i] = CreateUnit(Player(1), 'ogru', 1500.0, 1400.0 + 100.0 * I2R(i), 180.0)
        set i = i + 1
    endloop
    set it_gun = CreateUnit(Player(0), 'hmtm', -1000.0, 0.0, 0.0)
    call IssueTargetOrder(it_gun, "attack", it_victim)
endfunction

function IT_Tick takes nothing returns nothing
    local integer i = 0
    if it_tick == 0 then
        call IT_Begin()
    elseif it_tick == 8 then
        call RemoveUnit(it_gun)
    elseif it_tick == 15 then
        call RemoveUnit(it_victim)
        loop
            exitwhen i == 3
            call RemoveUnit(it_far[i])
            set i = i + 1
        endloop
        set it_scene = it_scene + 1
        if it_scene == 4 then
            call PauseTimer(GetExpiredTimer())
            call PreloadGenEnd("ignore-alarm-town.txt")
        endif
    endif
    if it_tick < 15 then
        call Preload("IT " + I2S(it_scene) + " t " + I2S(it_tick) + " " + GetPlayerName(Player(1)) + " victim life " + R2S(GetWidgetLife(it_victim)) + " far " + I2S(GetUnitCurrentOrder(it_far[1])) + " " + R2S(GetUnitX(it_far[1])) + " " + R2S(GetUnitY(it_far[1])))
    endif
    set it_tick = it_tick + 1
    if it_tick == 16 then
        set it_tick = 0
    endif
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, false)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, false)
    call SetCameraPosition(0.0, 0.0)
    call StartCampaignAI(Player(1), "Scripts\\ignore-alarm-town.ai")
    call TimerStart(CreateTimer(), 1.0, true, function IT_Tick)
endfunction

function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call DefineStartLocation(1, 512.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerStartLocation(Player(1), 1)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerColor(Player(1), ConvertPlayerColor(1))
    call SetPlayerRacePreference(Player(0), RACE_PREF_NIGHTELF)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerController(Player(1), MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerTeam(Player(1), 1)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call SetPlayerSlotAvailable(Player(1), MAP_CONTROL_COMPUTER)
    call InitGenericPlayerSlots()
endfunction

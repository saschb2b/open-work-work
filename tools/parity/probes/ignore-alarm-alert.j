//===========================================================================
// PROBE (#2868): whether UnitIgnoreAlarm silences the owner's own attack alert. The camera stays in the south-west.
// Each 8 s step a Mortar Team of Player 1 shells one unit of Player 0 (blue) far from it: 0 a Farm, 1 a Farm that
// ignores the alarm, 2 a Footman, 3 a Footman that does, then the same four again. The step's shot shows the red ping.
// The map needs [Misc] AttackNotifyDelay=1 so that no step waits for the one before it.
// Shots: STEP_SHOTS=DIR STEP_READY=attack-alert-ready.txt STEP_SECONDS=8 STEP_COUNT=8 tools/oww.py retail MAP
// --fullscreen --size 800x600 --timeout 400 --result attack-alert-range.txt
// --driver "python3 tools/parity/probes/step-shots-driver.py"
//===========================================================================
globals
    integer il_i = 0
    unit il_gun = null
    unit il_victim = null
endglobals

function IL_Bool takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function IL_Step takes nothing returns nothing
    local integer kind = il_i - (il_i / 4) * 4
    local string s
    call RemoveUnit(il_gun)
    call RemoveUnit(il_victim)
    if il_i == 0 then
        call PreloadGenEnd("attack-alert-ready.txt")
        call PreloadGenClear()
        call PreloadGenStart()
    endif
    if il_i >= 8 then
        call PauseTimer(GetExpiredTimer())
        call PreloadGenEnd("attack-alert-range.txt")
        return
    endif
    if kind < 2 then
        set il_victim = CreateUnit(Player(0), 'hhou', 1500.0, 1500.0, 270.0)
    else
        set il_victim = CreateUnit(Player(0), 'hfoo', 1500.0, 1500.0, 270.0)
        call PauseUnit(il_victim, true)
    endif
    set s = IL_Bool(UnitIgnoreAlarm(il_victim, kind == 1 or kind == 3))
    set il_gun = CreateUnit(Player(1), 'hmtm', 700.0, 1500.0, 0.0)
    call IssueTargetOrder(il_gun, "attack", il_victim)
    call Preload("AA " + I2S(il_i) + " kind " + I2S(kind) + " returned " + s + " toggled " + IL_Bool(UnitIgnoreAlarmToggled(il_victim)))
    set il_i = il_i + 1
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
    call SetPlayerColor(Player(0), PLAYER_COLOR_BLUE)
    call SetPlayerColor(Player(1), PLAYER_COLOR_BROWN)
    call SetCameraPosition(-2000.0, -2000.0)
    call TimerStart(CreateTimer(), 8.0, true, function IL_Step)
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

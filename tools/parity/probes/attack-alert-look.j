//===========================================================================
// PROBE (#2867): both silent distances of an attack alert with real attacks, to look at. The camera stays at (0, 0).
// Step 0: a Grunt of Player 1 attacks a paused Footman of Player 0 (blue) 1100 north-east, off the stock range of 1250.
// Step 1: two Grunts attack a Footman and a Farm 300 apart, far in the south-west, in the same instant. Each step lasts
// 14 s and its attack starts 5 s in. The map needs [Misc] AttackNotifyDelay=4, so that step 1 waits for nothing.
// Shots: STEP_SHOTS=DIR STEP_READY=attack-alert-ready.txt STEP_SECONDS=14 STEP_COUNT=2 tools/oww.py retail MAP
// --fullscreen --size 800x600 --timeout 400 --result attack-alert-range.txt
// --driver "python3 tools/parity/probes/step-shots-driver.py"
//===========================================================================
globals
    integer al_i = 0
    unit array al_u
endglobals

function AL_Make takes integer i, integer p, integer id, real x, real y returns nothing
    set al_u[i] = CreateUnit(Player(p), id, x, y, 270.0)
    call PauseUnit(al_u[i], true)
endfunction

function AL_Attack takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 2
        if al_u[i + 2] != null then
            call PauseUnit(al_u[i + 2], false)
            call IssueTargetOrder(al_u[i + 2], "attack", al_u[i])
        endif
        set i = i + 1
    endloop
    call DestroyTimer(GetExpiredTimer())
endfunction

function AL_Step takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 4
        call RemoveUnit(al_u[i])
        set al_u[i] = null
        set i = i + 1
    endloop
    if al_i == 0 then
        call PreloadGenEnd("attack-alert-ready.txt")
        call PreloadGenClear()
        call PreloadGenStart()
        call AL_Make(0, 0, 'hfoo', 778.0, 778.0)
        call AL_Make(2, 1, 'ogru', 868.0, 778.0)
    elseif al_i == 1 then
        call AL_Make(0, 0, 'hfoo', -2000.0, -2000.0)
        call AL_Make(1, 0, 'hhou', -1700.0, -2000.0)
        call AL_Make(2, 1, 'ogru', -2090.0, -2000.0)
        call AL_Make(3, 1, 'ogru', -1700.0, -2130.0)
    else
        call PauseTimer(GetExpiredTimer())
        call PreloadGenEnd("attack-alert-range.txt")
        return
    endif
    set al_i = al_i + 1
    call TimerStart(CreateTimer(), 5.0, false, function AL_Attack)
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
    call SetCameraBounds(-3328.0, -3328.0, -3328.0, 3328.0, 3328.0, 3328.0, 3328.0, -3328.0)
    call SetCameraPosition(0.0, 0.0)
    call TimerStart(CreateTimer(), 14.0, true, function AL_Step)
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

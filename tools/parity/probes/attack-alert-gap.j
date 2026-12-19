//===========================================================================
// PROBE (#2867): what AttackNotifyRange is the distance to. The camera stays in the south-west, far from everything.
// Each 8 s step damages one unit of Player 0 at a fixed point, and 1.5 s later another one ag_gap away from it. The
// step's shot comes 4 s after the first hit: the first alert's ping (2.95 s) is gone then, so a red ping on the
// minimap is the second one's. The map needs [Misc] AttackNotifyDelay=4, whose wait of 5 s covers the second hit and
// ends before the next step. Kinds: 0 a Footman, then a Farm; 1 a Farm, then a Footman; 2 two Footmen. ag_only at a
// kind runs that kind alone, one step per gap (700 on, 8 apart, 14 gaps narrow the silent distance down).
// Shots: STEP_SHOTS=DIR STEP_READY=attack-alert-ready.txt STEP_SECONDS=8 STEP_COUNT=24 tools/oww.py retail MAP
// --fullscreen --size 800x600 --timeout 400 --result attack-alert-range.txt
// --driver "python3 tools/parity/probes/step-shots-driver.py"
//===========================================================================
globals
    real ag_from = 200.0
    real ag_step = 200.0
    integer ag_gaps = 8
    integer ag_only = -1
    integer ag_i = 0
    unit ag_foe = null
    unit ag_one = null
    unit ag_two = null
endglobals

function AG_Log takes string s returns nothing
    call Preload("AA " + I2S(ag_i) + " " + s)
endfunction

function AG_Make takes boolean farm, real x returns unit
    local unit u
    if farm then
        set u = CreateUnit(Player(0), 'hhou', x, 2000.0, 270.0)
    else
        set u = CreateUnit(Player(0), 'hfoo', x, 2000.0, 270.0)
        call SetUnitX(u, x)
        call SetUnitY(u, 2000.0)
        call PauseUnit(u, true)
    endif
    return u
endfunction

function AG_Hit takes unit u returns nothing
    call UnitDamageTarget(ag_foe, u, 5.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
endfunction

function AG_Second takes nothing returns nothing
    call AG_Hit(ag_two)
    call DestroyTimer(GetExpiredTimer())
    set ag_i = ag_i + 1
endfunction

function AG_Step takes nothing returns nothing
    local integer kind = ag_i - (ag_i / 3) * 3
    local real gap = ag_from + ag_step * I2R(ag_i / 3)
    local integer steps = ag_gaps * 3
    if ag_only >= 0 then
        set kind = ag_only
        set gap = ag_from + ag_step * I2R(ag_i)
        set steps = ag_gaps
    endif
    call RemoveUnit(ag_one)
    call RemoveUnit(ag_two)
    if ag_i == 0 then
        call PreloadGenEnd("attack-alert-ready.txt")
        call PreloadGenClear()
        call PreloadGenStart()
    endif
    if ag_i >= steps then
        call PauseTimer(GetExpiredTimer())
        call PreloadGenEnd("attack-alert-range.txt")
        return
    endif
    set ag_one = AG_Make(kind == 1, -1400.0)
    set ag_two = AG_Make(kind == 0, -1400.0 + gap)
    call AG_Log(I2S(kind) + " gap " + R2S(GetUnitX(ag_two) - GetUnitX(ag_one)) + " " + R2S(GetUnitY(ag_two) - GetUnitY(ag_one)))
    call AG_Hit(ag_one)
    call TimerStart(CreateTimer(), 1.5, false, function AG_Second)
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
    set ag_foe = CreateUnit(Player(1), 'ogru', 2500.0, -2500.0, 270.0)
    call PauseUnit(ag_foe, true)
    call SetCameraPosition(-2000.0, -2000.0)
    call TimerStart(CreateTimer(), 8.0, true, function AG_Step)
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

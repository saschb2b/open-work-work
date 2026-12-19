//===========================================================================
// PROBE (#2867): how long, and how near, an alert silences an attack of another kind. The camera stays in the
// south-west. Each 14 s step damages one unit of Player 0 (blue) and, an_wait later, another one an_gap east of it,
// always 5.3 s into the step. The step's shot comes 1.7 s after the second hit, when the first ping (2.95 s) is gone: a
// red ping then is the second one's. Rows 0 to 5 vary the wait between a Footman and a Farm 250 away; rows 6 to 10 the
// distance to a second Footman after a Farm, rows 11 to 15 to a second Farm after a Footman, both 1.5 s later. The map
// needs [Misc] AttackNotifyDelay=4. With AttackNotifyDelay=10 rows 0 to 5 tell whether the time follows that key.
// Shots: STEP_SHOTS=DIR STEP_READY=attack-alert-ready.txt STEP_SECONDS=14 STEP_COUNT=17 tools/oww.py retail MAP
// --fullscreen --size 800x600 --timeout 400 --result attack-alert-range.txt
// --driver "python3 tools/parity/probes/step-shots-driver.py"
//===========================================================================
globals
    integer an_rows = 16
    integer an_i = 0
    real array an_wait
    real array an_gap
    boolean array an_farm
    unit an_foe = null
    unit an_one = null
    unit an_two = null
endglobals

function AN_Row takes integer i, real wait, real gap, boolean farm returns nothing
    set an_wait[i] = wait
    set an_gap[i] = gap
    set an_farm[i] = farm
endfunction

function AN_Make takes boolean farm, real x returns unit
    local integer id = 'hfoo'
    local unit u
    if farm then
        set id = 'hhou'
    endif
    set u = CreateUnit(Player(0), id, x, 1500.0, 270.0)
    call SetUnitX(u, x)
    call SetUnitY(u, 1500.0)
    call PauseUnit(u, true)
    return u
endfunction

function AN_Hit takes unit u returns nothing
    call UnitDamageTarget(an_foe, u, 5.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    call DestroyTimer(GetExpiredTimer())
endfunction

function AN_First takes nothing returns nothing
    call AN_Hit(an_one)
endfunction

function AN_Second takes nothing returns nothing
    call AN_Hit(an_two)
    set an_i = an_i + 1
endfunction

function AN_Step takes nothing returns nothing
    call RemoveUnit(an_one)
    call RemoveUnit(an_two)
    if an_i == 0 then
        call PreloadGenEnd("attack-alert-ready.txt")
        call PreloadGenClear()
        call PreloadGenStart()
    endif
    if an_i >= an_rows then
        call PauseTimer(GetExpiredTimer())
        call PreloadGenEnd("attack-alert-range.txt")
        return
    endif
    set an_one = AN_Make(not an_farm[an_i], 1000.0)
    set an_two = AN_Make(an_farm[an_i], 1000.0 + an_gap[an_i])
    call Preload("AA " + I2S(an_i) + " " + GetUnitName(an_two) + " wait " + R2S(an_wait[an_i]) + " gap " + R2S(GetUnitX(an_two) - GetUnitX(an_one)) + " " + R2S(GetUnitY(an_two) - GetUnitY(an_one)))
    call TimerStart(CreateTimer(), 5.3 - an_wait[an_i], false, function AN_First)
    call TimerStart(CreateTimer(), 5.3, false, function AN_Second)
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
    set an_foe = CreateUnit(Player(1), 'ogru', 2500.0, -2500.0, 270.0)
    call PauseUnit(an_foe, true)
    call SetCameraPosition(-2000.0, -2000.0)
    call AN_Row(0, 1.5, 250.0, true)
    call AN_Row(1, 1.75, 250.0, true)
    call AN_Row(2, 2.0, 250.0, true)
    call AN_Row(3, 2.25, 250.0, true)
    call AN_Row(4, 2.5, 250.0, true)
    call AN_Row(5, 2.75, 250.0, true)
    call AN_Row(6, 1.5, 600.0, false)
    call AN_Row(7, 1.5, 624.0, false)
    call AN_Row(8, 1.5, 628.0, false)
    call AN_Row(9, 1.5, 634.0, false)
    call AN_Row(10, 1.5, 638.0, false)
    call AN_Row(11, 1.5, 640.0, true)
    call AN_Row(12, 1.5, 664.0, true)
    call AN_Row(13, 1.5, 670.0, true)
    call AN_Row(14, 1.5, 674.0, true)
    call AN_Row(15, 1.5, 680.0, true)
    call TimerStart(CreateTimer(), 14.0, true, function AN_Step)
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

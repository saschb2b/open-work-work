//===========================================================================
// PROBE (#2867): whether the silent distance round the view counts a unit's collision size. The camera stays at (0, 0).
// One step each 3.5 s damages one victim of Player 0 (blue) straight to the east: a Peasant (collision 16), a Footman
// (31), a Farm (72) and an Ancient Protector (144), as_steps distances each, as_step apart, centred on as_base plus the
// unit's collision. The log gives the actual place. The map needs [Misc] AttackNotifyDelay=1.
// Shots: STEP_SHOTS=DIR STEP_READY=attack-alert-ready.txt STEP_SECONDS=3.5 STEP_COUNT=28 tools/oww.py retail MAP
// --fullscreen --size 800x600 --timeout 400 --result attack-alert-range.txt
// --driver "python3 tools/parity/probes/step-shots-driver.py"
//===========================================================================
globals
    real as_base = 1000.0
    real as_step = 4.0
    integer as_steps = 7
    integer as_i = 0
    integer array as_id
    real array as_size
    unit as_foe = null
    unit as_victim = null
endglobals

function AS_Step takes nothing returns nothing
    local integer k = as_i / as_steps
    local real x = as_base + as_size[k] + as_step * I2R(as_i - k * as_steps - as_steps / 2)
    call RemoveUnit(as_victim)
    if as_i == 0 then
        call PreloadGenEnd("attack-alert-ready.txt")
        call PreloadGenClear()
        call PreloadGenStart()
    endif
    if k >= 4 then
        call PauseTimer(GetExpiredTimer())
        call PreloadGenEnd("attack-alert-range.txt")
        return
    endif
    set as_victim = CreateUnit(Player(0), as_id[k], x, 0.0, 270.0)
    call SetUnitX(as_victim, x)
    call SetUnitY(as_victim, 0.0)
    call PauseUnit(as_victim, true)
    call UnitDamageTarget(as_foe, as_victim, 5.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    call Preload("AA " + I2S(as_i) + " size " + R2S(as_size[k]) + " at " + R2S(GetUnitX(as_victim)) + " " + R2S(GetUnitY(as_victim)))
    set as_i = as_i + 1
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
    set as_foe = CreateUnit(Player(1), 'ogru', -3000.0, -3000.0, 270.0)
    call PauseUnit(as_foe, true)
    call SetCameraPosition(0.0, 0.0)
    set as_id[0] = 'hpea'
    set as_size[0] = 16.0
    set as_id[1] = 'hfoo'
    set as_size[1] = 31.0
    set as_id[2] = 'hhou'
    set as_size[2] = 72.0
    set as_id[3] = 'etrp'
    set as_size[3] = 144.0
    call TimerStart(CreateTimer(), 3.5, true, function AS_Step)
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

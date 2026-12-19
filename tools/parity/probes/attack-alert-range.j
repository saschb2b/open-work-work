//===========================================================================
// PROBE (#2867): how far from the view an attack alerts its owner. The camera stays at (0, 0). Player 0's Footman
// (blue) is damaged at one point after another, one each 3.5 s, by a Grunt of Player 1 that stands paused in a corner:
// aa_rings distances from aa_from on, aa_step apart, each to the east, north, south, west and north-east. A shot in the
// middle of each step shows the red ping on the minimap if the attack alerted, and the Footman if it is on the screen.
// The map needs [Misc] AttackNotifyDelay=1 so that no step waits for the one before it.
// Shots: STEP_SHOTS=DIR STEP_READY=attack-alert-ready.txt STEP_SECONDS=3.5 STEP_COUNT=40 tools/oww.py retail MAP
// --fullscreen --size 800x600 --timeout 400 --result attack-alert-range.txt
// --driver "python3 tools/parity/probes/step-shots-driver.py"
//===========================================================================
globals
    real aa_from = 960.0
    real aa_step = 20.0
    integer aa_rings = 8
    integer aa_i = 0
    unit aa_foe = null
    unit aa_foot = null
endglobals

function AA_Log takes string s returns nothing
    call Preload("AA " + I2S(aa_i) + " " + s)
endfunction

function AA_Step takes nothing returns nothing
    local real r = aa_from + aa_step * I2R(aa_i / 5)
    local integer d = aa_i - (aa_i / 5) * 5
    local real x = 0.0
    local real y = 0.0
    call RemoveUnit(aa_foot)
    if aa_i == 0 then
        call PreloadGenEnd("attack-alert-ready.txt")
        call PreloadGenClear()
        call PreloadGenStart()
    endif
    if aa_i >= aa_rings * 5 then
        call PauseTimer(GetExpiredTimer())
        call AA_Log("camera " + R2S(GetCameraTargetPositionX()) + " " + R2S(GetCameraTargetPositionY()))
        call PreloadGenEnd("attack-alert-range.txt")
        return
    endif
    if d == 0 then
        set x = r
    elseif d == 1 then
        set y = r
    elseif d == 2 then
        set y = -r
    elseif d == 3 then
        set x = -r
    else
        set x = r * 0.70711
        set y = r * 0.70711
    endif
    set aa_foot = CreateUnit(Player(0), 'hfoo', x, y, 270.0)
    call SetUnitX(aa_foot, x)
    call SetUnitY(aa_foot, y)
    call PauseUnit(aa_foot, true)
    call UnitDamageTarget(aa_foe, aa_foot, 5.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    call AA_Log(R2S(r) + " " + R2S(GetUnitX(aa_foot)) + " " + R2S(GetUnitY(aa_foot)))
    set aa_i = aa_i + 1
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
    set aa_foe = CreateUnit(Player(1), 'ogru', -3000.0, -3000.0, 270.0)
    call PauseUnit(aa_foe, true)
    call SetCameraPosition(0.0, 0.0)
    call TimerStart(CreateTimer(), 3.5, true, function AA_Step)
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

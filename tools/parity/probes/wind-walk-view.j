//===========================================================================
// PROBE (#2990): how a Blademaster looks while his Wind Walk fades, to his owner and to an enemy.
// Two rows of ten. Each casts every 2 s, 0.2 s after his neighbour on the right, and loses the Wind Walk 1 s later,
// so one picture shows five without it, three in its fade and two hidden.
//   back row: the local player's own          front row: Player(3)'s, whom the local player cannot detect
// wind-walk-view.py builds it with plain white squares for units on black ground. Results:
// docs/games/warcraft-3/invisibility.md#the-fade-before-wind-walk-hides.
//===========================================================================
globals
    constant integer COUNT = 20
    constant integer CYCLE = 100
    unit array walker
    integer ticks = 0
endglobals

function Tick takes nothing returns nothing
    local integer i = 0
    local integer at
    set ticks = ticks + 1
    loop
        exitwhen i == COUNT
        set at = ModuloInteger(ticks + ModuloInteger(i, 10) * 10, CYCLE)
        if at == 0 then
            call UnitRemoveAbility(walker[i], 'BOwk')
        elseif at == 48 then
            call UnitResetCooldown(walker[i])
            call SetUnitState(walker[i], UNIT_STATE_MANA, 300.0)
        elseif at == 50 then
            call IssueImmediateOrder(walker[i], "windwalk")
        endif
        set i = i + 1
    endloop
    if ticks == 1100 then
        call PreloadGenEnd("wind-walk-view.txt")
    endif
endfunction

function main takes nothing returns nothing
    local integer i = 0
    call SetCameraBounds(-3328.0, -3584.0, 3328.0, 3072.0, -3328.0, 3072.0, 3328.0, -3584.0)
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    loop
        exitwhen i == COUNT
        set walker[i] = CreateUnit(Player(3 * (i / 10)), 'Obla', -630.0 + 140.0 * ModuloInteger(i, 10), 250.0 - 350.0 * (i / 10), 270.0)
        call SetHeroLevel(walker[i], 6, false)
        call SelectHeroSkill(walker[i], 'AOwk')
        call UnitAddAbility(walker[i], 'Abun')
        call SetUnitAcquireRange(walker[i], 0.0)
        set i = i + 1
    endloop
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1500.0, 0.0)
    call TimerStart(CreateTimer(), 0.02, true, function Tick)
endfunction

function config takes nothing returns nothing
    call SetMapName("wind walk view")
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call DefineStartLocation(1, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerStartLocation(Player(3), 1)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerController(Player(3), MAP_CONTROL_NONE)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerTeam(Player(3), 1)
    call InitGenericPlayerSlots()
endfunction

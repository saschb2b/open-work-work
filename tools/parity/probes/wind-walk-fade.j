//===========================================================================
// PROBE (#2990): the 0.6 s (DataA) in which Wind Walk fades before it hides, in 1.29.2 and here.
// Pair N stands at y = 2900 - 200 * N: a walker of Player(0), and beside it an enemy of Player(3) who cannot detect it.
//   0 AOwk rank 1   1 rank 2   2 rank 3   3 ANwk     nothing else happens to them
//   4 cast again 8 s later, still invisible
//   5 a Footman hits it all along               6 a Rifleman shoots at it all along
//   7 to 12 a Mountain King is told to throw Storm Bolt 0.00, 0.10, 0.20, 0.30, 0.40 and 0.50 s after the cast
//  13 a Mountain King is told to 0.70 s after the cast
//  14 the walker itself is told to strike a Footman 0.10 s after the cast
//  15 to 20 an Archer (damage point 0.72 s, then its arrow flies about 0.5 s) is told to shoot 1.20, 1.00, 0.80, 0.60,
//           0.40 and 0.20 s before the cast
//  21 the walker makes Mirror Images 0.10 s after the cast
//  22 no Wind Walk: a Mountain King throws at the cast's time, and Ghost (Agho) hides the target 0.60 s on
//  23 no Wind Walk: an Archer shoots 0.60 s before it, and Ghost hides the target 0.60 s on
//  24 the walker is told to strike a Footman 0.50 s after the cast, so that its blow lands after the fade
//  25 it is told to strike a Footman 700 away 0.10 s after the cast      26 a Footman beside it 2.00 s after the cast
//  27 the walker makes Mirror Images 2.00 s after the cast, invisible
//  28 as 25 with the smart order      29 as 25 with an attack-move past the Footman      30 as 25, the Footman 1400 away
//  31 as 25, but the order is given 0.60 s before the cast
// At 4.00 s every walker casts. The log has each change of IsUnitInvisible for Player(3), each hit and its damage, and
// the order each enemy holds when its walker goes. Results: docs/games/warcraft-3/invisibility.md#the-fade-before-wind-walk-hides.
//===========================================================================
globals
    constant integer PAIRS = 32
    constant real CAST = 4.0
    unit array walker
    unit array enemy
    boolean array hidden
    integer array orders
    integer array own
    integer array walks
    real array speed
    integer ticks = 0
endglobals

function B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function Now takes nothing returns string
    return R2SW(ticks * 0.02 - CAST, 1, 2)
endfunction

function Index takes unit u returns integer
    return GetUnitUserData(u)
endfunction

function Hit takes nothing returns nothing
    call Preload("PR " + Now() + " pair " + I2S(Index(GetTriggerUnit())) + " hit " + GetUnitName(GetTriggerUnit()) + " damage " + R2SW(GetEventDamage(), 1, 1) + " by " + GetUnitName(GetEventDamageSource()) + " invisible " + B(IsUnitInvisible(GetTriggerUnit(), Player(3))))
endfunction

function Effect takes nothing returns nothing
    call Preload("PR " + Now() + " pair " + I2S(Index(GetTriggerUnit())) + " effect of " + GetObjectName(GetSpellAbilityId()))
endfunction

function Throw takes integer i returns nothing
    call Preload("PR " + Now() + " pair " + I2S(i) + " storm bolt " + B(IssueTargetOrder(enemy[i], "thunderbolt", walker[i])))
endfunction

function Shoot takes integer i returns nothing
    call UnitRemoveAbility(enemy[i], 'Abun')
    call Preload("PR " + Now() + " pair " + I2S(i) + " shoot " + B(IssueTargetOrder(enemy[i], "attack", walker[i])))
endfunction

function Strike takes integer i returns nothing
    call UnitRemoveAbility(walker[i], 'Abun')
    call Preload("PR " + Now() + " pair " + I2S(i) + " strike " + B(IssueTargetOrder(walker[i], "attack", enemy[i])))
endfunction

function Tick takes nothing returns nothing
    local integer i = 0
    local boolean now
    local integer o
    set ticks = ticks + 1
    loop
        exitwhen i == PAIRS
        if ticks == R2I(CAST * 50.0) then
            if i < 22 or i > 23 then
                call Preload("PR " + Now() + " pair " + I2S(i) + " wind walk " + B(IssueImmediateOrder(walker[i], "windwalk")))
            endif
        endif
        if i >= 7 and i <= 12 and ticks == R2I(CAST * 50.0) + (i - 7) * 5 then
            call Throw(i)
        endif
        if i >= 15 and i <= 20 and ticks == R2I(CAST * 50.0) + (i - 21) * 10 then
            call Shoot(i)
        endif
        set now = IsUnitInvisible(walker[i], Player(3))
        set o = GetUnitCurrentOrder(enemy[i])
        if now != hidden[i] then
            set hidden[i] = now
            call Preload("PR " + Now() + " pair " + I2S(i) + " invisible " + B(now) + " BOwk " + I2S(GetUnitAbilityLevel(walker[i], 'BOwk')) + " enemy order " + OrderId2String(o))
        endif
        if o != orders[i] then
            set orders[i] = o
            call Preload("PR " + Now() + " pair " + I2S(i) + " enemy order now " + OrderId2String(o))
        endif
        set o = GetUnitCurrentOrder(walker[i])
        if o != own[i] then
            set own[i] = o
            call Preload("PR " + Now() + " pair " + I2S(i) + " walker order now " + OrderId2String(o) + " at " + R2S(GetUnitX(walker[i])))
        endif
        set o = GetUnitAbilityLevel(walker[i], 'BOwk')
        if o != walks[i] or GetUnitMoveSpeed(walker[i]) != speed[i] then
            set walks[i] = o
            set speed[i] = GetUnitMoveSpeed(walker[i])
            call Preload("PR " + Now() + " pair " + I2S(i) + " BOwk " + I2S(o) + " speed " + R2SW(speed[i], 1, 1))
        endif
        set i = i + 1
    endloop
    if ticks == R2I(CAST * 50.0) + 30 then
        call UnitAddAbility(walker[22], 'Agho')
        call UnitAddAbility(walker[23], 'Agho')
    endif
    if ticks == R2I(CAST * 50.0) + 35 then
        call Throw(13)
    endif
    if ticks == R2I(CAST * 50.0) + 5 then
        call Preload("PR " + Now() + " pair 21 mirror image " + B(IssueImmediateOrder(walker[21], "mirrorimage")))
        call Strike(14)
        call Strike(25)
        call Strike(30)
        call UnitRemoveAbility(walker[28], 'Abun')
        call UnitRemoveAbility(walker[29], 'Abun')
        call Preload("PR " + Now() + " pair 28 smart " + B(IssueTargetOrder(walker[28], "smart", enemy[28])))
        call Preload("PR " + Now() + " pair 29 attack-move " + B(IssuePointOrder(walker[29], "attack", 1200.0, GetUnitY(walker[29]))))
    endif
    if ticks == R2I(CAST * 50.0) - 30 then
        call Shoot(23)
        call Strike(31)
    endif
    if ticks == R2I(CAST * 50.0) then
        call Throw(22)
    endif
    if ticks == R2I(CAST * 50.0) + 25 then
        call Strike(24)
    endif
    if ticks == R2I(CAST * 50.0) + 100 then
        call Strike(26)
        call Preload("PR " + Now() + " pair 27 mirror image " + B(IssueImmediateOrder(walker[27], "mirrorimage")))
    endif
    if ticks == R2I(CAST * 50.0) + 400 then
        call UnitResetCooldown(walker[4])
        call Preload("PR " + Now() + " pair 4 again " + B(IssueImmediateOrder(walker[4], "windwalk")))
    endif
    if ticks == R2I(CAST * 50.0) + 600 then
        set i = 24
        loop
            exitwhen i == PAIRS
            call Preload("PR " + Now() + " pair " + I2S(i) + " ends at " + R2S(GetUnitX(walker[i])) + " its enemy at " + R2S(GetUnitX(enemy[i])))
            set i = i + 1
        endloop
        call PreloadGenEnd("wind-walk-fade.txt")
    endif
endfunction

function Watch takes unit u, integer i returns nothing
    local trigger t = CreateTrigger()
    call SetUnitUserData(u, i)
    call SetUnitState(u, UNIT_STATE_MANA, 500.0)
    call SetUnitAcquireRange(u, 0.0)
    call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function Hit)
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_SPELL_EFFECT)
    call TriggerAddAction(t, function Effect)
endfunction

// 'Abun' takes a unit's attack away, so nobody fights but as told.
function Pair takes integer i, integer ability_id, integer rank, integer foe, real gap returns nothing
    local real y = 2900.0 - 200.0 * i
    local integer k = 0
    set walker[i] = CreateUnit(Player(0), 'Obla', 0.0, y, 0.0)
    set enemy[i] = CreateUnit(Player(3), foe, gap, y, 180.0)
    call SetHeroLevel(walker[i], 10, false)
    if ability_id == 'ANwk' then
        call UnitAddAbility(walker[i], 'ANwk')
    endif
    loop
        exitwhen k == rank or ability_id == 'ANwk'
        call SelectHeroSkill(walker[i], ability_id)
        set k = k + 1
    endloop
    if foe == 'Hmkg' then
        call SelectHeroSkill(enemy[i], 'AHtb')
    endif
    call UnitAddAbility(walker[i], 'Abun')
    if i != 5 and i != 6 then
        call UnitAddAbility(enemy[i], 'Abun')
    endif
    call Watch(walker[i], i)
    call Watch(enemy[i], i)
    call Preload("PR pair " + I2S(i) + " rank " + I2S(GetUnitAbilityLevel(walker[i], ability_id)))
endfunction

function main takes nothing returns nothing
    local integer i = 4
    call SetCameraBounds(-3328.0, -3584.0, 3328.0, 3072.0, -3328.0, 3072.0, 3328.0, -3584.0)
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call Pair(0, 'AOwk', 1, 'hpea', 700.0)
    call Pair(1, 'AOwk', 2, 'hpea', 700.0)
    call Pair(2, 'AOwk', 3, 'hpea', 700.0)
    call Pair(3, 'ANwk', 1, 'hpea', 700.0)
    call Pair(4, 'AOwk', 1, 'hpea', 700.0)
    call Pair(5, 'AOwk', 1, 'hfoo', 90.0)
    call Pair(6, 'AOwk', 1, 'hrif', 390.0)
    set i = 7
    loop
        exitwhen i == 14
        call Pair(i, 'AOwk', 1, 'Hmkg', 500.0)
        set i = i + 1
    endloop
    call Pair(14, 'AOwk', 1, 'hfoo', 90.0)
    set i = 15
    loop
        exitwhen i == 21
        call Pair(i, 'AOwk', 1, 'earc', 480.0)
        set i = i + 1
    endloop
    call Pair(21, 'AOwk', 1, 'hpea', 700.0)
    call SelectHeroSkill(walker[21], 'AOmi')
    call Pair(22, 'AOwk', 1, 'Hmkg', 500.0)
    call Pair(23, 'AOwk', 1, 'earc', 480.0)
    call Pair(24, 'AOwk', 1, 'hfoo', 90.0)
    call Pair(25, 'AOwk', 1, 'hfoo', 700.0)
    call Pair(26, 'AOwk', 1, 'hfoo', 90.0)
    call Pair(27, 'AOwk', 1, 'hpea', 700.0)
    call SelectHeroSkill(walker[27], 'AOmi')
    call Pair(28, 'AOwk', 1, 'hfoo', 700.0)
    call Pair(29, 'AOwk', 1, 'hfoo', 700.0)
    call Pair(30, 'AOwk', 1, 'hfoo', 1400.0)
    call Pair(31, 'AOwk', 1, 'hfoo', 1000.0)
    call SetCameraPosition(250.0, -1650.0)
    call IssueTargetOrder(enemy[5], "attack", walker[5])
    call IssueTargetOrder(enemy[6], "attack", walker[6])
    call TimerStart(CreateTimer(), 0.02, true, function Tick)
endfunction

function config takes nothing returns nothing
    call SetMapName("wind walk fade")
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

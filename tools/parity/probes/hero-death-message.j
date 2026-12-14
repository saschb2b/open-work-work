//===========================================================================
// PROBE: when 1.29.2 prints Units\CommandStrings.txt's Herodeath ("%s the %s (level %d) has fallen.", or "has been
// slain.", "has been killed.") or Herodies ("%s has fallen in battle.") for a hero that dies, to whom, and which
// variant. Player 0 is the user; Player 1 is its ally, Player 2 its enemy (both empty slots). Each phase clears the
// messages, shows its name, then kills one or more heroes; shots every half second show the lines that follow.
// 1.29.2 printed Herodeath for phases A, B, D, E, F and H, each when the hero's death time ended, and never Herodies.
// Legend Of The Dragon prints a line for each allied hero that dies; Open Work Work printed none.
// docs/games/warcraft-3/hero-death-message.md has the commands.
//===========================================================================
globals
    integer step = 0
endglobals

function Hero takes integer p, integer id, real x, integer level returns unit
    local unit u = CreateUnit(Player(p), id, x, -200.0, 270.0)
    if level > 1 then
        call SetHeroLevel(u, level, false)
    endif
    call Preload("PR hero " + GetHeroProperName(u) + " level " + I2S(GetHeroLevel(u)) + " xp " + I2S(GetHeroXP(u)))
    return u
endfunction

function Phase takes string name returns nothing
    call ClearTextMessages()
    call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 30.0, name)
    call Preload("PR " + name)
endfunction

function Step takes nothing returns nothing
    local unit h
    local unit k
    local integer i = 0
    set step = step + 1
    if step == 1 then
        call Phase("A own hero, KillUnit")
        call KillUnit(Hero(0, 'Hpal', -300.0, 1))
    elseif step == 2 then
        call Phase("B ally hero, killed by an enemy unit")
        set h = Hero(1, 'Hblm', -300.0, 1)
        set k = CreateUnit(Player(2), 'hfoo', -300.0, -300.0, 90.0)
        call UnitDamageTarget(k, h, 5000.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
        call RemoveUnit(k)
    elseif step == 3 then
        call Phase("C enemy hero, killed by my unit")
        set h = Hero(2, 'Hmkg', -300.0, 1)
        set k = CreateUnit(Player(0), 'hfoo', -300.0, -300.0, 90.0)
        call UnitDamageTarget(k, h, 5000.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
        call RemoveUnit(k)
    elseif step == 4 then
        call Phase("D ally hero, KillUnit")
        call KillUnit(Hero(1, 'Hamg', -300.0, 1))
    elseif step == 5 then
        call Phase("E ally hero, killed by its own unit")
        set h = Hero(1, 'Obla', -300.0, 1)
        set k = CreateUnit(Player(1), 'hfoo', -300.0, -300.0, 90.0)
        call UnitDamageTarget(k, h, 5000.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
        call RemoveUnit(k)
    elseif step == 6 then
        call Phase("F own hero, killed by an enemy unit")
        set h = Hero(0, 'Ofar', -300.0, 1)
        set k = CreateUnit(Player(2), 'hfoo', -300.0, -300.0, 90.0)
        call UnitDamageTarget(k, h, 5000.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
        call RemoveUnit(k)
    elseif step == 7 then
        call Phase("G neutral hostile hero, killed by my unit")
        set h = Hero(PLAYER_NEUTRAL_AGGRESSIVE, 'Nbrn', -300.0, 1)
        set k = CreateUnit(Player(0), 'hfoo', -300.0, -300.0, 90.0)
        call UnitDamageTarget(k, h, 5000.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
        call RemoveUnit(k)
    elseif step == 8 then
        call Phase("H six level 3 ally heroes, killed by an enemy unit")
        set k = CreateUnit(Player(2), 'hfoo', -300.0, -300.0, 90.0)
        loop
            exitwhen i >= 6
            set h = Hero(1, 'Hpal', -500.0 + 200.0 * i, 3)
            call UnitDamageTarget(k, h, 5000.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
            set i = i + 1
        endloop
        call RemoveUnit(k)
    elseif step == 9 then
        call Phase("I done")
        call PreloadGenEnd("hero-death-message.txt")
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
    call SetCameraPosition(-300.0, -300.0)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_ALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_ALLIED)
    call TimerStart(CreateTimer(), 6.0, true, function Step)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction

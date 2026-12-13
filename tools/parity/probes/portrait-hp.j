//===========================================================================
// PROBE (issue #732): which selected units show hit points and mana under the portrait. 35 units stand 640 apart;
// every 3 s the next one is selected alone and the camera centred on it, and step-shots-driver.py takes a frame in
// the middle of each step. Rows "PR step=<n> t=.. <what> life=.. max=.. owner=.. avul=0|1" name each step's unit.
// portrait-ready.txt is written as step 0 starts, portrait-hp.txt after the last. The commands are in
// docs/games/warcraft-3/portrait-hit-points.md with the result.
//===========================================================================
globals
    timer clock = null
    unit array units
    string array names
    integer count = 0
    integer step = 0
endglobals

function Now takes nothing returns string
    return R2SW(TimerGetElapsed(clock), 1, 2)
endfunction

function Make takes player p, integer id, string what returns unit
    local unit u = CreateUnit(p, id, -1920.0 + 640.0 * ModuloInteger(count, 7), -1536.0 + 1024.0 * (count / 7), 270.0)
    set units[count] = u
    set names[count] = what
    set count = count + 1
    return u
endfunction

function Hp takes unit u, integer hp returns nothing
    call BlzSetUnitMaxHP(u, hp)
    call SetWidgetLife(u, I2R(hp))
endfunction

function Mana takes unit u, integer mana returns nothing
    call BlzSetUnitMaxMana(u, mana)
    call SetUnitState(u, UNIT_STATE_MANA, I2R(mana))
endfunction

function Step takes nothing returns nothing
    local unit u
    if step >= count then
        call PreloadGenEnd("portrait-hp.txt")
        return
    endif
    set u = units[step]
    call ClearSelection()
    call SelectUnit(u, true)
    call SetCameraPosition(GetUnitX(u), GetUnitY(u))
    call Preload("PR step=" + I2S(step) + " t=" + Now() + " " + names[step] + " life=" + R2S(GetWidgetLife(u)) + " max=" + R2S(GetUnitState(u, UNIT_STATE_MAX_LIFE)) + " owner=" + I2S(GetPlayerId(GetOwningPlayer(u))) + " avul=" + I2S(GetUnitAbilityLevel(u, 'Avul')))
    if step == 0 then
        call PreloadGenEnd("portrait-ready.txt")
    endif
    set step = step + 1
endfunction

function Start takes nothing returns nothing
    local player n = Player(PLAYER_NEUTRAL_PASSIVE)
    call Make(n, 'ncop', "ncop-neutral")
    call Make(Player(0), 'ncop', "ncop-player")
    call UnitRemoveAbility(Make(n, 'ncop', "ncop-neutral-no-avul"), 'Avul')
    call BlzSetUnitMaxHP(Make(n, 'ncop', "ncop-neutral-1000hp"), 1000)
    call Make(n, 'ngme', "goblin-merchant")
    call Make(n, 'nfoh', "fountain-of-health")
    call Make(n, 'ngol', "gold-mine")
    call Hp(Make(Player(0), 'hfoo', "footman-150000hp"), 150000)
    call UnitAddAbility(Make(n, 'hfoo', "footman-neutral-avul"), 'Avul')
    call UnitAddAbility(Make(Player(0), 'hhou', "farm-player-avul"), 'Avul')
    call UnitAddAbility(Make(n, 'hhou', "farm-neutral-avul"), 'Avul')
    call Hp(Make(n, 'hhou', "farm-neutral-150000hp"), 150000)
    call Make(Player(0), 'hhou', "farm-player")
    call SetUnitInvulnerable(Make(Player(0), 'hhou', "farm-player-invulnerable"), true)
    call Hp(Make(n, 'ncop', "ncop-neutral-no-avul-1000hp"), 1000)
    call UnitRemoveAbility(units[count - 1], 'Avul')
    call Hp(Make(Player(0), 'hfoo', "footman-99999hp"), 99999)
    call Hp(Make(Player(0), 'hfoo', "footman-100000hp"), 100000)
    call Hp(Make(Player(0), 'hfoo', "footman-10000hp"), 10000)
    call SetUnitInvulnerable(Make(Player(0), 'hfoo', "footman-player-invulnerable"), true)
    call Hp(Make(Player(0), 'hhou', "farm-player-99999hp"), 99999)
    call Hp(Make(Player(0), 'hhou', "farm-player-100000hp"), 100000)
    call Hp(Make(Player(0), 'hfoo', "footman-11111hp"), 11111)
    call Hp(Make(Player(0), 'hfoo', "footman-19999hp"), 19999)
    call Hp(Make(Player(0), 'hfoo', "footman-20000hp"), 20000)
    call Hp(Make(Player(0), 'hfoo', "footman-33333hp"), 33333)
    call Hp(Make(Player(0), 'hfoo', "footman-50000hp"), 50000)
    call Hp(Make(Player(0), 'hfoo', "footman-65535hp"), 65535)
    call Hp(Make(Player(0), 'hfoo', "footman-65536hp"), 65536)
    call Hp(Make(Player(0), 'hfoo', "footman-88888hp"), 88888)
    call Hp(Make(Player(0), 'hfoo', "footman-99999hp-life1"), 99999)
    call SetWidgetLife(units[count - 1], 1.0)
    call Hp(Make(Player(0), 'hfoo', "footman-111111hp"), 111111)
    call Hp(Make(Player(0), 'hfoo', "footman-11111hp-life1"), 11111)
    call SetWidgetLife(units[count - 1], 1.0)
    call Mana(Make(Player(0), 'hmpr', "priest-19999mana"), 19999)
    call Mana(Make(Player(0), 'hmpr', "priest-20000mana"), 20000)
    call Mana(Make(Player(0), 'hmpr', "priest-99999mana"), 99999)
    call Preload("PR made t=" + Now() + " count=" + I2S(count))
    call TimerStart(CreateTimer(), 3.0, true, function Step)
    call Step()
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    set clock = CreateTimer()
    call TimerStart(clock, 1000.0, false, null)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(CreateTimer(), 2.0, false, function Start)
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

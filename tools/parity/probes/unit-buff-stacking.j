//===========================================================================
// PROBE: how unit buffs stack on movement and attack speed. Footmen of player 1 get buffs at 1 s: Slow, a second
// Slow and Cripple from casters of player 0, Bloodlust and Unholy Frenzy from casters of player 1, and in the aura
// scenes they stand by a Tauren Chieftain of player 1 with Endurance Aura. Every unit has acquisition range 0. Movers
// are ordered 3000 east at 5 s; their x is logged each second from 6 to 9 s. Attackers attack a 100000-life Footman of
// player 0 from 3.5 s; the hits it takes from 4 to 24 s are counted. The map's creeps are removed and the casters'
// autocasts switched off at 0.2 s.
// `python3 tools/oww.py parity tools/parity/probes/unit-buff-stacking.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array us_m
//     unit array us_d
//     string array us_name
//     integer array us_hits
//     boolean array us_atk
//     real array us_x0
//     unit array us_c
//     string array us_co
//     integer array us_ci
//     integer us_nc = 0
//     integer us_n = 0
//     integer us_tick = 0
//     boolean us_count = false
// endglobals
//===========================================================================
function US_Cast takes integer i, player p, integer ut, string ord returns nothing
    local real a = I2R(us_nc) * 1.1
    set us_c[us_nc] = CreateUnit(p, ut, GetUnitX(us_m[i]) + 300.0 * Cos(a), GetUnitY(us_m[i]) - 250.0, 90.0)
    call SetUnitAcquireRange(us_c[us_nc], 0.0)
    call BlzSetUnitMaxMana(us_c[us_nc], 1000)
    call SetUnitState(us_c[us_nc], UNIT_STATE_MANA, 1000.0)
    set us_co[us_nc] = ord
    set us_ci[us_nc] = i
    set us_nc = us_nc + 1
endfunction

function US_Hit takes nothing returns nothing
    local integer i = 0
    if not us_count then
        return
    endif
    loop
        exitwhen i >= us_n
        if us_d[i] == GetTriggerUnit() then
            set us_hits[i] = us_hits[i] + 1
        endif
        set i = i + 1
    endloop
endfunction

// spells: a string of letters, s = Slow, c = Cripple, b = Bloodlust, f = Unholy Frenzy, a = Endurance Aura hero
function US_Add takes string name, boolean atk, string spells returns nothing
    local integer i = us_n
    local real x = -3000.0 + I2R(ModuloInteger(i, 3)) * 2200.0
    local real y = -2400.0 + I2R(i / 3) * 800.0
    local integer k = 0
    local string c
    local unit h
    local trigger t
    set us_m[i] = CreateUnit(Player(1), 'hfoo', x, y, 0.0)
    call SetUnitAcquireRange(us_m[i], 0.0)
    set us_name[i] = name
    set us_atk[i] = atk
    set us_hits[i] = 0
    if atk then
        set us_d[i] = CreateUnit(Player(0), 'hfoo', x + 150.0, y, 180.0)
        call SetUnitAcquireRange(us_d[i], 0.0)
        call BlzSetUnitMaxHP(us_d[i], 100000)
        call SetWidgetLife(us_d[i], 100000.0)
        set t = CreateTrigger()
        call TriggerRegisterUnitEvent(t, us_d[i], EVENT_UNIT_DAMAGED)
        call TriggerAddAction(t, function US_Hit)
    endif
    set us_n = us_n + 1
    loop
        exitwhen k >= StringLength(spells)
        set c = SubString(spells, k, k + 1)
        if c == "s" then
            call US_Cast(i, Player(0), 'hsor', "slow")
        elseif c == "c" then
            call US_Cast(i, Player(0), 'unec', "cripple")
        elseif c == "b" then
            call US_Cast(i, Player(1), 'oshm', "bloodlust")
        elseif c == "f" then
            call US_Cast(i, Player(1), 'unec', "unholyfrenzy")
        elseif c == "a" then
            set h = CreateUnit(Player(1), 'Otch', x + 600.0, y + 150.0, 0.0)
            call SelectHeroSkill(h, 'AOae')
            call SetUnitAcquireRange(h, 0.0)
        endif
        set k = k + 1
    endloop
    set h = null
    set t = null
endfunction

function US_Quiet takes unit u returns nothing
    call IssueImmediateOrder(u, "slowoff")
    call IssueImmediateOrder(u, "bloodlustoff")
endfunction

function US_Tick takes nothing returns nothing
    local integer i = 0
    set us_tick = us_tick + 1
    if us_tick == 2 then
        loop
            exitwhen i >= us_nc
            call US_Quiet(us_c[i])
            set i = i + 1
        endloop
    elseif us_tick == 10 then
        loop
            exitwhen i >= us_nc
            if not IssueTargetOrder(us_c[i], us_co[i], us_m[us_ci[i]]) then
                call Preload("PROBE " + us_name[us_ci[i]] + " refused " + us_co[i])
            endif
            set i = i + 1
        endloop
    elseif us_tick == 35 then
        loop
            exitwhen i >= us_n
            if us_atk[i] then
                call IssueTargetOrder(us_m[i], "attack", us_d[i])
            endif
            set i = i + 1
        endloop
    elseif us_tick == 40 then
        set us_count = true
    elseif us_tick == 50 then
        loop
            exitwhen i >= us_n
            if not us_atk[i] then
                set us_x0[i] = GetUnitX(us_m[i])
                call IssuePointOrder(us_m[i], "move", GetUnitX(us_m[i]) + 3000.0, GetUnitY(us_m[i]))
            endif
            set i = i + 1
        endloop
    elseif us_tick >= 60 and us_tick <= 90 and ModuloInteger(us_tick, 10) == 0 then
        loop
            exitwhen i >= us_n
            if not us_atk[i] then
                call Preload("PROBE " + us_name[i] + " t=" + I2S(us_tick) + " dx=" + I2S(R2I(GetUnitX(us_m[i]) - us_x0[i])) + " ms=" + I2S(R2I(GetUnitMoveSpeed(us_m[i]))))
            endif
            set i = i + 1
        endloop
    elseif us_tick == 240 then
        set us_count = false
        loop
            exitwhen i >= us_n
            if us_atk[i] then
                call Preload("PROBE " + us_name[i] + " hits=" + I2S(us_hits[i]) + " cool100=" + I2S(R2I(BlzGetUnitAttackCooldown(us_m[i], 0) * 100.0 + 0.5)))
            endif
            set i = i + 1
        endloop
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-buff-stacking.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function US_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function US_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call SetPlayerTechResearched(Player(1), 'Rost', 2)
    call SetPlayerTechResearched(Player(1), 'Rune', 2)
    call SetPlayerTechResearched(Player(0), 'Rune', 2)
    call US_Add("move-base", false, "")
    call US_Add("move-slow", false, "s")
    call US_Add("move-slow2", false, "ss")
    call US_Add("move-cripple", false, "c")
    call US_Add("move-slow-cripple", false, "sc")
    call US_Add("move-blust", false, "b")
    call US_Add("move-blust-slow", false, "bs")
    call US_Add("move-aura", false, "a")
    call US_Add("move-aura-blust", false, "ab")
    call US_Add("atk-base", true, "")
    call US_Add("atk-blust", true, "b")
    call US_Add("atk-slow", true, "s")
    call US_Add("atk-slow2", true, "ss")
    call US_Add("atk-slow-blust", true, "sb")
    call US_Add("atk-frenzy", true, "f")
    call US_Add("atk-frenzy-blust", true, "fb")
    call US_Add("atk-cripple", true, "c")
    call US_Add("atk-cripple-slow", true, "cs")
    call TimerStart(CreateTimer(), 0.1, true, function US_Tick)
endfunction

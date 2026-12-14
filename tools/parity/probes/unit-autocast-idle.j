//===========================================================================
// PROBE: unit autocast near idle units. Each scene is a caster of player 0 (1000 mana, upgrades researched) whose
// autocast is switched on at 1 s, with friends or enemies of player 1 (acquisition range 0) standing idle near it: Heal with two
// wounded Footmen (100 life at 400, 300 life at 150), Inner Fire with an idle Footman, Slow, Curse and Web with an idle
// enemy, Abolish Magic with a Slowed friend (Slowed by player 1 at 0.5 s), Raise Dead with two fresh corpses, Spell
// Steal with an enemy under Bloodlust, Replenish with a wounded friend. Logged in ticks of 0.1 s: each spell effect
// with its target, and each change of the friends' life.
// `python3 tools/oww.py parity tools/parity/probes/unit-autocast-idle.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array ua_c
//     string array ua_name
//     string array ua_on
//     unit array ua_w
//     integer array ua_wl
//     string array ua_wn
//     integer ua_nw = 0
//     integer ua_n = 0
//     integer ua_tick = 0
//     unit ua_slower = null
//     unit ua_slowed = null
//     unit ua_lust = null
//     unit ua_lusted = null
// endglobals
//===========================================================================
function UA_Watch takes string name, unit u returns nothing
    set ua_w[ua_nw] = u
    set ua_wn[ua_nw] = name
    set ua_wl[ua_nw] = R2I(GetWidgetLife(u))
    set ua_nw = ua_nw + 1
endfunction

function UA_Add takes string name, integer ut, string on returns integer
    local integer i = ua_n
    local real x = -2700.0 + I2R(ModuloInteger(i, 3)) * 2200.0
    local real y = -2400.0 + I2R(i / 3) * 1600.0
    set ua_c[i] = CreateUnit(Player(0), ut, x, y, 0.0)
    call BlzSetUnitMaxMana(ua_c[i], 1000)
    call SetUnitState(ua_c[i], UNIT_STATE_MANA, 1000.0)
    set ua_name[i] = name
    set ua_on[i] = on
    set ua_n = ua_n + 1
    return i
endfunction

function UA_Near takes integer i, player p, integer ut, real dx, real dy returns unit
    local unit u = CreateUnit(p, ut, GetUnitX(ua_c[i]) + dx, GetUnitY(ua_c[i]) + dy, 180.0)
    call SetUnitAcquireRange(u, 0.0)
    return u
endfunction

function UA_Effect takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local unit t = GetSpellTargetUnit()
    local integer i = 0
    local string tn = "none"
    loop
        exitwhen i >= ua_nw
        if ua_w[i] == t then
            set tn = ua_wn[i]
        endif
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i >= ua_n
        if ua_c[i] == u then
            call Preload("PROBE " + ua_name[i] + " t=" + I2S(ua_tick) + " effect " + GetObjectName(GetSpellAbilityId()) + " on " + tn)
        endif
        set i = i + 1
    endloop
    set u = null
    set t = null
endfunction

function UA_Tick takes nothing returns nothing
    local integer i = 0
    local integer l
    set ua_tick = ua_tick + 1
    loop
        exitwhen i >= ua_nw
        set l = R2I(GetWidgetLife(ua_w[i]))
        if l != ua_wl[i] and (l - ua_wl[i] > 3 or ua_wl[i] - l > 3 or l <= 0) then
            call Preload("PROBE t=" + I2S(ua_tick) + " " + ua_wn[i] + " life=" + I2S(l))
            set ua_wl[i] = l
        endif
        set i = i + 1
    endloop
    set i = 0
    if ua_tick == 5 then
        call IssueTargetOrder(ua_slower, "slow", ua_slowed)
        call IssueTargetOrder(ua_lust, "bloodlust", ua_lusted)
    elseif ua_tick == 10 then
        loop
            exitwhen i >= ua_n
            if not IssueImmediateOrder(ua_c[i], ua_on[i]) then
                call Preload("PROBE " + ua_name[i] + " refused " + ua_on[i])
            endif
            set i = i + 1
        endloop
    elseif ua_tick == 300 then
        call Preload("PROBE slowed Bslo=" + I2S(GetUnitAbilityLevel(ua_slowed, 'Bslo')) + " lusted Bblo=" + I2S(GetUnitAbilityLevel(ua_lusted, 'Bblo')))
    elseif ua_tick >= 600 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-autocast-idle.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call SetPlayerTechResearched(Player(0), 'Rhpt', 2)
    call SetPlayerTechResearched(Player(0), 'Rune', 2)
    call SetPlayerTechResearched(Player(0), 'Ruba', 2)
    call SetPlayerTechResearched(Player(0), 'Ruwb', 1)
    call SetPlayerTechResearched(Player(0), 'Resi', 1)
    call SetPlayerTechResearched(Player(1), 'Rost', 2)
    set i = UA_Add("heal", 'hmpr', "healon")
    set u = UA_Near(i, Player(0), 'hfoo', 400.0, 0.0)
    call SetWidgetLife(u, 100.0)
    call UA_Watch("heal-far100", u)
    set u = UA_Near(i, Player(0), 'hfoo', 0.0, 150.0)
    call SetWidgetLife(u, 300.0)
    call UA_Watch("heal-near300", u)
    set i = UA_Add("innerfire", 'hmpr', "innerfireon")
    call UA_Watch("innerfire-friend", UA_Near(i, Player(0), 'hfoo', 200.0, 0.0))
    set i = UA_Add("slow", 'hsor', "slowon")
    call UA_Watch("slow-enemy", UA_Near(i, Player(1), 'hfoo', 300.0, 0.0))
    set i = UA_Add("curse", 'uban', "curseon")
    call UA_Watch("curse-enemy", UA_Near(i, Player(1), 'hfoo', 300.0, 0.0))
    set i = UA_Add("web", 'ucry', "webon")
    call UA_Watch("web-enemy", UA_Near(i, Player(1), 'hgry', 300.0, 0.0))
    set i = UA_Add("abolish", 'edry', "autodispelon")
    set ua_slowed = UA_Near(i, Player(0), 'hfoo', 300.0, 0.0)
    call UA_Watch("abolish-slowedfriend", ua_slowed)
    set ua_slower = UA_Near(i, Player(1), 'hsor', 300.0, 680.0)
    set i = UA_Add("raise", 'unec', "raisedeadon")
    set u = UA_Near(i, Player(1), 'hfoo', 300.0, 0.0)
    call KillUnit(u)
    set u = UA_Near(i, Player(1), 'hfoo', 300.0, 150.0)
    call KillUnit(u)
    set i = UA_Add("spellsteal", 'hspt', "spellstealon")
    set ua_lusted = UA_Near(i, Player(1), 'hfoo', 300.0, 0.0)
    call UA_Watch("spellsteal-lustedenemy", ua_lusted)
    set ua_lust = UA_Near(i, Player(1), 'oshm', 300.0, 500.0)
    call BlzSetUnitMaxMana(ua_lust, 1000)
    call SetUnitState(ua_lust, UNIT_STATE_MANA, 1000.0)
    set i = UA_Add("replenish", 'uobs', "replenishon")
    set u = UA_Near(i, Player(0), 'hfoo', 200.0, 0.0)
    call SetWidgetLife(u, 150.0)
    call UA_Watch("replenish-friend", u)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function UA_Effect)
    call TimerStart(CreateTimer(), 0.1, true, function UA_Tick)
    set u = null
endfunction

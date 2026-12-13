//===========================================================================
// PROBE (issue #678): at what share of its life 1.29.2's creep Blademaster (Neutral Hostile, level 10, Wind Walk
// rank 3, no AI script) casts Wind Walk. Three 30 s scenes on Lost Temple's open lane (the parity run's 120 s); in each the Blademaster's life
// is set lower in steps while he fights player 0's Footmen of 50000 life, which outlast the scene: s1 one Footman,
// from 40% in 1% steps every 3 s; s2 three Footmen, the same; s3 one Footman, from 34.5% in 0.5% steps every 3 s.
// Logs each step and each Wind Walk with the life in percent, and every order other than attack, move, smart, stop.
// `python3 tools/oww.py parity tools/parity/probes/ai-cast-wind-walk.j --record` splices it into (4)LostTemple.w3m.
// The results (2026-12-13) are in docs/games/warcraft-3/ai-spell-casting.md, "Thresholds measured in 1.29.2".
//
// globals
//     timer probe_clock = CreateTimer()
//     timer probe_steps = CreateTimer()
//     unit probe_master = null
//     real probe_frac = 1.0
//     real probe_stepv = 0.01
//     integer probe_scene = 0
//     group probe_units = CreateGroup()
// endglobals
//===========================================================================
function Probe_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(probe_clock), 1, 3) + " s" + I2S(probe_scene) + " " + s)
endfunction

function Probe_Life takes unit u returns string
    return R2SW(100.0 * GetWidgetLife(u) / GetUnitState(u, UNIT_STATE_MAX_LIFE), 1, 1) + "%"
endfunction

function Probe_Cast takes nothing returns nothing
    call Probe_Log("cast " + GetObjectName(GetSpellAbilityId()) + " life=" + Probe_Life(GetTriggerUnit()))
endfunction

function Probe_Order takes nothing returns nothing
    local string o = OrderId2String(GetIssuedOrderId())
    if o != null and o != "attack" and o != "move" and o != "smart" and o != "stop" then
        call Probe_Log("order " + o + " life=" + Probe_Life(GetTriggerUnit()))
    endif
endfunction

function Probe_Step takes nothing returns nothing
    if probe_master != null and probe_frac > 0.1 then
        set probe_frac = probe_frac - probe_stepv
        call SetWidgetLife(probe_master, GetUnitState(probe_master, UNIT_STATE_MAX_LIFE) * probe_frac)
        call Probe_Log("step life=" + Probe_Life(probe_master))
    endif
endfunction

function Probe_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Foot takes real y returns nothing
    local unit u = CreateUnit(Player(0), 'hfoo', -2350.0, y, 180.0)
    call BlzSetUnitMaxHP(u, 50000)
    call SetWidgetLife(u, 50000.0)
    call GroupAddUnit(probe_units, u)
endfunction

function Probe_Scene takes nothing returns nothing
    local real start = 0.40
    call ForGroup(probe_units, function Probe_Clear)
    call GroupClear(probe_units)
    set probe_master = null
    set probe_scene = probe_scene + 1
    if probe_scene > 3 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("ai-cast-wind-walk.txt")
        return
    endif
    set probe_master = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'Obla', -2600.0, -2880.0, 0.0)
    call UnitAddSleepPerm(probe_master, false)
    call SetHeroLevel(probe_master, 10, false)
    call SelectHeroSkill(probe_master, 'AOwk')
    call SelectHeroSkill(probe_master, 'AOwk')
    call SelectHeroSkill(probe_master, 'AOwk')
    call SetUnitState(probe_master, UNIT_STATE_MANA, GetUnitState(probe_master, UNIT_STATE_MAX_MANA))
    call GroupAddUnit(probe_units, probe_master)
    set probe_stepv = 0.01
    if probe_scene == 2 then
        call Probe_Foot(-2950.0)
        call Probe_Foot(-2880.0)
        call Probe_Foot(-2810.0)
    else
        call Probe_Foot(-2880.0)
    endif
    if probe_scene == 3 then
        set start = 0.345
        set probe_stepv = 0.005
    endif
    set probe_frac = start + probe_stepv
    call Probe_Step()
    call TimerStart(probe_steps, 3.0, true, function Probe_Step)
    call TimerStart(CreateTimer(), 30.0, false, function Probe_Scene)
endfunction

function Probe_Event takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    local player n = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(probe_clock, 100000.0, false, null)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call Probe_Event(n, EVENT_PLAYER_UNIT_SPELL_EFFECT, function Probe_Cast)
    call Probe_Event(n, EVENT_PLAYER_UNIT_ISSUED_ORDER, function Probe_Order)
    call Probe_Event(n, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Probe_Order)
    call Probe_Event(n, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Probe_Order)
    call TimerStart(CreateTimer(), 3.0, false, function Probe_Scene)
endfunction

//===========================================================================
// PROBE (issue #804): which wounded friend 1.29.2's creep healers pick, third part. ai-heal-pick-2.j had the friend
// created first healed, near or far, and Healing Wave's second wave on the caster once it had been hit. Here a second
// Footman of player 0 attacks Y, the friend created second (X first; paused creep Ogres of 2000 life, 400 north and
// south of the caster). Six 12 s scenes (the parity run's 120 s). Holy Light (level 1 Paladin): q1 X and Y at 50%;
// q2 X at 40%, Y at 60%. Healing Wave (level 1 Shadow Hunter): q3, q4 as q1, q2; q5 no Footman at the caster (it
// stands), X and Y at 50%; q6 as q5 with the caster at 60%.
// `python3 tools/oww.py parity tools/parity/probes/ai-heal-pick-3.j --record` splices it into (4)LostTemple.w3m.
// The results are in docs/games/warcraft-3/ai-spell-casting.md, "Who gets the heal".
//
// globals
//     unit probe_caster = null
//     unit probe_a = null
//     unit probe_b = null
//     unit probe_foot = null
//     unit probe_foot2 = null
//     integer probe_scene = 0
//     timer probe_clock = CreateTimer()
// endglobals
//===========================================================================
function Probe_Pct takes unit u returns string
    return I2S(R2I(100.0 * GetWidgetLife(u) / GetUnitState(u, UNIT_STATE_MAX_LIFE) + 0.5)) + "%"
endfunction

function Probe_Log takes string s returns nothing
    call Preload("PROBE s" + I2S(probe_scene) + " " + s)
endfunction

function Probe_Cast takes nothing returns nothing
    local unit t = GetSpellTargetUnit()
    local string who = "other"
    if GetTriggerUnit() != probe_caster then
        return
    endif
    if t == probe_a then
        set who = "X"
    elseif t == probe_b then
        set who = "Y"
    elseif t == probe_caster then
        set who = "self"
    endif
    call Probe_Log("cast " + GetObjectName(GetSpellAbilityId()) + " on " + who + " X=" + Probe_Pct(probe_a) + " Y=" + Probe_Pct(probe_b) + " self=" + Probe_Pct(probe_caster))
endfunction

function Probe_Friend takes integer type_id, real dx, real dy, integer life, real share returns unit
    local unit u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), type_id, GetUnitX(probe_caster) + dx, GetUnitY(probe_caster) + dy, 0.0)
    call BlzSetUnitMaxHP(u, life)
    call SetWidgetLife(u, life * share)
    call PauseUnit(u, true)
    return u
endfunction

function Probe_Clear takes nothing returns nothing
    call RemoveUnit(probe_caster)
    call RemoveUnit(probe_a)
    call RemoveUnit(probe_b)
    call RemoveUnit(probe_foot)
    call RemoveUnit(probe_foot2)
endfunction

function Probe_Scene takes nothing returns nothing
    local integer k
    local integer caster_type = 'Hpal'
    local integer skill = 'AHhb'
    local real xsh = 0.5
    local real ysh = 0.5
    local real self = 1.0
    if probe_scene > 0 then
        call Probe_Clear()
    endif
    set probe_scene = probe_scene + 1
    if probe_scene > 6 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("ai-heal-pick-3.txt")
        return
    endif
    set k = probe_scene
    if k > 2 then
        set caster_type = 'Oshd'
        set skill = 'AOhw'
        set k = k - 2
    endif
    if k == 2 then
        set xsh = 0.4
        set ysh = 0.6
    elseif k == 4 then
        set self = 0.6
    endif
    set probe_caster = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), caster_type, -2600.0, -2880.0, 0.0)
    call UnitAddSleepPerm(probe_caster, false)
    call BlzSetUnitMaxHP(probe_caster, 5000)
    call SetWidgetLife(probe_caster, 5000.0 * self)
    call SelectHeroSkill(probe_caster, skill)
    call SetUnitState(probe_caster, UNIT_STATE_MANA, GetUnitState(probe_caster, UNIT_STATE_MAX_MANA))
    set probe_a = Probe_Friend('nogr', 0.0, -400.0, 2000, xsh)
    set probe_b = Probe_Friend('nogr', 0.0, 400.0, 2000, ysh)
    set probe_foot = null
    if k <= 2 then
        set probe_foot = CreateUnit(Player(0), 'hfoo', -2480.0, -2880.0, 180.0)
        call BlzSetUnitMaxHP(probe_foot, 50000)
        call SetWidgetLife(probe_foot, 50000.0)
        call IssueTargetOrder(probe_foot, "attack", probe_caster)
    endif
    set probe_foot2 = CreateUnit(Player(0), 'hfoo', -2480.0, -2480.0, 180.0)
    call BlzSetUnitMaxHP(probe_foot2, 50000)
    call SetWidgetLife(probe_foot2, 50000.0)
    call IssueTargetOrder(probe_foot2, "attack", probe_b)
    call Probe_Log("start X=" + Probe_Pct(probe_a) + " Y=" + Probe_Pct(probe_b) + " self=" + Probe_Pct(probe_caster))
endfunction

function Probe_Event takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call Probe_Event(Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SPELL_EFFECT, function Probe_Cast)
    call TimerStart(CreateTimer(), 12.0, true, function Probe_Scene)
    call Probe_Scene()
endfunction

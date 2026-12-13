//===========================================================================
// PROBE (issue #804): which wounded friend 1.29.2's creep healers pick, second part. ai-heal-pick.j had friend A
// healed every time, and A was both the nearer (or as near) and the one created first. Here X is created first and Y
// second, both paused creep Ogres of 2000 life beside a creep caster of 5000 life fighting player 0's Footman.
// Seven 12 s scenes (the parity run's 120 s). Holy Light (level 1 Paladin): p1 X 600 away at 50%, Y 200 away at
// 50%; p2 X 600 away at 30%, Y 200 away at 60%; p3 X 400 south at 40%, Y 400 north at 40%. Healing Wave (level 1
// Shadow Hunter): p4 as p1; p5 as p2; p6 the caster at 40%, X 600 away at 50%; p7 the caster at 40% alone.
// `python3 tools/oww.py parity tools/parity/probes/ai-heal-pick-2.j --record` splices it into (4)LostTemple.w3m.
// The results are in docs/games/warcraft-3/ai-spell-casting.md, "Who gets the heal".
//
// globals
//     unit probe_caster = null
//     unit probe_a = null
//     unit probe_b = null
//     unit probe_foot = null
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
endfunction

function Probe_Scene takes nothing returns nothing
    local integer k
    local integer caster_type = 'Hpal'
    local integer skill = 'AHhb'
    local real xd = -600.0
    local real yd = 200.0
    local real xsh = 0.5
    local real ysh = 0.5
    local real self = 1.0
    if probe_scene > 0 then
        call Probe_Clear()
    endif
    set probe_scene = probe_scene + 1
    if probe_scene > 7 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("ai-heal-pick-2.txt")
        return
    endif
    set k = probe_scene
    if k > 3 then
        set caster_type = 'Oshd'
        set skill = 'AOhw'
        set k = k - 3
    endif
    if k == 2 or k == 5 then
        set xsh = 0.3
        set ysh = 0.6
    elseif k == 3 and caster_type == 'Hpal' then
        set xd = -400.0
        set yd = 400.0
        set xsh = 0.4
        set ysh = 0.4
    elseif k == 3 then
        set self = 0.4
        set ysh = 1.0
        set yd = 2000.0
    elseif k == 4 then
        set self = 0.4
        set xsh = 1.0
        set ysh = 1.0
        set xd = -2000.0
        set yd = 2000.0
    endif
    set probe_caster = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), caster_type, -2600.0, -2880.0, 0.0)
    call UnitAddSleepPerm(probe_caster, false)
    call BlzSetUnitMaxHP(probe_caster, 5000)
    call SetWidgetLife(probe_caster, 5000.0 * self)
    call SelectHeroSkill(probe_caster, skill)
    call SetUnitState(probe_caster, UNIT_STATE_MANA, GetUnitState(probe_caster, UNIT_STATE_MAX_MANA))
    set probe_a = Probe_Friend('nogr', 0.0, xd, 2000, xsh)
    set probe_b = Probe_Friend('nogr', 0.0, yd, 2000, ysh)
    set probe_foot = CreateUnit(Player(0), 'hfoo', -2480.0, -2880.0, 180.0)
    call BlzSetUnitMaxHP(probe_foot, 50000)
    call SetWidgetLife(probe_foot, 50000.0)
    call IssueTargetOrder(probe_foot, "attack", probe_caster)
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

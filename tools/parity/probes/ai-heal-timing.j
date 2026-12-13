//===========================================================================
// PROBE (issues #912, #904, #872): when 1.29.2's creep healers order their heals against the fight's first hits, and
// whether they heal out of a fight. Nine 12 s scenes on Lost Temple (108 s, inside the parity run's 120 s); times are
// game seconds since the scene began. A creep caster of 5000 life at (-2600, -2880) with full mana; paused creep Ogres
// of 2000 life, X (created first, 400 south) and Y (400 north); player 0's Footmen of 50000 life. s1: Shadow Hunter
// (Healing Wave), X 50%, a Footman 120 east attacks him. s2: Shadow Hunter, X 50%, Y 90%, a Footman attacks Y.
// s3: Paladin (Holy Light), X and Y 50%, a Footman attacks Y. s4: Shadow Hunter, X 50%, a Footman 700 east walks in
// to attack him. s5: Paladin, X 40%, no enemy. s6: Forest Troll Shadow Priest (Heal autocast), X 40%, no enemy.
// s7: Furbolg Shaman (Rejuvenation), X 40%, no enemy. s8: Paladin, X 40%, a Footman of 60 life attacks him.
// s9: Shadow Hunter, the same. Logs every order and spell effect of Neutral Hostile and every hit on the camp.
// `python3 tools/oww.py parity tools/parity/probes/ai-heal-timing.j --record` splices it into (4)LostTemple.w3m.
// The results (2026-12-13) are in docs/games/warcraft-3/ai-spell-casting.md.
//
// globals
//     unit probe_caster = null
//     unit probe_a = null
//     unit probe_b = null
//     unit probe_foot = null
//     integer probe_scene = 0
//     real probe_t0 = 0.0
//     timer probe_clock = CreateTimer()
// endglobals
//===========================================================================
function Probe_Pct takes unit u returns string
    if u == null then
        return "-"
    endif
    return I2S(R2I(100.0 * GetWidgetLife(u) / GetUnitState(u, UNIT_STATE_MAX_LIFE) + 0.5)) + "%"
endfunction

function Probe_Log takes string s returns nothing
    call Preload("PROBE s" + I2S(probe_scene) + " t=" + R2S(TimerGetElapsed(probe_clock) - probe_t0) + " " + s)
endfunction

function Probe_Who takes unit u returns string
    if u == null then
        return "none"
    elseif u == probe_a then
        return "X"
    elseif u == probe_b then
        return "Y"
    elseif u == probe_caster then
        return "caster"
    elseif u == probe_foot then
        return "foot"
    endif
    return GetUnitName(u)
endfunction

function Probe_State takes nothing returns string
    return " X=" + Probe_Pct(probe_a) + " Y=" + Probe_Pct(probe_b) + " caster=" + Probe_Pct(probe_caster)
endfunction

function Probe_Cast takes nothing returns nothing
    call Probe_Log("effect " + Probe_Who(GetTriggerUnit()) + " " + GetObjectName(GetSpellAbilityId()) + " on " + Probe_Who(GetSpellTargetUnit()) + Probe_State())
endfunction

function Probe_Order takes nothing returns nothing
    call Probe_Log("order " + Probe_Who(GetTriggerUnit()) + " " + OrderId2String(GetIssuedOrderId()) + " on " + Probe_Who(GetOrderTargetUnit()) + Probe_State())
endfunction

function Probe_Hit takes nothing returns nothing
    call Probe_Log("hit " + Probe_Who(GetTriggerUnit()) + " by " + Probe_Who(GetEventDamageSource()) + " " + I2S(R2I(GetEventDamage())) + Probe_State())
endfunction

function Probe_Watch takes unit u returns unit
    local trigger t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function Probe_Hit)
    return u
endfunction

function Probe_Friend takes real dy, real share returns unit
    local unit u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nogr', -2600.0, -2880.0 + dy, 0.0)
    call BlzSetUnitMaxHP(u, 2000)
    call SetWidgetLife(u, 2000.0 * share)
    call PauseUnit(u, true)
    return Probe_Watch(u)
endfunction

function Probe_Foot takes real dx, real dy, unit target, integer life returns unit
    local unit u = CreateUnit(Player(0), 'hfoo', -2600.0 + dx, -2880.0 + dy, 180.0)
    call BlzSetUnitMaxHP(u, life)
    call SetWidgetLife(u, I2R(life))
    call IssueTargetOrder(u, "attack", target)
    return u
endfunction

function Probe_Clear takes nothing returns nothing
    call RemoveUnit(probe_caster)
    call RemoveUnit(probe_a)
    call RemoveUnit(probe_b)
    call RemoveUnit(probe_foot)
    set probe_a = null
    set probe_b = null
    set probe_foot = null
endfunction

function Probe_Caster takes integer type_id, integer skill returns nothing
    set probe_caster = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), type_id, -2600.0, -2880.0, 0.0)
    call UnitAddSleepPerm(probe_caster, false)
    call BlzSetUnitMaxHP(probe_caster, 5000)
    call SetWidgetLife(probe_caster, 5000.0)
    if skill != 0 then
        call SelectHeroSkill(probe_caster, skill)
    endif
    call SetUnitState(probe_caster, UNIT_STATE_MANA, GetUnitState(probe_caster, UNIT_STATE_MAX_MANA))
    call Probe_Watch(probe_caster)
endfunction

function Probe_Scene takes nothing returns nothing
    local integer k
    if probe_scene > 0 then
        call Probe_Clear()
    endif
    set probe_scene = probe_scene + 1
    set probe_t0 = TimerGetElapsed(probe_clock)
    set k = probe_scene
    if k > 9 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("ai-heal-timing.txt")
        return
    endif
    if k == 1 or k == 2 or k == 4 or k == 9 then
        call Probe_Caster('Oshd', 'AOhw')
    elseif k == 6 then
        call Probe_Caster('nfsp', 0)
    elseif k == 7 then
        call Probe_Caster('nfrs', 0)
    else
        call Probe_Caster('Hpal', 'AHhb')
    endif
    if k <= 4 then
        set probe_a = Probe_Friend(-400.0, 0.5)
    else
        set probe_a = Probe_Friend(-400.0, 0.4)
    endif
    if k == 2 then
        set probe_b = Probe_Friend(400.0, 0.9)
    elseif k == 3 then
        set probe_b = Probe_Friend(400.0, 0.5)
    endif
    if k == 1 then
        set probe_foot = Probe_Foot(120.0, 0.0, probe_caster, 50000)
    elseif k == 2 or k == 3 then
        set probe_foot = Probe_Foot(120.0, 400.0, probe_b, 50000)
    elseif k == 4 then
        set probe_foot = Probe_Foot(700.0, 0.0, probe_caster, 50000)
    elseif k == 8 or k == 9 then
        set probe_foot = Probe_Foot(120.0, 0.0, probe_caster, 60)
    endif
    call Probe_Log("start" + Probe_State())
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
    call TimerStart(probe_clock, 100000.0, false, null)
    call Probe_Event(Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SPELL_EFFECT, function Probe_Cast)
    call Probe_Event(Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ISSUED_ORDER, function Probe_Order)
    call Probe_Event(Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Probe_Order)
    call Probe_Event(Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Probe_Order)
    call TimerStart(CreateTimer(), 12.0, true, function Probe_Scene)
    call Probe_Scene()
endfunction

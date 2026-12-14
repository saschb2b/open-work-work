//===========================================================================
// PROBE (issue #1548): whether 1.29.2's creep Paladin lights a wounded friend no enemy is hitting, and what decides
// it. #804 (ai-heal-pick.j) saw a creep Paladin at full mana, hit by a Footman, light paused creep Ogres nobody hit; a
// computer player's Paladin with 70 mana, hit, left its unpaused Knight unlit (ai-hero-restoration.j run 2). Eight 8 s
// scenes on Lost Temple's open lane: a level 1 creep Paladin with Holy Light (5000 life, full) fights player 0's Footman
// of 50000 life; one creep friend A stands 200 from it, wounded. Scenes: 1 full mana, A a paused Ogre at 70% (#804's
// shape); 2 as 1, A not paused; 3 70 mana, A paused; 4 70 mana, A not paused; 5 full mana, A paused, the Footman paused
// (nothing hits the Paladin); 6 as 5, A not paused; 7 full mana, A a paused Knight (1000) at 70%; 8 as 7, not paused.
// Logs each Holy Light with A's life and the Paladin's mana, and A's life every 2 s.
// `python3 tools/oww.py parity tools/parity/probes/ai-heal-unhit-creep.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit probe_caster = null
//     unit probe_a = null
//     unit probe_foot = null
//     integer probe_scene = 0
// endglobals
//===========================================================================
function Probe_Pct takes unit u returns string
    return I2S(R2I(100.0 * GetWidgetLife(u) / GetUnitState(u, UNIT_STATE_MAX_LIFE) + 0.5)) + "%"
endfunction

function Probe_Log takes string s returns nothing
    call Preload("PROBE s" + I2S(probe_scene) + " " + s)
endfunction

function Probe_Cast takes nothing returns nothing
    local string who = "other"
    if GetTriggerUnit() != probe_caster then
        return
    endif
    if GetSpellTargetUnit() == probe_a then
        set who = "A"
    elseif GetSpellTargetUnit() == probe_caster then
        set who = "self"
    endif
    call Probe_Log("cast " + GetObjectName(GetSpellAbilityId()) + " on " + who + " A=" + Probe_Pct(probe_a) + " mana=" + I2S(R2I(GetUnitState(probe_caster, UNIT_STATE_MANA))))
endfunction

function Probe_Sample takes nothing returns nothing
    if probe_a != null then
        call Probe_Log("A=" + Probe_Pct(probe_a) + " self=" + Probe_Pct(probe_caster) + " ord=" + OrderId2String(GetUnitCurrentOrder(probe_caster)))
    endif
endfunction

function Probe_Clear takes nothing returns nothing
    call RemoveUnit(probe_caster)
    call RemoveUnit(probe_a)
    call RemoveUnit(probe_foot)
endfunction

function Probe_Scene takes nothing returns nothing
    local integer k
    local integer atype = 'nogr'
    local integer alife = 2000
    if probe_scene > 0 then
        call Probe_Clear()
    endif
    set probe_scene = probe_scene + 1
    set k = probe_scene
    if k > 8 then
        set probe_a = null
        call Preload("PROBE done S end")
        call PreloadGenEnd("ai-heal-unhit-creep.txt")
        return
    endif
    if k >= 7 then
        set atype = 'hkni'
        set alife = 1000
    endif
    set probe_caster = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'Hpal', -2600.0, -2880.0, 0.0)
    call UnitAddSleepPerm(probe_caster, false)
    call BlzSetUnitMaxHP(probe_caster, 5000)
    call SetWidgetLife(probe_caster, 5000.0)
    call SelectHeroSkill(probe_caster, 'AHhb')
    call SetUnitState(probe_caster, UNIT_STATE_MANA, GetUnitState(probe_caster, UNIT_STATE_MAX_MANA))
    if k == 3 or k == 4 then
        call SetUnitState(probe_caster, UNIT_STATE_MANA, 70.0)
    endif
    set probe_a = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), atype, -2600.0, -2680.0, 0.0)
    call BlzSetUnitMaxHP(probe_a, alife)
    call SetWidgetLife(probe_a, alife * 0.7)
    if k == 1 or k == 3 or k == 5 or k == 7 then
        call PauseUnit(probe_a, true)
    endif
    set probe_foot = CreateUnit(Player(0), 'hfoo', -2480.0, -2880.0, 180.0)
    call BlzSetUnitMaxHP(probe_foot, 50000)
    call SetWidgetLife(probe_foot, 50000.0)
    call IssueTargetOrder(probe_foot, "attack", probe_caster)
    if k == 5 or k == 6 then
        call PauseUnit(probe_foot, true)
    endif
    call Probe_Log("start A=" + Probe_Pct(probe_a) + " mana=" + I2S(R2I(GetUnitState(probe_caster, UNIT_STATE_MANA))))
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
    call TimerStart(CreateTimer(), 8.0, true, function Probe_Scene)
    call TimerStart(CreateTimer(), 2.0, true, function Probe_Sample)
    call Probe_Scene()
endfunction

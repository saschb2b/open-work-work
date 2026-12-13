//===========================================================================
// PROBE (issue #804): which wounded friend 1.29.2's creep healers pick. Twelve 8 s scenes (the parity run's 120 s) on Lost Temple's open lane;
// in each a creep caster (a level 1 Paladin with Holy Light, or a level 1 Shadow Hunter with Healing Wave, 5000 life)
// fights player 0's Footman of 50000 life, and two paused creep friends A and B stand beside it, wounded so each
// misses more than the heal. Logs each heal with its target (A, B or self) and every friend's life in percent.
// Holy Light: h1 A 200 away at 50%, B 600 away at 30%; h2 A near at 30%, B far at 50%; h3 both at 40%, A near;
// h4 both 400 away at 40%, A of 2000 life, B of 600; h5 both 400 away, A of 2000 at 70%, B of 600 at 50%;
// h6 both 400 away, A a Blood Mage at 50%, B a Footman at 40%. Healing Wave: w1-w5 as h1-h5; w6 the caster at 40%,
// A 200 away at 50%. `python3 tools/oww.py parity tools/parity/probes/ai-heal-pick.j --record` splices it into
// (4)LostTemple.w3m. The results are in docs/games/warcraft-3/ai-spell-casting.md, "Who gets the heal".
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
        set who = "A"
    elseif t == probe_b then
        set who = "B"
    elseif t == probe_caster then
        set who = "self"
    endif
    call Probe_Log("cast " + GetObjectName(GetSpellAbilityId()) + " on " + who + " A=" + Probe_Pct(probe_a) + " B=" + Probe_Pct(probe_b) + " self=" + Probe_Pct(probe_caster))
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
    local real ad = 200.0
    local real bd = 600.0
    local real ash = 0.5
    local real bsh = 0.3
    local integer alife = 2000
    local integer blife = 2000
    local integer atype = 'nogr'
    local integer btype = 'nogr'
    if probe_scene > 0 then
        call Probe_Clear()
    endif
    set probe_scene = probe_scene + 1
    if probe_scene > 12 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("ai-heal-pick.txt")
        return
    endif
    set k = probe_scene
    if k > 6 then
        set caster_type = 'Oshd'
        set skill = 'AOhw'
        set k = k - 6
    endif
    if k == 2 then
        set ash = 0.3
        set bsh = 0.5
    elseif k == 3 then
        set ash = 0.4
        set bsh = 0.4
    elseif k == 4 then
        set ad = 400.0
        set bd = -400.0
        set ash = 0.4
        set bsh = 0.4
        set blife = 600
    elseif k == 5 then
        set ad = 400.0
        set bd = -400.0
        set ash = 0.7
        set bsh = 0.5
        set blife = 600
    elseif k == 6 and caster_type == 'Hpal' then
        set ad = 400.0
        set bd = -400.0
        set ash = 0.5
        set bsh = 0.4
        set atype = 'Hblm'
        set btype = 'hfoo'
        set blife = 600
    endif
    set probe_caster = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), caster_type, -2600.0, -2880.0, 0.0)
    call UnitAddSleepPerm(probe_caster, false)
    call BlzSetUnitMaxHP(probe_caster, 5000)
    call SetWidgetLife(probe_caster, 5000.0)
    call SelectHeroSkill(probe_caster, skill)
    call SetUnitState(probe_caster, UNIT_STATE_MANA, GetUnitState(probe_caster, UNIT_STATE_MAX_MANA))
    if k == 6 and caster_type == 'Oshd' then
        call SetWidgetLife(probe_caster, 2000.0)
        set probe_a = Probe_Friend(atype, 0.0, 200.0, 2000, 0.5)
        set probe_b = Probe_Friend(btype, 0.0, -2000.0, 2000, 1.0)
    else
        set probe_a = Probe_Friend(atype, 0.0, ad, alife, ash)
        set probe_b = Probe_Friend(btype, 0.0, bd, blife, bsh)
    endif
    set probe_foot = CreateUnit(Player(0), 'hfoo', -2480.0, -2880.0, 180.0)
    call BlzSetUnitMaxHP(probe_foot, 50000)
    call SetWidgetLife(probe_foot, 50000.0)
    call IssueTargetOrder(probe_foot, "attack", probe_caster)
    call Probe_Log("start A=" + Probe_Pct(probe_a) + " B=" + Probe_Pct(probe_b) + " self=" + Probe_Pct(probe_caster))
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
    call Probe_Scene()
endfunction

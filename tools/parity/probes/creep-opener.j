//===========================================================================
// PROBE (#2267): the spells creeps throw as a fight begins. Needs open flat ground from 1400 west to 700 east of the
// middle: run it on an empty map with --stock. Scenes one after another, 2.1 s each. A creep caster with one spell and
// full mana gets into a fight with a unit of player 0 on Hold Position at x 450, in one of these ways (column 2):
//   called  it stands at -450 and a Gnoll of its camp at 0 sees the enemy
//   hit     it stands at 0, alone, and the enemy hits it
//   mate    as called, and 1.4 s later, at 220 life, the enemy hits the Gnoll. Sooner than 0.5 s after the call no bolt came
//   finds   it stands at 0 and sees the enemy itself, the Gnoll stands at the last number
//   alien   as finds, but the Gnoll belongs to the camp of another one, made first 800 west of it
//   hut     as finds, but a Gnoll Hut of the creeps stands there, made first (#2139)
// Whoever shall not see the enemy has an acquisition of 100. For Sleep, which wants two enemies, a second Footman stands
// 850 west of the caster; "lone" leaves it out. What is left of a scene is removed 0.7 s before the next one.
// Rows: spell, how, enemy, its life, the Gnoll's place | "at once" if the caster ordered the spell at that enemy within
// 0.05 s of the sighting or hit, "later" if after it, "-" if not within 0.7 s (mate: of the second hit).
// globals
//     unit co_caster = null
//     unit co_foe = null
//     unit co_gnoll = null
//     unit co_other = null
//     unit co_second = null
//     string array co_spell
//     string array co_how
//     integer array co_type
//     real array co_life
//     real array co_at
//     integer co_scenes = 0
//     integer co_now = 0
//     integer co_phase = 0
//     real co_moment = 0.0
//     real co_order = 0.0
//     timer co_clock = null
//     trigger co_acquire = null
// endglobals
//===========================================================================
function CO_Code takes string s returns integer
    if s == "ACsl" then
        return 'ACsl'
    elseif s == "ACcy" then
        return 'ACcy'
    elseif s == "ACpu" then
        return 'ACpu'
    elseif s == "ACtb" then
        return 'ACtb'
    elseif s == "ACfb" then
        return 'ACfb'
    elseif s == "ACcb" then
        return 'ACcb'
    elseif s == "ACch" then
        return 'ACch'
    elseif s == "ACdr" then
        return 'ACdr'
    elseif s == "ACen" then
        return 'ACen'
    elseif s == "ACcr" then
        return 'ACcr'
    elseif s == "ACpy" then
        return 'ACpy'
    elseif s == "AChx" then
        return 'AChx'
    endif
    return 'Aenr'
endfunction

function CO_Acquired takes nothing returns nothing
    if GetEventTargetUnit() == co_foe and co_moment < 0.0 then
        set co_moment = TimerGetElapsed(co_clock)
    endif
endfunction

function CO_Ordered takes nothing returns nothing
    if GetTriggerUnit() == co_caster and GetOrderTargetUnit() == co_foe and co_order < 0.0 and GetIssuedOrderId() >= 852000 then
        set co_order = TimerGetElapsed(co_clock)
    endif
endfunction

function CO_Add takes string spell, string how, integer foe, real life, real at returns nothing
    set co_spell[co_scenes] = spell
    set co_how[co_scenes] = how
    set co_type[co_scenes] = foe
    set co_life[co_scenes] = life
    set co_at[co_scenes] = at
    set co_scenes = co_scenes + 1
endfunction

function CO_Three takes string spell, string how returns nothing
    call CO_Add(spell, how, 'hfoo', 420.0, 0.0)
    call CO_Add(spell, how, 'hpea', 220.0, 0.0)
    call CO_Add(spell, how, 'Hpal', 650.0, 0.0)
endfunction

function CO_Creep takes integer id, real x returns unit
    local unit u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), id, x, 0.0, 0.0)
    call TriggerRegisterUnitEvent(co_acquire, u, EVENT_UNIT_ACQUIRED_TARGET)
    return u
endfunction

function CO_Creeps takes nothing returns nothing
    local string how = co_how[co_now]
    if how == "alien" then
        set co_other = CO_Creep('ngno', co_at[co_now] - 800.0)
    endif
    if how == "hut" then
        set co_gnoll = CO_Creep('ngnh', co_at[co_now])
    elseif how != "hit" then
        set co_gnoll = CO_Creep('ngno', co_at[co_now])
        if how == "finds" or how == "alien" then
            call SetUnitAcquireRange(co_gnoll, 100.0)
        endif
    endif
    if how == "called" or how == "lone" or how == "mate" then
        set co_caster = CO_Creep('ndth', -450.0)
        call SetUnitAcquireRange(co_caster, 100.0)
    else
        set co_caster = CO_Creep('ndth', 0.0)
        if how == "hit" then
            call SetUnitAcquireRange(co_caster, 100.0)
        endif
    endif
    call UnitRemoveAbility(co_caster, 'ACsl')
    call UnitRemoveAbility(co_caster, 'Anh1')
    call UnitRemoveAbility(co_caster, 'Anh2')
    call UnitRemoveAbility(co_caster, 'ACad')
    call UnitAddAbility(co_caster, CO_Code(co_spell[co_now]))
    call SetUnitState(co_caster, UNIT_STATE_MAX_MANA, 400.0)
    call SetUnitState(co_caster, UNIT_STATE_MANA, 400.0)
endfunction

function CO_Footman takes integer id, real x, real life returns unit
    local unit u = CreateUnit(Player(0), id, x, 0.0, 180.0)
    call SetUnitState(u, UNIT_STATE_LIFE, life)
    call IssueImmediateOrder(u, "holdposition")
    return u
endfunction

function CO_Hit takes unit victim returns nothing
    set co_moment = TimerGetElapsed(co_clock)
    set co_order = -1.0
    call UnitDamageTarget(co_foe, victim, 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, null)
endfunction

function CO_Enemy takes nothing returns nothing
    set co_moment = -1.0
    set co_order = -1.0
    set co_foe = CO_Footman(co_type[co_now], 450.0, co_life[co_now])
    if co_spell[co_now] == "ACsl" and co_how[co_now] != "lone" then
        set co_second = CO_Footman('hfoo', GetUnitX(co_caster) - 850.0, 420.0)
    endif
    if co_how[co_now] == "hit" then
        call CO_Hit(co_caster)
    endif
endfunction

function CO_Report takes nothing returns nothing
    local string foe = "Footman"
    local string said = "-"
    if co_type[co_now] == 'hpea' then
        set foe = "Peasant"
    elseif co_type[co_now] == 'Hpal' then
        set foe = "Paladin"
    endif
    if co_order >= 0.0 and RAbsBJ(co_order - co_moment) < 0.05 then
        set said = "at once"
    elseif co_order >= 0.0 then
        set said = "later"
    endif
    call Preload("PROBE CO " + co_spell[co_now] + " " + co_how[co_now] + " " + foe + " " + I2S(R2I(co_life[co_now])) + " " + I2S(R2I(co_at[co_now])) + " | " + said)
    call RemoveUnit(co_gnoll)
    call RemoveUnit(co_other)
    call RemoveUnit(co_caster)
    call RemoveUnit(co_foe)
    call RemoveUnit(co_second)
    set co_gnoll = null
    set co_other = null
    set co_second = null
endfunction

function CO_Step takes nothing returns nothing
    if co_now >= co_scenes then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("creep-opener.txt")
    elseif co_phase == 0 then
        call CO_Creeps()
        set co_phase = 1
    elseif co_phase == 1 then
        call CO_Enemy()
        set co_phase = 2
    elseif co_phase == 2 and co_how[co_now] == "mate" then
        set co_phase = 3
    elseif co_phase == 3 then
        call SetUnitState(co_foe, UNIT_STATE_LIFE, 220.0)
        call CO_Hit(co_gnoll)
        set co_phase = 4
    else
        call CO_Report()
        set co_phase = 0
        set co_now = co_now + 1
    endif
endfunction

function CO_Scenes takes nothing returns nothing
    // Which enemies each spell wants.
    call CO_Three("ACsl", "called")
    call CO_Three("ACcy", "called")
    call CO_Three("ACpu", "called")
    call CO_Three("ACtb", "called")
    call CO_Three("ACfb", "called")
    call CO_Three("ACcb", "called")
    call CO_Three("ACch", "called")
    call CO_Three("ACdr", "called")
    call CO_Three("ACsl", "hit")
    call CO_Three("ACcy", "hit")
    call CO_Three("ACpu", "hit")
    call CO_Three("ACtb", "hit")
    // Not one of them, though Ensnare is cast in ordinary turns.
    call CO_Three("ACen", "hit")
    call CO_Three("ACcr", "hit")
    call CO_Three("ACpy", "hit")
    call CO_Three("AChx", "hit")
    call CO_Three("Aenr", "hit")
    // Sleep wants a second fighter, the bolts a certain life.
    call CO_Add("ACsl", "lone", 'hfoo', 420.0, 0.0)
    call CO_Add("ACtb", "called", 'hfoo', 149.0, 0.0)
    call CO_Add("ACtb", "called", 'hfoo', 150.0, 0.0)
    call CO_Add("ACtb", "called", 'hfoo', 248.0, 0.0)
    call CO_Add("ACtb", "called", 'hfoo', 252.0, 0.0)
    // A later hit on a mate is another moment.
    call CO_Add("ACtb", "mate", 'hfoo', 420.0, 0.0)
    // An enemy it finds itself.
    call CO_Add("ACsl", "finds", 'hfoo', 420.0, -200.0)
    call CO_Add("ACsl", "finds", 'Hpal', 650.0, -200.0)
    call CO_Add("ACtb", "finds", 'hfoo', 220.0, -200.0)
    call CO_Add("ACtb", "finds", 'Hpal', 650.0, -200.0)
    call CO_Add("ACtb", "finds", 'Hpal', 650.0, -600.0)
    call CO_Add("ACtb", "finds", 'Hpal', 650.0, -660.0)
    call CO_Add("ACcy", "finds", 'hfoo', 420.0, -200.0)
    call CO_Add("ACpu", "finds", 'hfoo', 420.0, -200.0)
    call CO_Add("ACch", "finds", 'hfoo', 420.0, -200.0)
    call CO_Add("ACdr", "finds", 'hfoo', 420.0, -200.0)
    call CO_Add("ACtb", "alien", 'Hpal', 650.0, -200.0)
    call CO_Add("ACtb", "hut", 'Hpal', 650.0, -300.0)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    set co_acquire = CreateTrigger()
    call TriggerAddAction(co_acquire, function CO_Acquired)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CO_Ordered)
    set co_clock = CreateTimer()
    call TimerStart(co_clock, 100000.0, false, null)
    call CO_Scenes()
    call TimerStart(CreateTimer(), 0.7, true, function CO_Step)
endfunction

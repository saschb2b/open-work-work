//===========================================================================
// PROBE (JASS discovery): unit damage and death events and the order triggers run in. A footman of player 0 damages a
// footman of player 1 with UnitDamageTarget, and the event triggers log what they can see:
//   E1 four triggers on the target (four unit-event triggers registered one after another (two conditions and two actions on the first)) each with two
//      conditions and two actions, for one non-lethal hit: order of conditions and actions, whether the event runs inside
//      UnitDamageTarget, GetEventDamage, GetEventDamageSource, the target's life at that moment, GetTriggerUnit.
//   E2 a lethal hit: damaged then death or the reverse, life and dead-ness at each, GetKillingUnit, GetEventDamage.
//   E3 KillUnit, SetUnitState(LIFE, 0), SetUnitState(LIFE, -50), RemoveUnit: which events fire, and with what getters.
//   E4 the damage matrix: 7 attack types x 8 damage types x attack/non-attack against a footman, a Paladin and a
//      Barracks; the event damage and the life really lost for a 100.0 hit.
//   E5 BlzSetEventDamage and the Blz event getters.
// Values are logged as "tag key=value"; B/I/R helpers print booleans, integers and reals with 3 decimals.
// Run: python3 tools/parity/probes/jass-multi.py tools/parity/probes/jass-events.j build/jass/jass-events
//
// globals
//     unit probe_a = null
//     unit probe_b = null
//     real probe_evdmg = -1.0
//     real probe_lifebefore = 0.0
//     integer probe_hits = 0
// endglobals
//===========================================================================
function Probe_P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Probe_B takes boolean b returns string
    if b then
        return "T"
    endif
    return "F"
endfunction

function Probe_R3 takes real r returns string
    return R2SW(r, 1, 3)
endfunction

function Probe_Who takes unit u returns string
    if u == null then
        return "null"
    elseif u == probe_a then
        return "a"
    elseif u == probe_b then
        return "b"
    endif
    return "other"
endfunction

function Probe_Ctx takes string tag returns nothing
    call Probe_P(tag + " dmg=" + Probe_R3(GetEventDamage()) + " src=" + Probe_Who(GetEventDamageSource()) + " trg=" + Probe_Who(GetTriggerUnit()) + " life=" + Probe_R3(GetUnitState(GetTriggerUnit(), UNIT_STATE_LIFE)) + " dead=" + Probe_B(IsUnitType(GetTriggerUnit(), UNIT_TYPE_DEAD)) + " killer=" + Probe_Who(GetKillingUnit()) + " dying=" + Probe_Who(GetDyingUnit()))
endfunction

// ---- E1: order of triggers, conditions and actions ----------------------
function Probe_CondP1a takes nothing returns boolean
    call Probe_P("cond P1a")
    return true
endfunction

function Probe_CondP1b takes nothing returns boolean
    call Probe_P("cond P1b")
    return true
endfunction

function Probe_ActP1a takes nothing returns nothing
    call Probe_Ctx("act P1a")
endfunction

function Probe_ActP1b takes nothing returns nothing
    call Probe_P("act P1b")
endfunction

function Probe_CondU1 takes nothing returns boolean
    call Probe_P("cond U1")
    return true
endfunction

function Probe_ActU1 takes nothing returns nothing
    call Probe_Ctx("act U1")
endfunction

function Probe_CondU2f takes nothing returns boolean
    call Probe_P("cond U2f")
    return false
endfunction

function Probe_CondU2t takes nothing returns boolean
    call Probe_P("cond U2t")
    return true
endfunction

function Probe_ActU2 takes nothing returns nothing
    call Probe_P("act U2 (conditions were f, t)")
endfunction

function Probe_ActP2 takes nothing returns nothing
    call Probe_Ctx("act P2")
endfunction

function Probe_E1 takes nothing returns nothing
    local trigger t
    call Probe_P("E1 begin")
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, probe_b, EVENT_UNIT_DAMAGED)
    call TriggerAddCondition(t, Condition(function Probe_CondP1a))
    call TriggerAddCondition(t, Condition(function Probe_CondP1b))
    call TriggerAddAction(t, function Probe_ActP1a)
    call TriggerAddAction(t, function Probe_ActP1b)
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, probe_b, EVENT_UNIT_DAMAGED)
    call TriggerAddCondition(t, Condition(function Probe_CondU1))
    call TriggerAddAction(t, function Probe_ActU1)
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, probe_b, EVENT_UNIT_DAMAGED)
    call TriggerAddCondition(t, Condition(function Probe_CondU2f))
    call TriggerAddCondition(t, Condition(function Probe_CondU2t))
    call TriggerAddAction(t, function Probe_ActU2)
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, probe_b, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function Probe_ActP2)
    call Probe_P("E1 before hit life=" + Probe_R3(GetUnitState(probe_b, UNIT_STATE_LIFE)))
    call UnitDamageTarget(probe_a, probe_b, 50.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    call Probe_P("E1 after hit life=" + Probe_R3(GetUnitState(probe_b, UNIT_STATE_LIFE)))
    call Probe_P("E1 end")
endfunction

// ---- E2: lethal hit ------------------------------------------------------
function Probe_E2Death takes nothing returns nothing
    call Probe_Ctx("E2 death")
endfunction

function Probe_E2Dmg takes nothing returns nothing
    call Probe_Ctx("E2 damaged")
endfunction

function Probe_E2 takes nothing returns nothing
    local unit v = CreateUnit(Player(1), 'hfoo', 300.0, -4000.0, 0.0)
    local trigger t = CreateTrigger()
    call Probe_P("E2 begin")
    call TriggerRegisterUnitEvent(t, v, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function Probe_E2Dmg)
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, v, EVENT_UNIT_DEATH)
    call TriggerAddAction(t, function Probe_E2Death)
    call SetUnitState(v, UNIT_STATE_LIFE, 10.0)
    call Probe_P("E2 before hit life=" + Probe_R3(GetUnitState(v, UNIT_STATE_LIFE)))
    call UnitDamageTarget(probe_a, v, 50.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
    call Probe_P("E2 after hit life=" + Probe_R3(GetUnitState(v, UNIT_STATE_LIFE)) + " dead=" + Probe_B(IsUnitType(v, UNIT_TYPE_DEAD)))
    call UnitDamageTarget(probe_a, v, 50.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
    call Probe_P("E2 second hit on corpse done")
    call Probe_P("E2 end")
endfunction

// ---- E3: other ways to die ------------------------------------------------
function Probe_E3Death takes nothing returns nothing
    call Probe_Ctx("E3 death")
endfunction

function Probe_E3Dmg takes nothing returns nothing
    call Probe_Ctx("E3 damaged")
endfunction

function Probe_E3One takes string what, integer mode returns nothing
    local unit v = CreateUnit(Player(1), 'hfoo', 300.0, -4000.0, 0.0)
    local trigger t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, v, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function Probe_E3Dmg)
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, v, EVENT_UNIT_DEATH)
    call TriggerAddAction(t, function Probe_E3Death)
    call Probe_P("E3 " + what + " begin")
    if mode == 0 then
        call KillUnit(v)
    elseif mode == 1 then
        call SetUnitState(v, UNIT_STATE_LIFE, 0.0)
    elseif mode == 2 then
        call SetUnitState(v, UNIT_STATE_LIFE, -50.0)
    elseif mode == 3 then
        call SetUnitState(v, UNIT_STATE_LIFE, 0.2)
    elseif mode == 4 then
        call RemoveUnit(v)
    elseif mode == 5 then
        call SetWidgetLife(v, 0.0)
    endif
    call Probe_P("E3 " + what + " after life=" + Probe_R3(GetUnitState(v, UNIT_STATE_LIFE)) + " dead=" + Probe_B(IsUnitType(v, UNIT_TYPE_DEAD)))
endfunction

function Probe_E3 takes nothing returns nothing
    call Probe_E3One("KillUnit", 0)
    call Probe_E3One("life 0", 1)
    call Probe_E3One("life -50", 2)
    call Probe_E3One("life 0.2", 3)
    call Probe_E3One("RemoveUnit", 4)
    call Probe_E3One("SetWidgetLife 0", 5)
endfunction

// ---- E4: the damage matrix -----------------------------------------------
function Probe_Cap takes nothing returns nothing
    set probe_evdmg = GetEventDamage()
endfunction

function Probe_Hit takes unit tgt, string name, boolean atk, attacktype at, integer ati, damagetype dt, integer dti returns nothing
    local real full = GetUnitState(tgt, UNIT_STATE_MAX_LIFE)
    local real lost
    call SetUnitState(tgt, UNIT_STATE_LIFE, full)
    set probe_evdmg = -1.0
    call UnitDamageTarget(probe_a, tgt, 100.0, atk, false, at, dt, WEAPON_TYPE_WHOKNOWS)
    set lost = full - GetUnitState(tgt, UNIT_STATE_LIFE)
    call Probe_P("dm " + name + " atk=" + Probe_B(atk) + " at=" + I2S(ati) + " dt=" + I2S(dti) + " ev=" + Probe_R3(probe_evdmg) + " lost=" + Probe_R3(lost))
endfunction

function Probe_HitDts takes unit tgt, string name, boolean atk, attacktype at, integer ati returns nothing
    call Probe_Hit(tgt, name, atk, at, ati, DAMAGE_TYPE_NORMAL, 4)
    call Probe_Hit(tgt, name, atk, at, ati, DAMAGE_TYPE_ENHANCED, 5)
    call Probe_Hit(tgt, name, atk, at, ati, DAMAGE_TYPE_FIRE, 8)
    call Probe_Hit(tgt, name, atk, at, ati, DAMAGE_TYPE_POISON, 11)
    call Probe_Hit(tgt, name, atk, at, ati, DAMAGE_TYPE_MAGIC, 14)
    call Probe_Hit(tgt, name, atk, at, ati, DAMAGE_TYPE_DEATH, 18)
    call Probe_Hit(tgt, name, atk, at, ati, DAMAGE_TYPE_DEMOLITION, 22)
    call Probe_Hit(tgt, name, atk, at, ati, DAMAGE_TYPE_UNIVERSAL, 26)
endfunction

function Probe_HitAts takes unit tgt, string name, boolean atk returns nothing
    call Probe_HitDts(tgt, name, atk, ATTACK_TYPE_NORMAL, 0)
    call Probe_HitDts(tgt, name, atk, ATTACK_TYPE_MELEE, 1)
    call Probe_HitDts(tgt, name, atk, ATTACK_TYPE_PIERCE, 2)
    call Probe_HitDts(tgt, name, atk, ATTACK_TYPE_SIEGE, 3)
    call Probe_HitDts(tgt, name, atk, ATTACK_TYPE_MAGIC, 4)
    call Probe_HitDts(tgt, name, atk, ATTACK_TYPE_CHAOS, 5)
    call Probe_HitDts(tgt, name, atk, ATTACK_TYPE_HERO, 6)
endfunction

function Probe_E4 takes nothing returns nothing
    local unit foot = CreateUnit(Player(1), 'hfoo', 300.0, -4200.0, 0.0)
    local unit hero = CreateUnit(Player(1), 'Hpal', 600.0, -4200.0, 0.0)
    local unit bar = CreateUnit(Player(1), 'hbar', 900.0, -4200.0, 0.0)
    local trigger t = CreateTrigger()
    call Probe_P("E4 begin armor foot=" + Probe_R3(BlzGetUnitArmor(foot)) + " hero=" + Probe_R3(BlzGetUnitArmor(hero)) + " bar=" + Probe_R3(BlzGetUnitArmor(bar)))
    call TriggerRegisterUnitEvent(t, foot, EVENT_UNIT_DAMAGED)
    call TriggerRegisterUnitEvent(t, hero, EVENT_UNIT_DAMAGED)
    call TriggerRegisterUnitEvent(t, bar, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function Probe_Cap)
    call Probe_HitAts(foot, "foot", true)
    call Probe_HitAts(foot, "foot", false)
    call Probe_HitAts(hero, "hero", true)
    call Probe_HitAts(hero, "hero", false)
    call Probe_HitAts(bar, "bar", true)
    call Probe_HitAts(bar, "bar", false)
    call Probe_P("E4 end")
endfunction

// ---- E5: BlzSetEventDamage ------------------------------------------------
function Probe_E5Act takes nothing returns nothing
    call Probe_P("E5 act dmg=" + Probe_R3(GetEventDamage()) + " life=" + Probe_R3(GetUnitState(GetTriggerUnit(), UNIT_STATE_LIFE)))
    call BlzSetEventDamage(7.0)
    call Probe_P("E5 after set dmg=" + Probe_R3(GetEventDamage()))
endfunction

function Probe_E5 takes nothing returns nothing
    local unit v = CreateUnit(Player(1), 'hfoo', 300.0, -4400.0, 0.0)
    local trigger t = CreateTrigger()
    call Probe_P("E5 begin")
    call TriggerRegisterUnitEvent(t, v, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function Probe_E5Act)
    call UnitDamageTarget(probe_a, v, 100.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
    call Probe_P("E5 life after=" + Probe_R3(GetUnitState(v, UNIT_STATE_LIFE)) + " max=" + Probe_R3(GetUnitState(v, UNIT_STATE_MAX_LIFE)))
    call Probe_P("E5 end")
endfunction

function Probe_End takes nothing returns nothing
    call Probe_P("done S end")
    call PreloadGenEnd("jass-events.txt")
endfunction

function Probe_Run takes nothing returns nothing
    set probe_a = CreateUnit(Player(0), 'hfoo', 300.0, -3000.0, 0.0)
    set probe_b = CreateUnit(Player(1), 'hfoo', 300.0, -4000.0, 0.0)
    call ExecuteFunc("Probe_E1")
    call ExecuteFunc("Probe_E2")
    call ExecuteFunc("Probe_E3")
    call ExecuteFunc("Probe_E5")
    call ExecuteFunc("Probe_E4")
    call TimerStart(CreateTimer(), 1.0, false, function Probe_End)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Run)
endfunction

// #2953: what UnitDamageTarget with 0 or a negative amount sets off. Lost Temple's creeps are removed first. One scene
// each 3.6 s in the open south-west: a victim Footman of Player 1 at (-2700, -3000), its friend 250 north of it and the
// paused source of Player 0 900 east of it (outside their acquisition range), struck 1.8 s after they appeared.
// "PROBE hit" rows: the case, the answer, the damage events ("amount/life then" each), the life before and after, then
// order and steps toward the source of the victim and of the friend 0.02 s, 0.5 s and 1.5 s later, and whether the
// victim sleeps. The attack type is MELEE and the damage type NORMAL unless the case says so. The "point" cases
// deal theirs with UnitDamagePoint, 50 round the victim.
// globals
//     unit zd_victim = null
//     unit zd_friend = null
//     unit zd_source = null
//     widget zd_target = null
//     integer zd_case = 0
//     integer zd_late = 0
//     string zd_row = ""
//     string zd_events = ""
//     string zd_name = ""
//     real zd_amount = 0.0
//     boolean zd_attack = true
//     attacktype zd_atk = null
//     damagetype zd_dmg = null
//     boolean zd_change = false
//     boolean zd_point = false
//     trigger zd_trigger = null
// endglobals

function ZD_Bool takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function ZD_Real takes real r returns string
    if r < 0.0 then
        return "-" + R2SW(-r, 1, 1)
    endif
    return R2SW(r, 1, 1)
endfunction

function ZD_Damaged takes nothing returns nothing
    set zd_events = zd_events + " " + ZD_Real(GetEventDamage()) + "/" + ZD_Real(GetUnitState(GetTriggerUnit(), UNIT_STATE_LIFE))
    if GetEventDamageSource() != zd_source then
        set zd_events = zd_events + "!"
    endif
    if zd_change then
        call BlzSetEventDamage(50.0)
    endif
endfunction

function ZD_Unit takes unit u returns string
    local integer order = GetUnitCurrentOrder(u)
    if u == null then
        return "-"
    endif
    return I2S(order) + "," + I2S(R2I(GetUnitX(u) + 2700.5)) + "," + ZD_Bool(UnitIsSleeping(u))
endfunction

function ZD_Late takes nothing returns nothing
    set zd_late = zd_late + 1
    set zd_row = zd_row + " | " + ZD_Unit(zd_victim) + " " + ZD_Unit(zd_friend)
    if zd_late == 1 then
        call TimerStart(GetExpiredTimer(), 0.48, false, function ZD_Late)
    elseif zd_late == 2 then
        call TimerStart(GetExpiredTimer(), 1.0, false, function ZD_Late)
    else
        call DestroyTimer(GetExpiredTimer())
        call Preload("PROBE late " + I2S(zd_case) + " " + zd_row + " life " + ZD_Real(GetUnitState(zd_victim, UNIT_STATE_LIFE)) + " source " + ZD_Real(GetUnitState(zd_source, UNIT_STATE_LIFE)))
    endif
endfunction

// Sleep's first 2 s (its buff BUsp) take no damage, so that buff goes first.
function ZD_Hit takes nothing returns nothing
    local real before = GetWidgetLife(zd_target)
    local boolean ok = false
    call UnitRemoveAbility(zd_victim, 'BUsp')
    set zd_events = ""
    if zd_point then
        set ok = UnitDamagePoint(zd_source, 0.0, 50.0, -2700.0, -3000.0, zd_amount, zd_attack, false, zd_atk, zd_dmg, WEAPON_TYPE_WHOKNOWS)
    elseif zd_dmg != null then
        set ok = UnitDamageTarget(zd_source, zd_target, zd_amount, zd_attack, false, zd_atk, zd_dmg, WEAPON_TYPE_WHOKNOWS)
    endif
    call Preload("PROBE hit " + I2S(zd_case) + " " + zd_name + " answers " + ZD_Bool(ok) + " events" + zd_events + " life " + ZD_Real(before) + ">" + ZD_Real(GetWidgetLife(zd_target)))
    set zd_row = ""
    set zd_late = 0
    call TimerStart(CreateTimer(), 0.02, false, function ZD_Late)
endfunction

function ZD_Set takes string name, real amount, boolean attack returns nothing
    set zd_name = name
    set zd_amount = amount
    set zd_attack = attack
endfunction

function ZD_Replace takes integer p, integer id returns nothing
    call RemoveUnit(zd_victim)
    set zd_victim = CreateUnit(Player(p), id, -2700.0, -3000.0, 0.0)
    set zd_target = zd_victim
endfunction

function ZD_Source takes integer p, integer id, real gap returns nothing
    call RemoveUnit(zd_source)
    set zd_source = CreateUnit(Player(p), id, -2700.0 + gap, -3000.0, 180.0)
    call PauseUnit(zd_source, true)
endfunction

// What differs from the plain scene.
function ZD_Case takes integer n returns nothing
    local unit u
    if n == 0 then
        call ZD_Set("5 attack", 5.0, true)
    elseif n == 1 then
        call ZD_Set("0 attack", 0.0, true)
    elseif n == 2 then
        call ZD_Set("0 no attack", 0.0, false)
    elseif n == 3 then
        call ZD_Set("0 magic", 0.0, false)
        set zd_atk = ATTACK_TYPE_MAGIC
        set zd_dmg = DAMAGE_TYPE_MAGIC
    elseif n == 4 then
        call ZD_Set("-5 melee", -5.0, true)
        call SetUnitState(zd_victim, UNIT_STATE_LIFE, 300.0)
    elseif n == 5 then
        call ZD_Set("-5 spells", -5.0, true)
        call SetUnitState(zd_victim, UNIT_STATE_LIFE, 300.0)
        set zd_atk = ATTACK_TYPE_NORMAL
    elseif n == 6 then
        call ZD_Set("40 at the invulnerable", 40.0, true)
        call SetUnitInvulnerable(zd_victim, true)
    elseif n == 7 then
        call ZD_Set("0 magic at a Spell Breaker", 0.0, false)
        call ZD_Replace(1, 'hspt')
        set zd_atk = ATTACK_TYPE_MAGIC
        set zd_dmg = DAMAGE_TYPE_MAGIC
    elseif n == 8 then
        call ZD_Set("0 by its own player", 0.0, true)
        call ZD_Source(1, 'hfoo', 900.0)
    elseif n == 9 then
        call ZD_Set("0 at a creep", 0.0, true)
        call ZD_Replace(PLAYER_NEUTRAL_AGGRESSIVE, 'nkob')
        call RemoveUnit(zd_friend)
        set zd_friend = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkob', -2700.0, -2750.0, 0.0)
    elseif n == 10 then
        call ZD_Set("0 at a sleeping creep", 0.0, true)
        call ZD_Replace(PLAYER_NEUTRAL_AGGRESSIVE, 'nkob')
        call RemoveUnit(zd_friend)
        set zd_friend = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkob', -2700.0, -2750.0, 0.0)
        call UnitAddSleepPerm(zd_victim, true)
        call UnitAddSleepPerm(zd_friend, true)
    elseif n == 11 then
        call ZD_Set("5 at a sleeping creep", 5.0, true)
        call ZD_Replace(PLAYER_NEUTRAL_AGGRESSIVE, 'nkob')
        call RemoveUnit(zd_friend)
        set zd_friend = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkob', -2700.0, -2750.0, 0.0)
        call UnitAddSleepPerm(zd_victim, true)
        call UnitAddSleepPerm(zd_friend, true)
    elseif n == 12 or n == 13 then
        if n == 12 then
            call ZD_Set("0 under Sleep", 0.0, true)
        else
            call ZD_Set("5 under Sleep", 5.0, true)
        endif
        set u = CreateUnit(Player(0), 'Udre', -2300.0, -3300.0, 90.0)
        call SelectHeroSkill(u, 'AUsl')
        call IssueTargetOrder(u, "sleep", zd_victim)
        call UnitApplyTimedLife(u, 'BTLF', 1.6)
    elseif n == 14 or n == 15 then
        if n == 14 then
            call ZD_Set("0 under Healing Salve", 0.0, true)
        else
            call ZD_Set("5 under Healing Salve", 5.0, true)
        endif
        call ZD_Replace(1, 'Hpal')
        call SetUnitState(zd_victim, UNIT_STATE_LIFE, 100.0)
        call UnitUseItemTarget(zd_victim, UnitAddItemById(zd_victim, 'hslv'), zd_victim)
    elseif n == 16 then
        call ZD_Set("0 changed to 50", 0.0, true)
        set zd_change = true
    elseif n == 17 then
        call ZD_Set("0 at the dead", 0.0, true)
        call KillUnit(zd_victim)
    elseif n == 18 then
        call ZD_Set("5 at the dead", 5.0, true)
        call KillUnit(zd_victim)
    elseif n == 19 then
        call ZD_Set("0 under Thorns", 0.0, true)
        call UnitAddAbility(zd_victim, 'AEah')
        call ZD_Source(0, 'hfoo', 90.0)
        call PauseUnit(zd_victim, true)
    elseif n == 20 then
        call ZD_Set("5 under Thorns", 5.0, true)
        call UnitAddAbility(zd_victim, 'AEah')
        call ZD_Source(0, 'hfoo', 90.0)
        call PauseUnit(zd_victim, true)
    elseif n == 21 then
        call ZD_Set("0 at a Farm", 0.0, true)
        call ZD_Replace(1, 'hhou')
    elseif n == 22 then
        call ZD_Set("0 at an item", 0.0, true)
        set zd_target = CreateItem('phea', -2900.0, -3000.0)
    elseif n == 23 then
        call ZD_Set("0 at a tree", 0.0, true)
        set zd_target = CreateDestructable('LTlt', -2900.0, -3200.0, 0.0, 1.0, 0)
    elseif n == 24 then
        call ZD_Set("0 by no one", 0.0, true)
        call RemoveUnit(zd_source)
        set zd_source = null
    elseif n == 25 then
        call ZD_Set("nothing", 0.0, true)
        set zd_dmg = null
    elseif n == 26 then
        call ZD_Set("0 at the point", 0.0, true)
        set zd_point = true
    elseif n == 27 then
        call ZD_Set("-5 spells at the point", -5.0, true)
        call SetUnitState(zd_victim, UNIT_STATE_LIFE, 300.0)
        set zd_atk = ATTACK_TYPE_NORMAL
        set zd_point = true
    elseif n == 28 then
        call ZD_Set("5 at the point", 5.0, true)
        set zd_point = true
    elseif n == 29 then
        call ZD_Set("-5 melee at the point", -5.0, true)
        call SetUnitState(zd_victim, UNIT_STATE_LIFE, 300.0)
        set zd_point = true
    endif
    set u = null
endfunction

function ZD_Next takes nothing returns nothing
    call RemoveUnit(zd_victim)
    call RemoveUnit(zd_friend)
    call RemoveUnit(zd_source)
    if zd_case > 29 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("zero-damage.txt")
        return
    endif
    set zd_victim = CreateUnit(Player(1), 'hfoo', -2700.0, -3000.0, 0.0)
    set zd_friend = CreateUnit(Player(1), 'hfoo', -2700.0, -2750.0, 0.0)
    set zd_source = CreateUnit(Player(0), 'hfoo', -1800.0, -3000.0, 180.0)
    call PauseUnit(zd_source, true)
    set zd_target = zd_victim
    set zd_atk = ATTACK_TYPE_MELEE
    set zd_dmg = DAMAGE_TYPE_NORMAL
    set zd_change = false
    set zd_point = false
    call ZD_Case(zd_case)
    if zd_trigger != null then
        call DestroyTrigger(zd_trigger)
    endif
    set zd_trigger = CreateTrigger()
    call TriggerRegisterUnitEvent(zd_trigger, zd_victim, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(zd_trigger, function ZD_Damaged)
    call TimerStart(CreateTimer(), 1.8, false, function ZD_Hit)
    set zd_case = zd_case + 1
endfunction

function ZD_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function ZD_Remove)
    call DestroyGroup(g)
    call TimerStart(CreateTimer(), 3.6, true, function ZD_Next)
endfunction

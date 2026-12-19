//===========================================================================
// PROBE (#3070): "attackonce" (851985) and "attackground" (851984) by script. One case every 6 s: a fresh unit of Player 0
// at (-1000, 0) gets the order at a target `gap` east of it. A row holds the answer, the events in the call (i, p, t: the
// issued order; a: the target is attacked; h: it is hurt) and the order right after it, then what happened until 5.9 s:
// each change of the current order, the later events, the blows and how far the unit ended from its start (in 50s).
// Acquisition is off, except in "alert" rounds. "evades" rounds set twelve pairs against Demon Hunters with Evasion.
//
// globals
//     string array ao_who
//     string array ao_kind
//     string array ao_how
//     real array ao_gap
//     integer ao_n = 0
//     integer ao_at = -1
//     unit ao_unit = null
//     unit ao_foe = null
//     widget ao_aim = null
//     string ao_row = ""
//     string ao_log = ""
//     integer ao_cur = 0
//     integer ao_blows = 0
//     group ao_old = null
//     item ao_item = null
//     destructable ao_tree = null
//     trigger ao_hurt = null
//     unit array ao_hero
//     unit array ao_dodger
//     integer array ao_swings
//     integer array ao_hits
// endglobals
//===========================================================================
function AO_Add takes string who, string how, string kind, real gap returns nothing
    set ao_who[ao_n] = who
    set ao_how[ao_n] = how
    set ao_kind[ao_n] = kind
    set ao_gap[ao_n] = gap
    set ao_n = ao_n + 1
endfunction

function AO_Order takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    if GetTriggerUnit() != ao_unit then
        return
    endif
    if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set ao_log = ao_log + " p" + I2S(GetIssuedOrderId())
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set ao_log = ao_log + " t" + I2S(GetIssuedOrderId())
    else
        set ao_log = ao_log + " i" + I2S(GetIssuedOrderId())
    endif
endfunction

function AO_Attacked takes nothing returns nothing
    local integer i = 0
    if GetAttacker() == ao_unit then
        set ao_log = ao_log + " a"
    endif
    loop
        exitwhen i > 11
        if ao_hero[i] != null and GetAttacker() == ao_hero[i] then
            set ao_swings[i] = ao_swings[i] + 1
        endif
        set i = i + 1
    endloop
endfunction

function AO_Hurt takes nothing returns nothing
    local integer i = 0
    if GetEventDamageSource() == ao_unit then
        set ao_log = ao_log + " h"
        set ao_blows = ao_blows + 1
    endif
    loop
        exitwhen i > 11
        if ao_hero[i] != null and GetEventDamageSource() == ao_hero[i] and GetEventDamage() > 0.0 then
            set ao_hits[i] = ao_hits[i] + 1
        endif
        set i = i + 1
    endloop
endfunction

function AO_Poll takes nothing returns nothing
    if ao_unit != null and GetUnitCurrentOrder(ao_unit) != ao_cur then
        set ao_cur = GetUnitCurrentOrder(ao_unit)
        set ao_log = ao_log + " " + I2S(ao_cur)
    endif
endfunction

function AO_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function AO_Pairs takes nothing returns nothing
    local integer i = 0
    local integer missed = 0
    local integer again = 0
    local integer busy = 0
    loop
        exitwhen i > 11
        if ao_hits[i] == 0 then
            set missed = missed + 1
        endif
        if ao_swings[i] > 1 then
            set again = again + 1
        endif
        if GetUnitCurrentOrder(ao_hero[i]) != 0 then
            set busy = busy + 1
        endif
        set ao_hero[i] = null
        set i = i + 1
    endloop
    set ao_row = ao_row + " anymiss=" + I2S(IntegerTertiaryOp(missed > 0, 1, 0)) + " again=" + I2S(again) + " busy=" + I2S(busy)
endfunction

function AO_Close takes nothing returns nothing
    if ao_at < 0 then
        return
    endif
    if ao_kind[ao_at] == "evades" then
        call AO_Pairs()
        call Preload("PROBE " + ao_row)
        return
    endif
    call Preload("PROBE " + ao_row + " |" + ao_log + " blows=" + I2S(ao_blows) + " off=" + I2S(50 * R2I((GetUnitX(ao_unit) + 1000.0) / 50.0 + 100.5) - 5000))
endfunction

function AO_Clear takes nothing returns nothing
    set ao_unit = null
    call GroupEnumUnitsInRange(ao_old, -800.0, 0.0, 2600.0, null)
    call ForGroup(ao_old, function AO_Remove)
    if ao_item != null then
        call RemoveItem(ao_item)
        set ao_item = null
    endif
    if ao_tree != null then
        call RemoveDestructable(ao_tree)
        set ao_tree = null
    endif
    set ao_aim = null
    set ao_foe = null
endfunction

function AO_Foe takes integer owner, integer id, real x returns unit
    local unit u = CreateUnit(Player(owner), id, x, 0.0, 180.0)
    call SetUnitAcquireRange(u, 0.0)
    call TriggerRegisterUnitEvent(ao_hurt, u, EVENT_UNIT_DAMAGED)
    return u
endfunction

function AO_Target takes string k, real x returns nothing
    if k == "item" then
        set ao_item = CreateItem('ratf', x, 0.0)
        set ao_aim = ao_item
    elseif k == "tree" then
        set ao_tree = CreateDestructable('LTlt', x, 0.0, 270.0, 1.0, 0)
        set ao_aim = ao_tree
    elseif k == "enemyfarm" then
        set ao_foe = AO_Foe(1, 'hhou', x)
    elseif k == "own" then
        set ao_foe = AO_Foe(0, 'hfoo', x)
    elseif k == "passive" then
        set ao_foe = AO_Foe(PLAYER_NEUTRAL_PASSIVE, 'hfoo', x)
    elseif k == "flyer" then
        set ao_foe = AO_Foe(1, 'hgry', x)
    elseif k != "none" then
        set ao_foe = AO_Foe(1, 'hfoo', x)
    endif
    if ao_foe != null then
        set ao_aim = ao_foe
        if k != "walks" then
            call PauseUnit(ao_foe, true)
        endif
    endif
    if k == "invulnerable" then
        call SetUnitInvulnerable(ao_foe, true)
    elseif k == "dead" then
        call KillUnit(ao_foe)
    elseif k == "weak" then
        call SetWidgetLife(ao_foe, 1.0)
    elseif k == "walks" then
        call IssuePointOrder(ao_foe, "move", x + 1600.0, 0.0)
    endif
endfunction

function AO_Give takes string how, real x returns boolean
    local boolean b = false
    local group g
    if how == "id" then
        set b = IssueTargetOrderById(ao_unit, 851985, ao_aim)
    elseif how == "once" then
        set b = IssueTargetOrder(ao_unit, "attackonce", ao_aim)
    elseif how == "group" then
        set g = CreateGroup()
        call GroupAddUnit(g, ao_unit)
        set b = GroupTargetOrder(g, "attackonce", ao_aim)
        call DestroyGroup(g)
    elseif how == "twice" then
        set b = IssueTargetOrder(ao_unit, "attackonce", ao_aim)
        set b = IssueTargetOrder(ao_unit, "attackonce", ao_aim)
    elseif how == "fighting" then
        set b = IssueTargetOrder(ao_unit, "attack", ao_aim)
        set b = IssueTargetOrder(ao_unit, "attackonce", ao_aim)
    elseif how == "oncepoint" then
        set b = IssuePointOrder(ao_unit, "attackonce", x, 0.0)
    elseif how == "oncenone" then
        set b = IssueImmediateOrder(ao_unit, "attackonce")
    elseif how == "ground" then
        set b = IssueTargetOrder(ao_unit, "attackground", ao_aim)
    elseif how == "groundpoint" then
        set b = IssuePointOrder(ao_unit, "attackground", x, 0.0)
    elseif how == "groundnone" then
        set b = IssueImmediateOrder(ao_unit, "attackground")
    endif
    set g = null
    return b
endfunction

function AO_Evade takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 11
        set ao_hero[i] = CreateUnit(Player(0), 'hfoo', -1400.0 + 300.0 * ModuloInteger(i, 4), -400.0 + 400.0 * (i / 4), 0.0)
        set ao_dodger[i] = CreateUnit(Player(1), 'Edem', GetUnitX(ao_hero[i]) + 100.0, GetUnitY(ao_hero[i]), 180.0)
        call SetHeroLevel(ao_dodger[i], 10, false)
        call SelectHeroSkill(ao_dodger[i], 'AEev')
        call SelectHeroSkill(ao_dodger[i], 'AEev')
        call SelectHeroSkill(ao_dodger[i], 'AEev')
        call SetUnitAcquireRange(ao_hero[i], 0.0)
        call TriggerRegisterUnitEvent(ao_hurt, ao_dodger[i], EVENT_UNIT_DAMAGED)
        call PauseUnit(ao_dodger[i], true)
        set ao_swings[i] = 0
        set ao_hits[i] = 0
        call IssueTargetOrder(ao_hero[i], "attackonce", ao_dodger[i])
        set i = i + 1
    endloop
    set ao_row = I2S(ao_at) + " evades"
endfunction

function AO_Next takes nothing returns nothing
    local boolean b
    local real x
    local string w
    call AO_Close()
    call AO_Clear()
    set ao_at = ao_at + 1
    if ao_at >= ao_n then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("attack-once.txt")
        return
    endif
    if ao_kind[ao_at] == "evades" then
        call AO_Evade()
        return
    endif
    set w = ao_who[ao_at]
    set x = -1000.0 + ao_gap[ao_at]
    call AO_Target(ao_kind[ao_at], x)
    set ao_unit = CreateUnit(Player(0), UnitId(w), -1000.0, 0.0, 0.0)
    if ao_kind[ao_at] != "alert" then
        call SetUnitAcquireRange(ao_unit, 0.0)
    endif
    set ao_log = ""
    set ao_blows = 0
    set b = AO_Give(ao_how[ao_at], x)
    set ao_row = I2S(ao_at) + " " + w + " " + ao_how[ao_at] + " " + ao_kind[ao_at] + " " + I2S(R2I(ao_gap[ao_at]))
    if b then
        set ao_row = ao_row + " T"
    else
        set ao_row = ao_row + " F"
    endif
    set ao_cur = GetUnitCurrentOrder(ao_unit)
    set ao_row = ao_row + ao_log + " cur=" + I2S(ao_cur)
    set ao_log = ""
endfunction

function AO_Listen takes playerunitevent e, integer p, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(p), e, null)
    call TriggerAddAction(t, c)
endfunction

function AO_List takes nothing returns nothing
    call AO_Add("footman", "once", "enemy", 300.0)
    call AO_Add("footman", "id", "enemy", 300.0)
    call AO_Add("footman", "once", "enemy", 100.0)
    call AO_Add("footman", "once", "enemyfarm", 300.0)
    call AO_Add("footman", "once", "own", 300.0)
    call AO_Add("footman", "once", "passive", 300.0)
    call AO_Add("footman", "once", "walks", 300.0)
    call AO_Add("footman", "once", "weak", 300.0)
    call AO_Add("footman", "once", "alert", 300.0)
    call AO_Add("footman", "once", "flyer", 300.0)
    call AO_Add("footman", "once", "invulnerable", 300.0)
    call AO_Add("footman", "once", "dead", 300.0)
    call AO_Add("footman", "once", "item", 300.0)
    call AO_Add("footman", "once", "tree", 300.0)
    call AO_Add("footman", "group", "enemy", 300.0)
    call AO_Add("footman", "twice", "enemy", 100.0)
    call AO_Add("footman", "fighting", "enemy", 100.0)
    call AO_Add("footman", "oncepoint", "enemy", 300.0)
    call AO_Add("footman", "oncenone", "enemy", 300.0)
    call AO_Add("rifleman", "once", "enemy", 600.0)
    call AO_Add("rifleman", "once", "flyer", 600.0)
    call AO_Add("peasant", "once", "enemy", 300.0)
    call AO_Add("sheep", "once", "enemy", 300.0)
    call AO_Add("guardtower", "once", "enemy", 300.0)
    call AO_Add("guardtower", "once", "enemy", 1200.0)
    call AO_Add("mortarteam", "once", "enemy", 600.0)
    call AO_Add("mortarteam", "once", "tree", 600.0)
endfunction

function AO_List2 takes nothing returns nothing
    call AO_Add("mortarteam", "ground", "enemy", 600.0)
    call AO_Add("mortarteam", "ground", "enemyfarm", 600.0)
    call AO_Add("mortarteam", "ground", "item", 600.0)
    call AO_Add("mortarteam", "ground", "tree", 600.0)
    call AO_Add("mortarteam", "ground", "walks", 600.0)
    call AO_Add("mortarteam", "groundpoint", "enemy", 600.0)
    call AO_Add("mortarteam", "groundpoint", "enemy", 1400.0)
    call AO_Add("mortarteam", "groundnone", "enemy", 600.0)
    call AO_Add("footman", "ground", "enemy", 300.0)
    call AO_Add("footman", "groundpoint", "enemy", 300.0)
    call AO_Add("footman", "once", "evades", 100.0)
endfunction

function Probe_Start takes nothing returns nothing
    set ao_old = CreateGroup()
    set ao_hurt = CreateTrigger()
    call TriggerAddAction(ao_hurt, function AO_Hurt)
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call AO_Listen(EVENT_PLAYER_UNIT_ISSUED_ORDER, 0, function AO_Order)
    call AO_Listen(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, 0, function AO_Order)
    call AO_Listen(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, 0, function AO_Order)
    call AO_Listen(EVENT_PLAYER_UNIT_ATTACKED, 0, function AO_Attacked)
    call AO_Listen(EVENT_PLAYER_UNIT_ATTACKED, 1, function AO_Attacked)
    call AO_Listen(EVENT_PLAYER_UNIT_ATTACKED, PLAYER_NEUTRAL_PASSIVE, function AO_Attacked)
    call ExecuteFunc("AO_List")
    call ExecuteFunc("AO_List2")
    call TimerStart(CreateTimer(), 0.05, true, function AO_Poll)
    call TimerStart(CreateTimer(), 6.0, true, function AO_Next)
endfunction

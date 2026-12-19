// #3065: what becomes of the orders spell-order-forms.j only asked about. One case every 2.4 s on a fresh caster of
// Player 0 at (-1000, 0), read 2.2 s after its order: whether the caster lives, how far it came and its order then.
//   Kaboom! of a Clockwerk Goblin (enemy, neutral) and of a Sapper (no side) at widgets 300 and 60 away, and at one
//   that walks off.
//   Breath of Frost at a unit, at a point and at nothing.
//   Spells whose list names `neutral` at a Neutral Passive unit. A pit's sacrifice of an Acolyte 300 away.
//   A group and a point spell; the neutral and the instant order natives.
// globals
//     integer array sr_caster
//     integer array sr_abil
//     string array sr_order
//     string array sr_how
//     string array sr_kind
//     real array sr_gap
//     integer sr_n = 0
//     integer sr_at = -1
//     unit sr_unit = null
//     unit sr_mate = null
//     widget sr_aim = null
//     unit sr_foe = null
//     item sr_item = null
//     destructable sr_tree = null
//     string sr_log = ""
//     string sr_row = ""
//     group sr_old = null
// endglobals

function SR_Add takes integer caster, integer abil, string order, string how, string kind, real gap returns nothing
    set sr_caster[sr_n] = caster
    set sr_abil[sr_n] = abil
    set sr_order[sr_n] = order
    set sr_how[sr_n] = how
    set sr_kind[sr_n] = kind
    set sr_gap[sr_n] = gap
    set sr_n = sr_n + 1
endfunction

function SR_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = ""
    if GetTriggerUnit() != sr_unit then
        return
    endif
    if e == EVENT_PLAYER_UNIT_ISSUED_ORDER then
        set s = " i" + I2S(GetIssuedOrderId())
    elseif e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = " p" + I2S(GetIssuedOrderId())
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = " t" + I2S(GetIssuedOrderId())
    elseif e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set s = " channel"
        if GetSpellTargetUnit() != null then
            set s = s + "@" + UnitId2String(GetUnitTypeId(GetSpellTargetUnit()))
        endif
    elseif e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        set s = " effect"
    elseif e == EVENT_PLAYER_UNIT_SPELL_FINISH then
        set s = " finish"
    elseif e == EVENT_PLAYER_UNIT_SPELL_ENDCAST then
        set s = " endcast"
    endif
    set sr_log = sr_log + s
endfunction

function SR_Remove takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) != 'htow' then
        call RemoveUnit(GetEnumUnit())
    endif
endfunction

function SR_Clear takes nothing returns nothing
    call GroupEnumUnitsInRange(sr_old, -800.0, 0.0, 1200.0, null)
    call ForGroup(sr_old, function SR_Remove)
    if sr_item != null then
        call RemoveItem(sr_item)
        set sr_item = null
    endif
    if sr_tree != null then
        call RemoveDestructable(sr_tree)
        set sr_tree = null
    endif
    set sr_foe = null
    set sr_aim = null
endfunction

function SR_After takes nothing returns nothing
    local string s = sr_row + sr_log
    if GetWidgetLife(sr_unit) < 0.5 then
        set s = s + " dead"
    endif
    set s = s + " at " + R2SW(GetUnitX(sr_unit) + 1000.0, 1, 0) + "," + R2SW(GetUnitY(sr_unit), 1, 0)
    set s = s + " cur=" + I2S(GetUnitCurrentOrder(sr_unit)) + " aim=" + R2SW(GetWidgetLife(sr_aim), 1, 0)
    call Preload(s)
endfunction

function SR_Foe takes string k, real x returns nothing
    local player p = Player(1)
    local integer id = 'hfoo'
    if k == "own" or k == "acolyte" then
        set p = Player(0)
    elseif k == "passive" then
        set p = Player(PLAYER_NEUTRAL_PASSIVE)
    elseif k == "hostile" then
        set p = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    endif
    if k == "flyer" then
        set id = 'hgry'
    elseif k == "acolyte" then
        set id = 'uaco'
    endif
    set sr_foe = CreateUnit(p, id, x, 0.0, 180.0)
    call SetUnitX(sr_foe, x)
    call SetUnitY(sr_foe, 0.0)
    call UnitRemoveAbility(sr_foe, 'Aatk')
    if k == "invulnerable" then
        call SetUnitInvulnerable(sr_foe, true)
    elseif k == "dead" then
        call KillUnit(sr_foe)
    endif
    set sr_aim = sr_foe
endfunction

function SR_Order takes string how, string order returns boolean
    local real x = GetWidgetX(sr_aim)
    local real y = GetWidgetY(sr_aim)
    local group g
    if how == "point" then
        return IssuePointOrder(sr_unit, order, x, y)
    elseif how == "none" then
        return IssueImmediateOrder(sr_unit, order)
    elseif how == "group" then
        set g = CreateGroup()
        call GroupAddUnit(g, sr_unit)
        return GroupTargetOrder(g, order, sr_aim)
    elseif how == "ntarget" then
        return IssueNeutralTargetOrder(Player(0), sr_unit, order, sr_aim)
    elseif how == "npoint" then
        return IssueNeutralPointOrder(Player(0), sr_unit, order, x, y)
    elseif how == "nnone" then
        return IssueNeutralImmediateOrder(Player(0), sr_unit, order)
    elseif how == "itarget" then
        return IssueInstantTargetOrder(sr_unit, order, sr_aim, sr_mate)
    elseif how == "ipoint" then
        return IssueInstantPointOrder(sr_unit, order, x, y, sr_mate)
    endif
    return IssueTargetOrder(sr_unit, order, sr_aim)
endfunction

function SR_Next takes nothing returns nothing
    local string k
    local real x
    local boolean b
    if sr_at >= 0 then
        call SR_Clear()
    endif
    set sr_at = sr_at + 1
    if sr_at >= sr_n then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("spell-order-rest.txt")
        return
    endif
    set k = sr_kind[sr_at]
    set x = -1000.0 + sr_gap[sr_at]
    set sr_unit = CreateUnit(Player(0), sr_caster[sr_at], -1000.0, 0.0, 0.0)
    set sr_mate = CreateUnit(Player(0), 'hfoo', -1600.0, 0.0, 0.0)
    if IsUnitType(sr_unit, UNIT_TYPE_HERO) then
        call SetHeroLevel(sr_unit, 10, false)
    endif
    if sr_abil[sr_at] != 0 then
        call UnitAddAbility(sr_unit, sr_abil[sr_at])
    endif
    call SetUnitState(sr_unit, UNIT_STATE_MANA, GetUnitState(sr_unit, UNIT_STATE_MAX_MANA))
    if k == "item" then
        set sr_item = CreateItem('ratf', x, 0.0)
        set sr_aim = sr_item
    elseif k == "tree" then
        set sr_tree = CreateDestructable('LTlt', x, 0.0, 270.0, 1.0, 0)
        set sr_aim = sr_tree
    elseif k == "self" then
        set sr_aim = sr_unit
    else
        call SR_Foe(k, x)
    endif
    set sr_log = ""
    set b = SR_Order(sr_how[sr_at], sr_order[sr_at])
    if sr_how[sr_at] == "walks" then
        call IssuePointOrder(sr_foe, "move", x, 450.0)
    endif
    set sr_row = "PROBE " + I2S(sr_at) + " " + UnitId2String(sr_caster[sr_at]) + " " + sr_order[sr_at] + " " + sr_how[sr_at] + " " + k + " " + R2SW(sr_gap[sr_at], 1, 0)
    if b then
        set sr_row = sr_row + " T"
    else
        set sr_row = sr_row + " F"
    endif
    set sr_row = sr_row + " cur=" + I2S(GetUnitCurrentOrder(sr_unit)) + sr_log + " |"
    set sr_log = ""
    call TimerStart(CreateTimer(), 2.2, false, function SR_After)
endfunction

function SR_Kaboom takes integer bomber, real gap returns nothing
    call SR_Add(bomber, 0, "selfdestruct", "target", "own", gap)
    call SR_Add(bomber, 0, "selfdestruct", "target", "invulnerable", gap)
    call SR_Add(bomber, 0, "selfdestruct", "target", "flyer", gap)
    call SR_Add(bomber, 0, "selfdestruct", "target", "dead", gap)
    call SR_Add(bomber, 0, "selfdestruct", "target", "enemy", gap)
    call SR_Add(bomber, 0, "selfdestruct", "target", "item", gap)
    call SR_Add(bomber, 0, "selfdestruct", "target", "tree", gap)
endfunction

function SR_List takes nothing returns nothing
    call SR_Kaboom('ncgb', 300.0)
    call SR_Kaboom('ngsp', 300.0)
    call SR_Kaboom('ncgb', 60.0)
    call SR_Add('ncgb', 0, "selfdestruct", "target", "self", 0.0)
    call SR_Add('ngsp', 0, "selfdestruct", "target", "self", 0.0)
    call SR_Add('ngsp', 0, "selfdestruct", "walks", "flyer", 300.0)
    call SR_Add('ngsp', 0, "selfdestruct", "walks", "enemy", 300.0)
    call SR_Add('Hpal', 'ACbf', "breathoffrost", "target", "enemy", 300.0)
    call SR_Add('Hpal', 'ACbf', "breathoffrost", "target", "own", 300.0)
    call SR_Add('Hpal', 'ACbf', "breathoffrost", "point", "enemy", 300.0)
    call SR_Add('Hpal', 'ACbf', "breathoffrost", "none", "enemy", 300.0)
    call SR_Add('Hpal', 'ACbf', "breathoffrost", "target", "flyer", 300.0)
endfunction

function SR_List2 takes nothing returns nothing
    call SR_Add('Hpal', 'ACls', "lightningshield", "target", "passive", 200.0)
    call SR_Add('okod', 0, "devour", "target", "passive", 100.0)
    call SR_Add('Hpal', 'AHmt', "massteleport", "target", "passive", 200.0)
    call SR_Add('Hpal', 'AHmt', "massteleport", "target", "hostile", 200.0)
    call SR_Add('usap', 0, "sacrifice", "target", "acolyte", 300.0)
    call SR_Add('Hpal', 'AHfs', "flamestrike", "group", "enemy", 300.0)
    call SR_Add('Hpal', 'AHtb', "thunderbolt", "group", "enemy", 300.0)
    call SR_Add('Hpal', 'AHtb', "thunderbolt", "ntarget", "enemy", 300.0)
    call SR_Add('Hpal', 'AHfs', "flamestrike", "ntarget", "enemy", 300.0)
    call SR_Add('Hpal', 'AHfs', "flamestrike", "npoint", "enemy", 300.0)
    call SR_Add('Hpal', 'AHtc', "thunderclap", "nnone", "enemy", 300.0)
    call SR_Add('Hpal', 'AHtb', "thunderbolt", "itarget", "enemy", 300.0)
    call SR_Add('Hpal', 'AHfs', "flamestrike", "itarget", "enemy", 300.0)
    call SR_Add('Hpal', 'AHfs', "flamestrike", "ipoint", "enemy", 300.0)
    call SR_Add('Hpal', 0, "move", "itarget", "enemy", 300.0)
endfunction

function SR_Listen takes playerunitevent e returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, function SR_Event)
endfunction

function Probe_Start takes nothing returns nothing
    set sr_old = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call SR_Listen(EVENT_PLAYER_UNIT_ISSUED_ORDER)
    call SR_Listen(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER)
    call SR_Listen(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER)
    call SR_Listen(EVENT_PLAYER_UNIT_SPELL_CHANNEL)
    call SR_Listen(EVENT_PLAYER_UNIT_SPELL_EFFECT)
    call SR_Listen(EVENT_PLAYER_UNIT_SPELL_FINISH)
    call SR_Listen(EVENT_PLAYER_UNIT_SPELL_ENDCAST)
    call ExecuteFunc("SR_List")
    call ExecuteFunc("SR_List2")
    call TimerStart(CreateTimer(), 2.4, true, function SR_Next)
endfunction

// #3037: what GroupTargetOrder, GroupTargetOrderById and GroupPointOrder do by order and by target. One case every
// 0.9 s with a fresh group of Player 0 at (-1000, 0), the target 500 east of it. A row holds the native's answer, each
// unit's issued events and current order right after the call, and how many units had left their place 0.7 s later.
// globals
//     string array go_order
//     string array go_kind
//     string array go_who
//     string array go_how
//     integer go_n = 0
//     integer go_at = -1
//     unit array go_unit
//     string array go_log
//     real array go_x
//     real array go_y
//     integer go_count = 0
//     group go_group = null
//     group go_old = null
//     widget go_aim = null
//     unit go_mine = null
//     item go_item = null
//     destructable go_tree = null
//     string go_row = ""
// endglobals

function GO_Add takes string who, string how, string order, string kind returns nothing
    set go_who[go_n] = who
    set go_how[go_n] = how
    set go_order[go_n] = order
    set go_kind[go_n] = kind
    set go_n = go_n + 1
endfunction

function GO_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = " i"
    local integer i = 0
    if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = " p"
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = " t"
    endif
    loop
        exitwhen i >= go_count
        if go_unit[i] == GetTriggerUnit() then
            set go_log[i] = go_log[i] + s + I2S(GetIssuedOrderId())
        endif
        set i = i + 1
    endloop
endfunction

function GO_Remove takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) != 'htow' then
        call RemoveUnit(GetEnumUnit())
    endif
endfunction

function GO_Clear takes nothing returns nothing
    call GroupEnumUnitsInRange(go_old, -800.0, 0.0, 1200.0, null)
    call ForGroup(go_old, function GO_Remove)
    call GroupClear(go_group)
    if go_item != null then
        call RemoveItem(go_item)
        set go_item = null
    endif
    if go_tree != null then
        call RemoveDestructable(go_tree)
        set go_tree = null
    endif
    set go_aim = null
    set go_count = 0
endfunction

function GO_Unit takes integer id returns nothing
    local real y = -120.0 + 80.0 * I2R(go_count)
    set go_unit[go_count] = CreateUnit(Player(0), id, -1000.0, y, 0.0)
    call SetUnitX(go_unit[go_count], -1000.0)
    call SetUnitY(go_unit[go_count], y)
    call GroupAddUnit(go_group, go_unit[go_count])
    set go_log[go_count] = ""
    set go_count = go_count + 1
endfunction

function GO_Crowd takes string who returns nothing
    if who == "footman" then
        call GO_Unit('hfoo')
    elseif who == "footmen" then
        call GO_Unit('hfoo')
        call GO_Unit('hfoo')
        call GO_Unit('hfoo')
    elseif who == "peasants" then
        call GO_Unit('hpea')
        call GO_Unit('hpea')
    elseif who == "mixed" then
        call GO_Unit('hfoo')
        call GO_Unit('hpea')
        call GO_Unit('Hpal')
    elseif who == "zeppelin" then
        call GO_Unit('hfoo')
        call GO_Unit('nzep')
    elseif who == "casters" then
        call GO_Unit('Hmkg')
        call SelectHeroSkill(go_unit[0], 'AHtb')
        call GO_Unit('hfoo')
    elseif who == "peons" then
        call GO_Unit('opeo')
        call GO_Unit('opeo')
        call GO_Unit('ogru')
    elseif who == "barracks" then
        call GO_Unit('hbar')
    elseif who == "tower" then
        call GO_Unit('hgtw')
    elseif who == "mortar" then
        call GO_Unit('hmtm')
    elseif who == "sheep" then
        call GO_Unit('nshe')
    elseif who == "wisps" then
        call GO_Unit('ewsp')
        call GO_Unit('earc')
    endif
endfunction

function GO_Aim takes string k returns nothing
    local real x = -500.0
    if k == "item" then
        set go_item = CreateItem('ratf', x, 0.0)
        set go_aim = go_item
    elseif k == "tree" then
        set go_tree = CreateDestructable('LTlt', x, 0.0, 270.0, 1.0, 0)
        set go_aim = go_tree
    elseif k == "own" then
        set go_aim = CreateUnit(Player(0), 'hfoo', x, 0.0, 180.0)
    elseif k == "enemy" then
        set go_aim = CreateUnit(Player(1), 'hpea', x, 0.0, 180.0)
    elseif k == "ownfarm" then
        set go_aim = CreateUnit(Player(0), 'hhou', x, 0.0, 270.0)
    elseif k == "enemyfarm" then
        set go_aim = CreateUnit(Player(1), 'hhou', x, 0.0, 270.0)
    elseif k == "invufoe" then
        set go_mine = CreateUnit(Player(1), 'hfoo', x, 0.0, 180.0)
        call SetUnitInvulnerable(go_mine, true)
        set go_aim = go_mine
    elseif k == "invufarm" then
        set go_mine = CreateUnit(Player(1), 'hhou', x, 0.0, 180.0)
        call SetUnitInvulnerable(go_mine, true)
        set go_aim = go_mine
    elseif k == "flyer" then
        set go_aim = CreateUnit(Player(1), 'hgry', x, 0.0, 180.0)
    elseif k == "unseen" then
        set go_mine = CreateUnit(Player(1), 'hfoo', x, 0.0, 180.0)
        call UnitAddAbility(go_mine, 'Apiv')
        set go_aim = go_mine
    elseif k == "stump" then
        set go_tree = CreateDestructable('LTlt', x, 0.0, 270.0, 1.0, 0)
        call KillDestructable(go_tree)
        set go_aim = go_tree
    elseif k == "dead" then
        set go_mine = CreateUnit(Player(1), 'hfoo', x, 0.0, 180.0)
        call KillUnit(go_mine)
        set go_aim = go_mine
    elseif k == "waygate" then
        set go_aim = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'nwgt', x, 0.0, 270.0)
    elseif k == "crate" then
        set go_tree = CreateDestructable('LTcr', x, 0.0, 270.0, 1.0, 0)
        set go_aim = go_tree
    elseif k == "self" then
        set go_aim = go_unit[0]
    elseif k == "invuown" then
        set go_mine = CreateUnit(Player(0), 'hfoo', x, 0.0, 180.0)
        call SetUnitInvulnerable(go_mine, true)
        set go_aim = go_mine
    elseif k == "hurtfarm" then
        set go_aim = CreateUnit(Player(0), 'hhou', x, 0.0, 270.0)
        call SetWidgetLife(go_aim, 100.0)
    elseif k == "burrow" then
        set go_aim = CreateUnit(Player(0), 'otrb', x, 0.0, 270.0)
    elseif k == "hurtram" then
        set go_aim = CreateUnit(Player(0), 'hmtt', x, 0.0, 180.0)
        call SetWidgetLife(go_aim, 100.0)
    elseif k == "altar" then
        set go_aim = CreateUnit(Player(0), 'halt', x, 0.0, 270.0)
    elseif k == "mine" then
        set go_mine = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', x, 0.0, 270.0)
        call SetResourceAmount(go_mine, 5000)
        set go_aim = go_mine
    elseif k == "shop" then
        set go_aim = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngme', x, 0.0, 270.0)
    elseif k == "passive" then
        set go_aim = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'nshe', x, 0.0, 180.0)
    elseif k == "zeppelin" then
        set go_aim = CreateUnit(Player(0), 'nzep', x, 0.0, 180.0)
    elseif k == "member" then
        set go_aim = go_unit[0]
    endif
endfunction

function GO_After takes nothing returns nothing
    local integer i = 0
    local integer left = 0
    loop
        exitwhen i >= go_count
        if SquareRoot(Pow(GetUnitX(go_unit[i]) - go_x[i], 2.0) + Pow(GetUnitY(go_unit[i]) - go_y[i], 2.0)) > 30.0 then
            set left = left + 1
        endif
        set i = i + 1
    endloop
    call Preload(go_row + " left=" + I2S(left))
endfunction

function GO_Next takes nothing returns nothing
    local integer i = 0
    local boolean b
    local string how
    local string order
    call GO_Clear()
    set go_at = go_at + 1
    if go_at >= go_n then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("group-target-order.txt")
        return
    endif
    set how = go_how[go_at]
    set order = go_order[go_at]
    call GO_Crowd(go_who[go_at])
    call GO_Aim(go_kind[go_at])
    loop
        exitwhen i >= go_count
        set go_x[i] = GetUnitX(go_unit[i])
        set go_y[i] = GetUnitY(go_unit[i])
        set i = i + 1
    endloop
    if how == "name" then
        set b = GroupTargetOrder(go_group, order, go_aim)
    elseif how == "id" then
        set b = GroupTargetOrderById(go_group, OrderId(order), go_aim)
    elseif how == "unit" then
        set b = IssueTargetOrder(go_unit[0], order, go_aim)
    else
        set b = GroupPointOrder(go_group, order, GetWidgetX(go_aim), GetWidgetY(go_aim))
    endif
    set go_row = "PROBE " + I2S(go_at) + " " + go_who[go_at] + " " + how + " " + order + " " + go_kind[go_at]
    if b then
        set go_row = go_row + " T"
    else
        set go_row = go_row + " F"
    endif
    set i = 0
    loop
        exitwhen i >= go_count
        set go_row = go_row + " [" + I2S(GetUnitCurrentOrder(go_unit[i])) + go_log[i] + "]"
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.7, false, function GO_After)
endfunction

function GO_Kinds takes string who, string how, string order returns nothing
    call GO_Add(who, how, order, "own")
    call GO_Add(who, how, order, "enemy")
    call GO_Add(who, how, order, "ownfarm")
    call GO_Add(who, how, order, "enemyfarm")
    call GO_Add(who, how, order, "mine")
    call GO_Add(who, how, order, "item")
    call GO_Add(who, how, order, "tree")
    call GO_Add(who, how, order, "passive")
endfunction

function GO_List takes nothing returns nothing
    call GO_Kinds("footmen", "name", "smart")
    call GO_Kinds("footmen", "id", "smart")
    call GO_Kinds("footman", "name", "smart")
    call GO_Kinds("footman", "unit", "smart")
    call GO_Kinds("peasants", "name", "smart")
    call GO_Add("footmen", "name", "smart", "altar")
    call GO_Add("footmen", "name", "smart", "shop")
    call GO_Add("footmen", "name", "smart", "zeppelin")
    call GO_Add("footmen", "name", "smart", "member")
    call GO_Add("mixed", "name", "smart", "item")
    call GO_Add("mixed", "name", "smart", "tree")
    call GO_Add("mixed", "name", "smart", "mine")
    call GO_Add("mixed", "name", "smart", "ownfarm")
    call GO_Add("zeppelin", "name", "smart", "own")
    call GO_Add("peasants", "unit", "smart", "ownfarm")
endfunction

function GO_List2 takes nothing returns nothing
    call GO_Kinds("footmen", "name", "move")
    call GO_Kinds("footmen", "name", "attack")
    call GO_Kinds("footmen", "name", "patrol")
    call GO_Kinds("footman", "unit", "patrol")
    call GO_Add("footmen", "name", "move", "member")
    call GO_Add("footmen", "name", "attack", "member")
    call GO_Add("footmen", "point", "smart", "ownfarm")
    call GO_Add("footmen", "point", "smart", "enemy")
    call GO_Add("footmen", "point", "move", "own")
    call GO_Add("mixed", "name", "harvest", "tree")
    call GO_Add("peasants", "name", "harvest", "mine")
    call GO_Add("peasants", "name", "harvest", "tree")
    call GO_Add("mixed", "name", "repair", "ownfarm")
    call GO_Add("casters", "name", "thunderbolt", "enemy")
    call GO_Add("casters", "id", "thunderbolt", "own")
    call GO_Add("footmen", "name", "thunderbolt", "enemy")
endfunction

// What a group's smart finds to do at an own unit, and single units beside the groups above.
function GO_List3 takes nothing returns nothing
    call GO_Add("peasants", "name", "smart", "hurtfarm")
    call GO_Add("mixed", "name", "smart", "hurtfarm")
    call GO_Add("peasants", "unit", "smart", "hurtfarm")
    call GO_Add("peasants", "name", "smart", "hurtram")
    call GO_Add("peons", "name", "smart", "burrow")
    call GO_Add("peons", "unit", "smart", "burrow")
    call GO_Add("wisps", "name", "smart", "hurtram")
    call GO_Add("wisps", "name", "smart", "tree")
    call GO_Add("footman", "unit", "smart", "zeppelin")
    call GO_Add("barracks", "name", "smart", "own")
    call GO_Add("barracks", "name", "smart", "tree")
    call GO_Add("barracks", "name", "setrally", "own")
    call GO_Add("footman", "unit", "move", "item")
    call GO_Add("footman", "unit", "move", "tree")
    call GO_Add("footman", "unit", "attack", "mine")
    call GO_Add("peasants", "unit", "attack", "mine")
    call GO_Add("footman", "unit", "attack", "invufoe")
    call GO_Add("footman", "unit", "attack", "invufarm")
    call GO_Add("footman", "unit", "attack", "invuown")
    call GO_Add("footman", "unit", "smart", "invufoe")
    call GO_Add("footmen", "name", "smart", "invufoe")
    call GO_Add("footmen", "name", "stop", "own")
    call GO_Add("footmen", "name", "holdposition", "own")
    call GO_Add("footmen", "name", "patrol", "member")
endfunction

// Targets an order cannot simply take, for one unit and for a group.
function GO_Odd takes string kind returns nothing
    call GO_Add("footman", "unit", "smart", kind)
    call GO_Add("footman", "name", "smart", kind)
    call GO_Add("footman", "unit", "attack", kind)
    call GO_Add("footman", "unit", "move", kind)
    call GO_Add("footman", "unit", "patrol", kind)
endfunction

function GO_List4 takes nothing returns nothing
    call GO_Odd("flyer")
    call GO_Odd("dead")
    call GO_Odd("waygate")
    call GO_Odd("crate")
    call GO_Odd("self")
    call GO_Add("footman", "unit", "move", "invufoe")
    call GO_Add("footman", "unit", "patrol", "invuown")
    call GO_Add("footman", "unit", "attack", "self")
    call GO_Add("peasants", "unit", "smart", "invufoe")
endfunction

// An unseen enemy, a felled tree, units that stand or have no weapon, and the point form at the unit's own place.
function GO_List5 takes nothing returns nothing
    call GO_Odd("unseen")
    call GO_Odd("stump")
    call GO_Add("tower", "unit", "attack", "enemy")
    call GO_Add("tower", "unit", "attack", "flyer")
    call GO_Add("tower", "unit", "attack", "dead")
    call GO_Add("tower", "unit", "move", "own")
    call GO_Add("tower", "unit", "patrol", "enemy")
    call GO_Add("mortar", "unit", "attack", "flyer")
    call GO_Add("mortar", "unit", "attack", "self")
    call GO_Add("sheep", "unit", "attack", "enemy")
    call GO_Add("sheep", "unit", "patrol", "enemy")
    call GO_Add("sheep", "unit", "attack", "dead")
    call GO_Add("footman", "point", "move", "self")
    call GO_Add("footman", "point", "attack", "self")
    call GO_Add("footman", "point", "patrol", "self")
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set go_group = CreateGroup()
    set go_old = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function GO_Event)
    call ExecuteFunc("GO_List")
    call ExecuteFunc("GO_List2")
    call ExecuteFunc("GO_List3")
    call ExecuteFunc("GO_List4")
    call ExecuteFunc("GO_List5")
    call TimerStart(CreateTimer(), 0.9, true, function GO_Next)
endfunction

// What Ensnare leaves of its target's order (#2139): a Raider's net on Footmen that walk, attack-move, go to attack and
// follow (scene 1), on Peasants on their way to a tree, chopping it and bringing the wood home (2), on units that get
// a new order while they are bound and a Peasant at repair (3), and on Peasants on their way to the mine and bringing
// gold home, a Wisp in a tree and an Archmage in his Blizzard (4). A row is written when a unit's order, its walking,
// its buff, its tree's life or its owner's gold and lumber change, and for each order event of theirs (o none, p point,
// t target). The Raiders are gone once their nets lie.
// Run with: python3 tools/oww.py parity ensnare-order --timeout 300 --stock "Maps/(2)PlunderIsle.w3m"
// globals
//     unit array eo_unit
//     unit array eo_raider
//     integer array eo_order
//     boolean array eo_walks
//     boolean array eo_bound
//     real array eo_px
//     real array eo_py
//     string array eo_name
//     destructable array eo_tree
//     integer array eo_life
//     timer eo_clock = null
//     real eo_x = 0.0
//     real eo_y = 0.0
//     integer eo_step = 0
//     integer eo_from = 1
//     integer eo_to = 4
//     integer eo_gold = 0
//     integer eo_wood = 0
//     integer eo_loaded = 0
//     unit eo_mine = null
// endglobals

function EO_Clear takes player p returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, p, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
endfunction

function EO_Row takes string s returns nothing
    call Preload("PROBE " + R2SW(TimerGetElapsed(eo_clock), 1, 1) + " " + s)
endfunction

function EO_Order takes integer id returns string
    if id == 0 then
        return "none"
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        return I2S(id)
    endif
    return OrderId2String(id)
endfunction

function EO_Event takes nothing returns nothing
    local integer i = eo_from
    local string s = " gets o "
    loop
        exitwhen i > eo_to or GetTriggerUnit() == eo_unit[i]
        set i = i + 1
    endloop
    if i > eo_to then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = " gets p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = " gets t "
    endif
    set s = eo_name[i] + s + EO_Order(GetIssuedOrderId())
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        if GetOrderTargetDestructable() != null then
            set s = s + " tree"
        elseif GetOrderTargetUnit() != null then
            set s = s + " " + GetUnitName(GetOrderTargetUnit())
        endif
    endif
    call EO_Row(s)
endfunction

function EO_Poll takes nothing returns nothing
    local integer i = eo_from
    local integer order
    local integer life
    local boolean walks
    local boolean bound
    local string s
    loop
        exitwhen i > eo_to
        set order = GetUnitCurrentOrder(eo_unit[i])
        set walks = RAbsBJ(GetUnitX(eo_unit[i]) - eo_px[i]) + RAbsBJ(GetUnitY(eo_unit[i]) - eo_py[i]) > 4.0
        set bound = GetUnitAbilityLevel(eo_unit[i], 'Beng') > 0
        set life = 0
        if eo_tree[i] != null then
            set life = R2I(GetDestructableLife(eo_tree[i]))
        endif
        if order != eo_order[i] or walks != eo_walks[i] or bound != eo_bound[i] or life != eo_life[i] then
            set s = eo_name[i] + ": " + EO_Order(order)
            if walks then
                set s = s + ", walks"
            else
                set s = s + ", stays"
            endif
            if eo_tree[i] != null then
                set s = s + ", tree " + I2S(life)
            endif
            if bound then
                set s = s + ", netted"
            endif
            call EO_Row(s)
        endif
        set eo_order[i] = order
        set eo_walks[i] = walks
        set eo_bound[i] = bound
        set eo_life[i] = life
        set eo_px[i] = GetUnitX(eo_unit[i])
        set eo_py[i] = GetUnitY(eo_unit[i])
        set i = i + 1
    endloop
    if GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD) != eo_gold or GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER) != eo_wood then
        set s = "gold +" + I2S(GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD) - eo_gold)
        call EO_Row(s + " lumber +" + I2S(GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER) - eo_wood))
        set eo_gold = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD)
        set eo_wood = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    endif
endfunction

function EO_UnitAt takes integer i, integer id, real x, real y, string name returns nothing
    set eo_name[i] = name
    set eo_unit[i] = CreateUnit(Player(1), id, x, y, 180.0)
    set eo_raider[i] = CreateUnit(Player(0), 'orai', x + 250.0, y, 180.0)
    call PauseUnit(eo_raider[i], true)
    call SetUnitInvulnerable(eo_raider[i], true)
    call SetUnitAcquireRange(eo_unit[i], 0.0)
    set eo_px[i] = GetUnitX(eo_unit[i])
    set eo_py[i] = GetUnitY(eo_unit[i])
endfunction

function EO_Unit takes integer i, integer lane, integer id, string name returns nothing
    call EO_UnitAt(i, id, eo_x - 200.0, eo_y + 640.0 - 260.0 * lane, name)
endfunction

// A Raider beside its target, half a second before its order: 1.29.2 refuses a target in the fog.
function EO_Place takes integer i returns nothing
    call SetUnitPosition(eo_raider[i], GetUnitX(eo_unit[i]) + 150.0, GetUnitY(eo_unit[i]))
endfunction

function EO_Net takes integer i returns nothing
    call PauseUnit(eo_raider[i], false)
    call IssueTargetOrder(eo_raider[i], "ensnare", eo_unit[i])
endfunction

function EO_Paused takes integer owner, integer lane returns unit
    local unit u = CreateUnit(Player(owner), 'hfoo', eo_x - 2400.0, eo_y + 640.0 - 260.0 * lane, 0.0)
    call PauseUnit(u, true)
    return u
endfunction

function EO_Tree takes integer i, real x returns nothing
    set eo_tree[i] = CreateDestructable('LTlt', x, GetUnitY(eo_unit[i]), 0.0, 1.0, 0)
endfunction

function EO_Took takes integer i, string order, boolean took returns nothing
    if took then
        call EO_Row(eo_name[i] + " takes " + order)
    else
        call EO_Row(eo_name[i] + " refuses " + order)
    endif
endfunction

function EO_All takes integer what returns nothing
    local integer i = eo_from
    loop
        exitwhen i > eo_to
        if what == 0 then
            call EO_Place(i)
        elseif what == 1 then
            call EO_Net(i)
        else
            call RemoveUnit(eo_raider[i])
        endif
        set i = i + 1
    endloop
endfunction

// Quarter seconds.
function EO_Step takes nothing returns nothing
    local unit u
    set eo_step = eo_step + 1
    if eo_step == 1 then
        call EO_Unit(1, 1, 'hfoo', "move")
        call EO_Unit(2, 2, 'hfoo', "attack-move")
        call EO_Unit(3, 3, 'hfoo', "attack")
        call EO_Unit(4, 4, 'hfoo', "follow")
    elseif eo_step == 4 then
        call EO_Row("scene 1")
        call IssuePointOrder(eo_unit[1], "move", eo_x - 2500.0, GetUnitY(eo_unit[1]))
        call IssuePointOrder(eo_unit[2], "attack", eo_x - 2500.0, GetUnitY(eo_unit[2]))
        call IssueTargetOrder(eo_unit[3], "attack", EO_Paused(0, 3))
        call IssueTargetOrder(eo_unit[4], "move", EO_Paused(1, 4))
    elseif eo_step == 12 then
        call EO_All(0)
    elseif eo_step == 14 then
        call EO_Row("nets")
        call EO_All(1)
    elseif eo_step == 22 then
        call EO_All(2)
    elseif eo_step == 80 then
        call EO_Clear(Player(0))
        call EO_Clear(Player(1))
        call EO_Unit(5, 1, 'hfoo', "standing")
        call EO_Unit(6, 2, 'hpea', "to the tree")
        call EO_Unit(7, 3, 'hpea', "at the tree")
        call EO_Unit(8, 4, 'hpea', "wood home")
        call EO_Tree(6, eo_x - 1700.0)
        call EO_Tree(7, eo_x - 360.0)
        call EO_Tree(8, eo_x - 360.0)
        call CreateUnit(Player(1), 'htow', eo_x - 2300.0, eo_y - 300.0, 270.0)
        set eo_from = 5
        set eo_to = 8
    elseif eo_step == 84 then
        call EO_Row("scene 2")
        call IssueTargetOrder(eo_unit[6], "harvest", eo_tree[6])
        call IssueTargetOrder(eo_unit[7], "harvest", eo_tree[7])
        call IssueTargetOrder(eo_unit[8], "harvest", eo_tree[8])
    elseif eo_step == 95 then
        call EO_Place(5)
        call EO_Place(6)
        call EO_Place(7)
    elseif eo_step == 97 then
        call EO_Row("nets")
        call EO_Net(5)
        call EO_Net(6)
        call EO_Net(7)
    elseif eo_step == 105 then
        call RemoveUnit(eo_raider[5])
        call RemoveUnit(eo_raider[6])
        call RemoveUnit(eo_raider[7])
    elseif eo_step == 138 then
        call EO_Place(8)
    elseif eo_step == 140 then
        // Its load is full by now.
        call EO_Row("the last net")
        call EO_Net(8)
    elseif eo_step == 148 then
        call RemoveUnit(eo_raider[8])
    elseif eo_step == 250 then
        call EO_Clear(Player(0))
        call EO_Clear(Player(1))
        call EO_Unit(9, 1, 'hfoo', "told to move")
        call EO_Unit(10, 2, 'hfoo', "told to stop")
        call EO_Unit(11, 3, 'hfoo', "told to attack")
        call EO_Unit(12, 4, 'hpea', "repair")
        set u = CreateUnit(Player(1), 'hhou', eo_x - 360.0, GetUnitY(eo_unit[12]), 270.0)
        call SetUnitState(u, UNIT_STATE_LIFE, 100.0)
        set eo_from = 9
        set eo_to = 12
        call EO_Row("scene 3")
        call IssueTargetOrder(eo_unit[12], "repair", u)
    elseif eo_step == 254 then
        call IssuePointOrder(eo_unit[10], "move", eo_x - 2500.0, GetUnitY(eo_unit[10]))
    elseif eo_step == 262 then
        call EO_All(0)
    elseif eo_step == 264 then
        call EO_Row("nets")
        call EO_All(1)
    elseif eo_step == 272 then
        call EO_All(2)
    elseif eo_step == 280 then
        call EO_Took(9, "move", IssuePointOrder(eo_unit[9], "move", eo_x - 1200.0, GetUnitY(eo_unit[9])))
        call EO_Took(10, "stop", IssueImmediateOrder(eo_unit[10], "stop"))
        call EO_Took(11, "attack", IssueTargetOrder(eo_unit[11], "attack", EO_Paused(0, 3)))
    elseif eo_step == 340 then
        call EO_Clear(Player(0))
        call EO_Clear(Player(1))
        call CreateUnit(Player(1), 'htow', eo_x, eo_y, 270.0)
        call EO_UnitAt(13, 'hpea', eo_x - 100.0, eo_y - 700.0, "to the mine")
        call EO_UnitAt(14, 'hpea', GetUnitX(eo_mine) - 300.0, GetUnitY(eo_mine), "gold home")
        call EO_UnitAt(15, 'ewsp', eo_x - 1000.0, eo_y - 140.0, "Wisp")
        call EO_UnitAt(16, 'Hamg', eo_x - 1000.0, eo_y - 700.0, "Archmage")
        call EO_Tree(15, eo_x - 1200.0)
        call SelectHeroSkill(eo_unit[16], 'AHbz')
        set eo_from = 13
        set eo_to = 16
    elseif eo_step == 344 then
        call EO_Row("scene 4")
        call IssueTargetOrder(eo_unit[13], "harvest", eo_mine)
        call IssueTargetOrder(eo_unit[14], "harvest", eo_mine)
        call IssueTargetOrder(eo_unit[15], "harvest", eo_tree[15])
        call EO_Place(13)
        call EO_Place(16)
    elseif eo_step == 346 then
        call IssuePointOrder(eo_unit[16], "blizzard", eo_x - 1500.0, eo_y - 700.0)
    elseif eo_step == 350 then
        call EO_Row("nets")
        call EO_Net(13)
        call EO_Net(16)
    elseif eo_step == 358 then
        call RemoveUnit(eo_raider[13])
        call RemoveUnit(eo_raider[16])
    elseif eo_step == 370 then
        // In its tree by now.
        call EO_Place(15)
    elseif eo_step == 372 then
        call EO_Row("a net for the Wisp")
        call EO_Net(15)
    elseif eo_step == 380 then
        call RemoveUnit(eo_raider[15])
    elseif eo_step == 480 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("ensnare-order.txt")
    endif
    // Out of the mine with its gold: 852017 is the way home.
    if eo_step > 344 and eo_loaded == 0 and GetUnitCurrentOrder(eo_unit[14]) == 852017 then
        set eo_loaded = eo_step
        call EO_Place(14)
    elseif eo_loaded > 0 and eo_step == eo_loaded + 2 then
        call EO_Row("a net for the gold")
        call EO_Net(14)
    elseif eo_loaded > 0 and eo_step == eo_loaded + 6 then
        call RemoveUnit(eo_raider[14])
    endif
    set u = null
endfunction

// The mine nearest to the start.
function EO_Mine takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local real d
    local real best = 999999999.0
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_PASSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) == 'ngol' then
            set d = (GetUnitX(u) - eo_x) * (GetUnitX(u) - eo_x) + (GetUnitY(u) - eo_y) * (GetUnitY(u) - eo_y)
            if d < best then
                set best = d
                set eo_mine = u
            endif
        endif
    endloop
    call DestroyGroup(g)
endfunction

function EO_First takes nothing returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function EO_Event)
    set eo_gold = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD)
    set eo_wood = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    call TimerStart(CreateTimer(), 0.25, true, function EO_Step)
    call TimerStart(CreateTimer(), 0.1, true, function EO_Poll)
endfunction

function Probe_Start takes nothing returns nothing
    set eo_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set eo_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set eo_clock = CreateTimer()
    call TimerStart(eo_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call EO_Clear(Player(0))
    call EO_Clear(Player(1))
    call EO_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call EO_Mine()
    call SetPlayerTechResearched(Player(0), 'Roen', 1)
    call TimerStart(CreateTimer(), 3.0, false, function EO_First)
endfunction

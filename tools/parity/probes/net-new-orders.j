// What becomes of an order given to a unit that is held where it is (#2139). Scenes 1 to 3 hold it with a net, 4 to 6
// with Entangling Roots, 7 to 9 with Purge, and in 10 to 12 it is free. Of each three
//   the first   Peasants told to harvest a far tree, one in reach and a far mine, to repair a far Farm and one in reach,
//               and to build one far away; a Footman told to follow
//   the second  Footmen told to attack a far Farm, to attack-move, to patrol and to hold position; Priests without
//               autocast told to heal a far Footman and one in reach; a Paladin told to use its Holy Light on a near one
//   the third   `smart`: Peasants at a far tree, one in reach, a far mine and a far hurt Farm; Footmen at a far Farm of
//               the enemy and at a point; a Paladin at a far item
// The hold comes 1 s into the scene, the orders 2 s later, all from a script. A row is written for each answer, when what
// a unit does changes (its order, whether it walks, is hidden or held), and for each order event of theirs (o none,
// p point, t target). Every two seconds a row has the lives of the targets. A `move` is hold-keeps-order.j's.
// Run with: python3 tools/oww.py parity net-new-orders --timeout 600 --stock "Maps/(2)PlunderIsle.w3m"
// globals
//     unit array nn_unit
//     unit array nn_cast
//     widget array nn_goal
//     destructable nn_far = null
//     destructable nn_near = null
//     item nn_item = null
//     string array nn_name
//     string array nn_does
//     real array nn_px
//     real array nn_py
//     timer nn_clock = null
//     real nn_x = 0.0
//     real nn_y = 0.0
//     integer nn_step = 0
//     integer nn_scene = 0
//     integer nn_hold = 0
//     integer nn_set = 0
//     integer nn_n = 0
// endglobals

function NN_Clear takes player p returns nothing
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

function NN_Row takes string s returns nothing
    call Preload("PROBE " + R2SW(TimerGetElapsed(nn_clock), 1, 1) + " " + s)
endfunction

function NN_Order takes integer id returns string
    if id == 0 then
        return "none"
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        return I2S(id)
    endif
    return OrderId2String(id)
endfunction

function NN_Event takes nothing returns nothing
    local integer i = 1
    local string s = " gets o "
    loop
        exitwhen i > nn_n or GetTriggerUnit() == nn_unit[i]
        set i = i + 1
    endloop
    if i > nn_n then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = " gets p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = " gets t "
    endif
    call NN_Row(nn_name[i] + s + NN_Order(GetIssuedOrderId()))
endfunction

function NN_Does takes integer i returns string
    local string s = NN_Order(GetUnitCurrentOrder(nn_unit[i]))
    if RAbsBJ(GetUnitX(nn_unit[i]) - nn_px[i]) + RAbsBJ(GetUnitY(nn_unit[i]) - nn_py[i]) > 4.0 then
        set s = s + ", walks"
    else
        set s = s + ", stays"
    endif
    if IsUnitHidden(nn_unit[i]) then
        set s = s + ", hidden"
    endif
    if GetUnitAbilityLevel(nn_unit[i], 'Beng') > 0 or GetUnitAbilityLevel(nn_unit[i], 'BEer') > 0 or GetUnitAbilityLevel(nn_unit[i], 'Bprg') > 0 then
        set s = s + ", held"
    endif
    return s
endfunction

function NN_Poll takes nothing returns nothing
    local integer i = 1
    local string s
    loop
        exitwhen i > nn_n
        set s = NN_Does(i)
        if s != nn_does[i] then
            call NN_Row(nn_name[i] + ": " + s)
            set nn_does[i] = s
        endif
        set nn_px[i] = GetUnitX(nn_unit[i])
        set nn_py[i] = GetUnitY(nn_unit[i])
        set i = i + 1
    endloop
endfunction

function NN_Lane takes integer i returns real
    return nn_y + 800.0 - 220.0 * i
endfunction

function NN_Unit takes integer id, string name returns nothing
    local integer caster = 'orai'
    local integer i = nn_n + 1
    if nn_hold == 2 then
        set caster = 'Ekee'
    elseif nn_hold == 3 then
        set caster = 'oshm'
    endif
    set nn_n = i
    set nn_name[i] = name
    set nn_goal[i] = null
    set nn_unit[i] = CreateUnit(Player(0), id, nn_x - 200.0, NN_Lane(i), 180.0)
    set nn_cast[i] = CreateUnit(Player(1), caster, nn_x, NN_Lane(i), 180.0)
    call SetUnitAcquireRange(nn_unit[i], 0.0)
    call SetUnitAcquireRange(nn_cast[i], 0.0)
    call SelectHeroSkill(nn_unit[i], 'AHhb')
    call SelectHeroSkill(nn_cast[i], 'AEer')
    call SetUnitState(nn_cast[i], UNIT_STATE_MANA, 500.0)
    call SetUnitState(nn_unit[i], UNIT_STATE_MANA, 200.0)
    call IssueImmediateOrder(nn_unit[i], "healoff")
    call PauseUnit(nn_cast[i], true)
    call SetUnitInvulnerable(nn_cast[i], true)
    set nn_px[i] = GetUnitX(nn_unit[i])
    set nn_py[i] = GetUnitY(nn_unit[i])
endfunction

// A target in the lane of the unit made last, hurt when it has more than 100 life.
function NN_Goal takes player owner, integer id, real x returns nothing
    local unit u = CreateUnit(owner, id, x, NN_Lane(nn_n), 270.0)
    call SetUnitState(u, UNIT_STATE_LIFE, 100.0)
    call SetResourceAmount(u, 5000)
    call SetUnitAcquireRange(u, 0.0)
    set nn_goal[nn_n] = u
endfunction

function NN_Resources takes nothing returns nothing
    call NN_Unit('hpea', "far tree")
    set nn_far = CreateDestructable('LTlt', nn_x - 1300.0, NN_Lane(nn_n), 0.0, 1.0, 0)
    set nn_goal[nn_n] = nn_far
    call NN_Unit('hpea', "near tree")
    set nn_near = CreateDestructable('LTlt', nn_x - 284.0, NN_Lane(nn_n), 0.0, 1.0, 0)
    set nn_goal[nn_n] = nn_near
    call NN_Unit('hpea', "far mine")
    call NN_Goal(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', nn_x - 1500.0)
    call NN_Unit('hpea', "far Farm")
    call NN_Goal(Player(0), 'hhou', nn_x - 1300.0)
endfunction

function NN_Begin takes integer scene returns nothing
    call RemoveDestructable(nn_far)
    call RemoveDestructable(nn_near)
    call RemoveItem(nn_item)
    call NN_Clear(Player(0))
    call NN_Clear(Player(1))
    call NN_Clear(Player(PLAYER_NEUTRAL_PASSIVE))
    set nn_scene = scene
    set nn_hold = (scene - 1) / 3 + 1
    set nn_set = scene - 3 * (nn_hold - 1)
    set nn_step = 0
    set nn_n = 0
    call NN_Row("scene " + I2S(scene))
    if nn_set == 1 then
        call NN_Resources()
        call NN_Unit('hpea', "near Farm")
        call NN_Goal(Player(0), 'hhou', nn_x - 320.0)
        call NN_Unit('hpea', "builds")
        call NN_Unit('hfoo', "follows")
        call NN_Goal(Player(0), 'hfoo', nn_x - 1300.0)
    elseif nn_set == 2 then
        call NN_Unit('hfoo', "attacks")
        call NN_Goal(Player(1), 'hhou', nn_x - 1300.0)
        call NN_Unit('hfoo', "attack-moves")
        call NN_Unit('hfoo', "patrols")
        call NN_Unit('hfoo', "holds position")
        call NN_Unit('hmpr', "heals far")
        call NN_Goal(Player(0), 'hfoo', nn_x - 1300.0)
        call NN_Unit('hmpr', "heals near")
        call NN_Goal(Player(0), 'hfoo', nn_x - 350.0)
        call NN_Unit('Hpal', "lights near")
        call NN_Goal(Player(0), 'hfoo', nn_x - 350.0)
    else
        call NN_Resources()
        call NN_Unit('hfoo', "hostile Farm")
        call NN_Goal(Player(1), 'hhou', nn_x - 1300.0)
        call NN_Unit('hfoo', "point")
        call NN_Unit('Hpal', "item")
        set nn_item = CreateItem('rin1', nn_x - 1300.0, NN_Lane(nn_n))
        set nn_goal[nn_n] = nn_item
    endif
endfunction

function NN_Took takes integer i, string order, boolean took returns nothing
    if took then
        call NN_Row(nn_name[i] + " takes " + order)
    else
        call NN_Row(nn_name[i] + " refuses " + order)
    endif
endfunction

function NN_At takes integer i, string order returns nothing
    call NN_Took(i, order, IssueTargetOrder(nn_unit[i], order, nn_goal[i]))
endfunction

function NN_Orders takes nothing returns nothing
    if nn_set == 1 then
        call NN_At(1, "harvest")
        call NN_At(2, "harvest")
        call NN_At(3, "harvest")
        call NN_At(4, "repair")
        call NN_At(5, "repair")
        call NN_Took(6, "to build", IssueBuildOrderById(nn_unit[6], 'hhou', nn_x - 1280.0, NN_Lane(6)))
        call NN_At(7, "move")
    elseif nn_set == 2 then
        call NN_At(1, "attack")
        call NN_Took(2, "attack", IssuePointOrder(nn_unit[2], "attack", nn_x - 1300.0, NN_Lane(2)))
        call NN_Took(3, "patrol", IssuePointOrder(nn_unit[3], "patrol", nn_x - 1300.0, NN_Lane(3)))
        call NN_Took(4, "holdposition", IssueImmediateOrder(nn_unit[4], "holdposition"))
        call NN_At(5, "heal")
        call NN_At(6, "heal")
        call NN_At(7, "holybolt")
    else
        call NN_At(1, "smart")
        call NN_At(2, "smart")
        call NN_At(3, "smart")
        call NN_At(4, "smart")
        call NN_At(5, "smart")
        call NN_Took(6, "smart", IssuePointOrder(nn_unit[6], "smart", nn_x - 1300.0, NN_Lane(6)))
        call NN_At(7, "smart")
    endif
endfunction

function NN_Lives takes nothing returns nothing
    local integer i = 1
    local string s = "lives"
    loop
        exitwhen i > nn_n
        if nn_goal[i] != null then
            set s = s + " " + I2S(R2I(GetWidgetLife(nn_goal[i])))
        endif
        set i = i + 1
    endloop
    call NN_Row(s)
endfunction

// Quarter seconds. The casters are gone before the orders.
function NN_Step takes nothing returns nothing
    local integer i = 1
    local integer last = 72
    local string order = "ensnare"
    if nn_hold == 2 then
        set order = "entanglingroots"
    elseif nn_hold == 3 then
        set order = "purge"
        set last = 48
    elseif nn_hold == 4 then
        set last = 40
    endif
    set nn_step = nn_step + 1
    loop
        exitwhen i > nn_n
        if nn_step == 4 and nn_hold < 4 then
            call PauseUnit(nn_cast[i], false)
            if not IssueTargetOrder(nn_cast[i], order, nn_unit[i]) then
                call NN_Row(nn_name[i] + ": " + order + " refused")
            endif
        elseif nn_step == 12 then
            call RemoveUnit(nn_cast[i])
        endif
        set i = i + 1
    endloop
    if nn_step == 12 then
        call NN_Orders()
    endif
    if ModuloInteger(nn_step, 8) == 0 then
        call NN_Lives()
    endif
    if nn_step == last then
        if nn_scene < 12 then
            call NN_Begin(nn_scene + 1)
        else
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("net-new-orders.txt")
        endif
    endif
endfunction

function NN_First takes nothing returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function NN_Event)
    call NN_Begin(1)
    call TimerStart(CreateTimer(), 0.25, true, function NN_Step)
    call TimerStart(CreateTimer(), 0.1, true, function NN_Poll)
endfunction

function Probe_Start takes nothing returns nothing
    set nn_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set nn_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set nn_clock = CreateTimer()
    call TimerStart(nn_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call NN_Clear(Player(0))
    call NN_Clear(Player(1))
    call NN_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call SetPlayerTechResearched(Player(1), 'Roen', 1)
    call SetPlayerTechResearched(Player(1), 'Rost', 2)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call TimerStart(CreateTimer(), 3.0, false, function NN_First)
endfunction

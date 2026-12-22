// What a net leaves of an errand (#2139). Scene 1, a human player's units under a Raider's net on their way: a Peasant to
// a building site, one to a damaged Farm, one bringing wood home, a patrolling Footman, a Paladin to an item and one to
// the Footman he shall heal. Scene 2, Gryphon Riders under Aerial Shackles and a Crypt Fiend's Web: two on a move, two
// told to move while they are held. The shackles end after 6 s. A row is written when a unit's order, its walking or its
// buff change, and for each order event of theirs (o none, p point, t target). hold-keeps-order.j has the moves, the
// tree and the fight, ensnare-order.j a computer's units.
// Run with: python3 tools/oww.py parity net-on-errands --timeout 200 --stock "Maps/(2)PlunderIsle.w3m"
// globals
//     unit array ne_unit
//     unit array ne_cast
//     string array ne_name
//     string array ne_spell
//     integer array ne_buff
//     integer array ne_order
//     boolean array ne_walks
//     boolean array ne_held
//     real array ne_px
//     real array ne_py
//     timer ne_clock = null
//     real ne_x = 0.0
//     real ne_y = 0.0
//     integer ne_step = 0
//     integer ne_n = 6
//     unit ne_farm = null
//     unit ne_hurt = null
//     item ne_item = null
//     destructable ne_tree = null
// endglobals

function NE_Clear takes player p returns nothing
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

function NE_Row takes string s returns nothing
    call Preload("PROBE " + R2SW(TimerGetElapsed(ne_clock), 1, 1) + " " + s)
endfunction

function NE_Order takes integer id returns string
    if id == 0 then
        return "none"
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        return I2S(id)
    endif
    return OrderId2String(id)
endfunction

function NE_Event takes nothing returns nothing
    local integer i = 1
    local string s = " gets o "
    loop
        exitwhen i > ne_n or GetTriggerUnit() == ne_unit[i]
        set i = i + 1
    endloop
    if i > ne_n then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = " gets p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = " gets t "
    endif
    call NE_Row(ne_name[i] + s + NE_Order(GetIssuedOrderId()))
endfunction

function NE_Poll takes nothing returns nothing
    local integer i = 1
    local integer order
    local boolean walks
    local boolean held
    local string s
    loop
        exitwhen i > ne_n
        set order = GetUnitCurrentOrder(ne_unit[i])
        set walks = RAbsBJ(GetUnitX(ne_unit[i]) - ne_px[i]) + RAbsBJ(GetUnitY(ne_unit[i]) - ne_py[i]) > 4.0
        set held = GetUnitAbilityLevel(ne_unit[i], ne_buff[i]) > 0
        if order != ne_order[i] or walks != ne_walks[i] or held != ne_held[i] then
            set s = ne_name[i] + ": " + NE_Order(order)
            if walks then
                set s = s + ", walks"
            else
                set s = s + ", stays"
            endif
            if held then
                set s = s + ", held"
            endif
            call NE_Row(s)
        endif
        set ne_order[i] = order
        set ne_walks[i] = walks
        set ne_held[i] = held
        set ne_px[i] = GetUnitX(ne_unit[i])
        set ne_py[i] = GetUnitY(ne_unit[i])
        set i = i + 1
    endloop
endfunction

function NE_Lane takes integer i returns real
    return ne_y + 600.0 - 220.0 * i
endfunction

function NE_Unit takes integer i, integer id, string name, integer caster, string spell, integer buff returns nothing
    set ne_name[i] = name
    set ne_spell[i] = spell
    set ne_buff[i] = buff
    set ne_unit[i] = CreateUnit(Player(0), id, ne_x - 200.0, NE_Lane(i), 180.0)
    set ne_cast[i] = CreateUnit(Player(1), caster, ne_x + 50.0, NE_Lane(i), 180.0)
    call SetUnitState(ne_cast[i], UNIT_STATE_MANA, 500.0)
    call PauseUnit(ne_cast[i], true)
    call SetUnitInvulnerable(ne_cast[i], true)
    call SetUnitAcquireRange(ne_unit[i], 0.0)
    set ne_px[i] = GetUnitX(ne_unit[i])
    set ne_py[i] = GetUnitY(ne_unit[i])
endfunction

function NE_Took takes integer i, string order, boolean took returns nothing
    if not took then
        call NE_Row(ne_name[i] + " refuses " + order)
    endif
endfunction

// 0 a caster beside each unit, half a second before its order: 1.29.2 refuses a target in the fog. 1 the order. 2 the
// casters stand still again.
function NE_All takes integer what returns nothing
    local integer i = 1
    loop
        exitwhen i > ne_n
        if what == 0 then
            call SetUnitPosition(ne_cast[i], GetUnitX(ne_unit[i]) + 150.0, GetUnitY(ne_unit[i]))
        elseif what == 1 then
            call PauseUnit(ne_cast[i], false)
            if not IssueTargetOrder(ne_cast[i], ne_spell[i], ne_unit[i]) then
                call NE_Row(ne_name[i] + ": " + ne_spell[i] + " refused")
            endif
        else
            call PauseUnit(ne_cast[i], true)
        endif
        set i = i + 1
    endloop
endfunction

// Quarter seconds.
function NE_Step takes nothing returns nothing
    set ne_step = ne_step + 1
    if ne_step == 1 then
        call NE_Row("scene 1")
        call NE_Unit(1, 'hpea', "build", 'orai', "ensnare", 'Beng')
        call NE_Unit(2, 'hpea', "repair", 'orai', "ensnare", 'Beng')
        call NE_Unit(3, 'hpea', "wood home", 'orai', "ensnare", 'Beng')
        call NE_Unit(4, 'hfoo', "patrol", 'orai', "ensnare", 'Beng')
        call NE_Unit(5, 'Hpal', "item", 'orai', "ensnare", 'Beng')
        call NE_Unit(6, 'Hpal', "heal", 'orai', "ensnare", 'Beng')
        set ne_farm = CreateUnit(Player(0), 'hhou', ne_x - 2000.0, NE_Lane(2), 270.0)
        call SetUnitState(ne_farm, UNIT_STATE_LIFE, 100.0)
        call CreateUnit(Player(0), 'htow', ne_x - 2700.0, NE_Lane(3), 270.0)
        set ne_tree = CreateDestructable('LTlt', ne_x - 360.0, NE_Lane(3), 0.0, 1.0, 0)
        set ne_item = CreateItem('ratf', ne_x - 2000.0, NE_Lane(5))
        set ne_hurt = CreateUnit(Player(0), 'hfoo', ne_x - 2500.0, NE_Lane(6), 0.0)
        call SetUnitState(ne_hurt, UNIT_STATE_LIFE, 50.0)
        call SelectHeroSkill(ne_unit[6], 'AHhb')
    elseif ne_step == 4 then
        call IssueTargetOrder(ne_unit[3], "harvest", ne_tree)
    elseif ne_step == 20 then
        call NE_Took(1, "to build", IssueBuildOrderById(ne_unit[1], 'hhou', ne_x - 2000.0, NE_Lane(1)))
        call NE_Took(2, "repair", IssueTargetOrder(ne_unit[2], "repair", ne_farm))
        call NE_Took(3, "to bring it home", IssueImmediateOrder(ne_unit[3], "returnresources"))
        call NE_Took(4, "patrol", IssuePointOrder(ne_unit[4], "patrol", ne_x - 2400.0, NE_Lane(4)))
        call NE_Took(5, "the item", IssueTargetOrder(ne_unit[5], "smart", ne_item))
        call NE_Took(6, "to heal", IssueTargetOrder(ne_unit[6], "holybolt", ne_hurt))
    elseif ne_step == 28 or ne_step == 148 then
        call NE_All(0)
    elseif ne_step == 30 or ne_step == 150 then
        call NE_Row("holds")
        call NE_All(1)
    elseif ne_step == 40 then
        call NE_All(2)
    elseif ne_step == 130 then
        call NE_Clear(Player(0))
        call NE_Clear(Player(1))
        call NE_Row("scene 2")
        set ne_n = 4
        call NE_Unit(1, 'hgry', "shackled", 'hdhw', "magicleash", 'Bmlt')
        call NE_Unit(2, 'hgry', "webbed", 'ucry', "web", 'Bwea')
        call NE_Unit(3, 'hgry', "told in shackles", 'hdhw', "magicleash", 'Bmlt')
        call NE_Unit(4, 'hgry', "told in a web", 'ucry', "web", 'Bwea')
    elseif ne_step == 140 then
        call IssuePointOrder(ne_unit[1], "move", ne_x - 2500.0, NE_Lane(1))
        call IssuePointOrder(ne_unit[2], "move", ne_x - 2500.0, NE_Lane(2))
    elseif ne_step == 158 then
        call NE_Took(3, "move", IssuePointOrder(ne_unit[3], "move", ne_x - 1200.0, NE_Lane(3)))
        call NE_Took(4, "move", IssuePointOrder(ne_unit[4], "move", ne_x - 1200.0, NE_Lane(4)))
    elseif ne_step == 174 then
        call NE_Row("no shackles")
        call IssueImmediateOrder(ne_cast[1], "stop")
        call IssueImmediateOrder(ne_cast[3], "stop")
    elseif ne_step == 230 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("net-on-errands.txt")
    endif
endfunction

function NE_First takes nothing returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function NE_Event)
    call TimerStart(CreateTimer(), 0.25, true, function NE_Step)
    call TimerStart(CreateTimer(), 0.1, true, function NE_Poll)
endfunction

function Probe_Start takes nothing returns nothing
    set ne_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set ne_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set ne_clock = CreateTimer()
    call TimerStart(ne_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call NE_Clear(Player(0))
    call NE_Clear(Player(1))
    call NE_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call SetPlayerTechResearched(Player(1), 'Roen', 1)
    call SetPlayerTechResearched(Player(1), 'Ruwb', 1)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 1000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 1000)
    call TimerStart(CreateTimer(), 3.0, false, function NE_First)
endfunction

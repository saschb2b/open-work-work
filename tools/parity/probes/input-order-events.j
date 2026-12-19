// SCENE for input-probe.py (#3004): which order events a player's own clicks and keys give a map. The script
// (input-order-events.txt) plays each stage, a chat line sN, on units at the start location:
//   s1  a Footman: right click on the ground           s2  a Footman: Move, then a click
//   s3  two Footmen: right click                       s4  a Footman: right click, then two with Shift
//   s5  a Footman: right click on the minimap          s6  two Footmen: Attack, then a click on the ground
//   s7  two Footmen: Patrol, then a click              s8  a Footman: right click into the trees
//   s9  a Footman: the same right click twice          s10 a Footman: Stop, Hold Position
//   s11 a Gryphon Rider: right click into the trees    s12 a Footman: right click beside another one
//   s13 a Footman: Move, then a click on another one   s14 a Footman: Patrol, then a click on another one
//   s15 a Footman: Attack, then a click on another one s16 a Footman: right click on another one
//   s17 a Footman: right click, then 2 s after the stage began the map's SetUnitPosition on the spot
//   s18 two Footmen: right click, then one with Shift  s19 a Footman: Move, then a click on an enemy
// input-order-targets.txt plays the Move and Patrol buttons on other targets, each a Footman's:
//   s20 Move on a tree       s21 Move on an item       s22 Patrol on a tree       s23 Patrol on an item
//   s24 Patrol on an enemy   s25 Move on an own Farm   s26 right click, then Move on another one behind Shift
//   s27 Patrol into trees    s28 Attack into trees     s29 Move on itself         s30 two of them: Move on one
//   s31 right click, then Patrol behind Shift          s32 right click into the trees behind Shift
//   s33 Patrol on an own Farm                          s34 Move on an enemy Farm
//   s35 Attack on a tree     s36 Attack on an item     s37 Attack on itself       s38 Patrol on itself
//   s39 a Mortar Team: Attack on a tree     s40 a Peasant: Attack on a tree
//   s41 a Footman and a Mortar Team: Attack on a tree
// Rows beside the lib's: "EV <event> <unit> <order> <x> <y> now <current order>" from the player's unit events,
// "on <name>" ends a target order's row, "UNIT ..." comes from the first unit's own events. The point is whole units, 0 0 without one.
// globals
//     unit array oe_unit
//     trigger oe_own = null
// endglobals

function Oe_Order takes integer id returns string
    local string s = OrderId2String(id)
    if id == 0 then
        return "none"
    elseif s == null or s == "" then
        return I2S(id)
    endif
    return s
endfunction

function Oe_Target takes nothing returns string
    if GetOrderTargetUnit() != null then
        return " on " + IP_Name(GetOrderTargetUnit())
    elseif GetOrderTargetItem() != null then
        return " on item"
    elseif GetOrderTargetDestructable() != null then
        return " on tree"
    endif
    return ""
endfunction

function Oe_Row takes string from returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "order"
    if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER or e == EVENT_UNIT_ISSUED_POINT_ORDER then
        set s = "point"
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER or e == EVENT_UNIT_ISSUED_TARGET_ORDER then
        set s = "target"
    endif
    call IP_Row(from + " " + s + " " + IP_Name(GetTriggerUnit()) + " " + Oe_Order(GetIssuedOrderId()) + " " + I2S(R2I(GetOrderPointX())) + " " + I2S(R2I(GetOrderPointY())) + " now " + Oe_Order(GetUnitCurrentOrder(GetTriggerUnit())) + Oe_Target())
endfunction

function Oe_Player takes nothing returns nothing
    call Oe_Row("EV")
endfunction

function Oe_Unit takes nothing returns nothing
    call Oe_Row("UNIT")
endfunction

function Oe_Add takes integer id, real dx, string name returns unit
    local unit u = IP_Make(Player(0), id, GetStartLocationX(0) + dx, GetStartLocationY(0), name)
    call IP_Watch(u)
    return u
endfunction

function Oe_Teleport takes nothing returns nothing
    call IP_Row("TELEPORT from " + Oe_Order(GetUnitCurrentOrder(oe_unit[0])))
    call SetUnitPosition(oe_unit[0], GetUnitX(oe_unit[0]), GetUnitY(oe_unit[0]))
    call IP_Row("TELEPORT to " + Oe_Order(GetUnitCurrentOrder(oe_unit[0])))
endfunction

function Scene_Stage takes nothing returns nothing
    call ClearSelection()
    if ip_stage == 11 then
        set oe_unit[0] = Oe_Add('hgry', 0.0, "gryphon")
    elseif ip_stage == 39 then
        set oe_unit[0] = Oe_Add('hmtm', 0.0, "mortar")
    elseif ip_stage == 40 then
        set oe_unit[0] = Oe_Add('hpea', 0.0, "peasant")
    else
        set oe_unit[0] = Oe_Add('hfoo', 0.0, "foot")
    endif
    call SelectUnit(oe_unit[0], true)
    if ip_stage == 19 or ip_stage == 24 then
        call IP_Make(Player(1), 'hfoo', GetStartLocationX(0) + 160.0, GetStartLocationY(0), "foe")
    elseif ip_stage == 25 or ip_stage == 33 then
        call IP_Make(Player(0), 'hhou', GetStartLocationX(0) + 320.0, GetStartLocationY(0), "farm")
    elseif ip_stage == 34 then
        call IP_Make(Player(1), 'hhou', GetStartLocationX(0) + 320.0, GetStartLocationY(0), "foefarm")
    elseif ip_stage == 20 or ip_stage == 22 or ip_stage == 35 or ip_stage >= 39 then
        call IP_Tree(GetStartLocationX(0) + 160.0, GetStartLocationY(0))
    elseif ip_stage == 21 or ip_stage == 23 or ip_stage == 36 then
        call IP_Item('ratf', GetStartLocationX(0) + 160.0, GetStartLocationY(0))
    elseif ip_stage == 3 or ip_stage == 6 or ip_stage == 7 or (ip_stage >= 12 and ip_stage != 17 and ip_stage < 20) or ip_stage == 26 or ip_stage == 30 then
        set oe_unit[1] = Oe_Add('hfoo', 160.0, "mate")
        if ip_stage < 12 or ip_stage == 18 or ip_stage == 30 then
            call SelectUnit(oe_unit[1], true)
        endif
    endif
    if ip_stage == 41 then
        set oe_unit[1] = Oe_Add('hmtm', -160.0, "mortar")
        call SelectUnit(oe_unit[1], true)
    endif
    set oe_own = CreateTrigger()
    call TriggerRegisterUnitEvent(oe_own, oe_unit[0], EVENT_UNIT_ISSUED_ORDER)
    call TriggerRegisterUnitEvent(oe_own, oe_unit[0], EVENT_UNIT_ISSUED_POINT_ORDER)
    call TriggerRegisterUnitEvent(oe_own, oe_unit[0], EVENT_UNIT_ISSUED_TARGET_ORDER)
    call TriggerAddAction(oe_own, function Oe_Unit)
    if ip_stage == 17 then
        call TimerStart(CreateTimer(), 2.0, false, function Oe_Teleport)
    endif
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Oe_Player)
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call IP_Begin(115.0)
endfunction

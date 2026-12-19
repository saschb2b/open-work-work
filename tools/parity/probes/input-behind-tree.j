// SCENE for input-probe.py: what the pointer finds behind a tree. Each stage (chat line sN) makes one actor of player
// 0 at the left (selected by script) and a tree at the right with one target north of it, so that the crown covers the
// target on the screen. The script points at the crown, then clicks or right-clicks it, or clicks it with Attack
// (s14 to s16) or the Peasant's Gather (s17 to s20) armed. s21 is a Footman's right click on the item alone, and
// WALK where the actor stands 2 s later.
// Actors: P Peasant, F Footman, - none. Targets: F own Footman, E enemy Footman, I Claws of Attack, B barrel,
// - none, N no tree but an own Footman, to see where it stands, J no tree but the Claws of Attack.
// Rows beside the lib's: "EV <unit> <order> <target>" for each target or point order.
// globals
//     string array bt_actor
//     string array bt_target
//     destructable bt_barrel = null
// endglobals

function Bt_Order takes nothing returns nothing
    local string s = OrderId2String(GetIssuedOrderId())
    if s == null or s == "" then
        set s = I2S(GetIssuedOrderId())
    endif
    if GetOrderTargetUnit() != null then
        set s = s + " " + IP_Name(GetOrderTargetUnit())
    elseif GetOrderTargetItem() != null then
        set s = s + " item"
    elseif GetOrderTargetDestructable() != null then
        if GetDestructableTypeId(GetOrderTargetDestructable()) == 'LTbr' then
            set s = s + " barrel"
        else
            set s = s + " tree"
        endif
    else
        set s = s + " ground"
    endif
    call IP_Row("EV " + IP_Name(GetTriggerUnit()) + " " + s)
endfunction

function Scene_Stage takes nothing returns nothing
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    local string a = bt_actor[ip_stage]
    local string t = bt_target[ip_stage]
    local unit u = null
    if bt_barrel != null then
        call RemoveDestructable(bt_barrel)
        set bt_barrel = null
    endif
    if a == "P" then
        set u = IP_Make(Player(0), 'hpea', x - 350.0, y, "actor")
    elseif a == "F" then
        set u = IP_Make(Player(0), 'hfoo', x - 350.0, y, "actor")
    endif
    if t != "N" and t != "J" then
        call IP_Tree(x + 225.0, y - 100.0)
    endif
    if t == "F" or t == "N" then
        call IP_Make(Player(0), 'hfoo', x + 225.0, y, "own")
    elseif t == "E" then
        call IP_Make(Player(2), 'hfoo', x + 225.0, y, "enemy")
    elseif t == "I" or t == "J" then
        call IP_Item('ratf', x + 225.0, y)
    elseif t == "B" then
        set bt_barrel = CreateDestructable('LTbr', x + 225.0, y, 270.0, 1.0, 0)
    endif
    if u != null then
        call SelectUnit(u, true)
    endif
    call SetCameraPosition(x, y)
    call ClearTextMessages()
    if ip_stage == 21 then
        call TriggerSleepAction(5.0)
        call IP_Row("WALK " + IP_Round(GetUnitX(u) - x) + " " + IP_Round(GetUnitY(u) - y) + " " + I2S(GetUnitCurrentOrder(u)))
    endif
endfunction

function Bt_Set takes integer n, string a, string t returns nothing
    set bt_actor[n] = a
    set bt_target[n] = t
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function Bt_Order)
    call Bt_Set(1, "-", "N")
    call Bt_Set(2, "-", "F")
    call Bt_Set(3, "-", "E")
    call Bt_Set(4, "-", "I")
    call Bt_Set(5, "-", "B")
    call Bt_Set(6, "P", "-")
    call Bt_Set(7, "P", "F")
    call Bt_Set(8, "P", "E")
    call Bt_Set(9, "F", "-")
    call Bt_Set(10, "F", "F")
    call Bt_Set(11, "F", "E")
    call Bt_Set(12, "F", "I")
    call Bt_Set(13, "F", "B")
    call Bt_Set(14, "F", "E")
    call Bt_Set(15, "F", "-")
    call Bt_Set(16, "P", "E")
    call Bt_Set(17, "P", "F")
    call Bt_Set(18, "P", "E")
    call Bt_Set(19, "P", "-")
    call Bt_Set(20, "P", "N")
    call Bt_Set(21, "F", "J")
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call IP_Begin(900.0)
endfunction

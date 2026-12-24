// SCENE for input-probe.py (#3267): the events a player's click on a production button gives a map. The script
// (input-production-orders.txt) plays each stage, a chat line sN, on own buildings at the start location:
//   s1  a Town Hall: Train Peasant, then Cancel          s2  a Town Hall: Upgrade to Keep, then Cancel
//   s3  a Barracks: Train Footman twice                  s4  a Blacksmith: its first research, then Cancel
//   s5  two Barracks: Train Footman twice                s6  an Altar: its first Hero, then Cancel
//   s7  a Barracks without gold: Train Footman           s8  a Town Hall with Defend: Upgrade to Keep, then Cancel
//   s9  an order by script beside it: a Barracks told to train a Footman
//   s10 a Peasant: Build, Farm and a click on the ground
// Rows beside the lib's: "EV <event> <building> <order> now <current order> gold <gold>" from the player's unit events.
// globals
//     unit array po_unit
// endglobals

function Po_Order takes integer id returns string
    local string s = OrderId2String(id)
    if id == 0 then
        return "none"
    elseif s == null or s == "" then
        return I2S(id)
    endif
    return s
endfunction

function Po_Row takes string what, unit u returns nothing
    call IP_Row("EV " + what + " " + IP_Name(u) + " now " + Po_Order(GetUnitCurrentOrder(u)) + " Adef " + I2S(GetUnitAbilityLevel(u, 'Adef')) + " gold " + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)) + " food " + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED)))
endfunction

function Po_Ordered takes nothing returns nothing
    call Po_Row("order " + Po_Order(GetIssuedOrderId()), GetTriggerUnit())
endfunction

function Po_Event takes nothing returns nothing
    call Po_Row(I2S(GetHandleId(GetTriggerEventId())), GetTriggerUnit())
endfunction

function Po_Add takes integer id, real dx, string name returns unit
    local unit u = IP_Make(Player(0), id, GetStartLocationX(0) + dx, GetStartLocationY(0), name)
    call IP_Watch(u)
    call SelectUnit(u, true)
    return u
endfunction

function Scene_Stage takes nothing returns nothing
    call ClearSelection()
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    if ip_stage == 1 or ip_stage == 2 or ip_stage == 8 then
        set po_unit[0] = Po_Add('htow', 0.0, "hall")
    elseif ip_stage == 4 then
        set po_unit[0] = Po_Add('hbla', 0.0, "smith")
    elseif ip_stage == 6 then
        set po_unit[0] = Po_Add('halt', 0.0, "altar")
    elseif ip_stage == 10 then
        set po_unit[0] = Po_Add('hpea', 0.0, "peasant")
    else
        set po_unit[0] = Po_Add('hbar', -200.0, "barracks")
    endif
    if ip_stage == 5 then
        set po_unit[1] = Po_Add('hbar', 200.0, "second")
    elseif ip_stage == 7 then
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 0)
    elseif ip_stage == 8 then
        call UnitAddAbility(po_unit[0], 'Adef')
    elseif ip_stage == 9 then
        if IssueImmediateOrderById(po_unit[0], 'hfoo') then
            call IP_Row("ORDERED true")
        endif
    endif
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    call SetPlayerTechResearched(Player(0), 'Rhde', 1)
    call CreateUnit(Player(0), 'hhou', GetStartLocationX(0) - 900.0, GetStartLocationY(0) + 600.0, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Po_Ordered)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_TRAIN_START, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_TRAIN_CANCEL, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_UPGRADE_START, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_UPGRADE_CANCEL, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_RESEARCH_START, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_RESEARCH_CANCEL, null)
    call TriggerAddAction(t, function Po_Event)
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call IP_Begin(70.0)
endfunction

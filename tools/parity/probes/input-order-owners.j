// SCENE for input-probe.py (#3041, #3037): a player's clicks on units of a slot nobody plays, and on units an order cannot
// simply take. The script (input-order-owners.txt) plays each stage on a Footman at the start location:
//   s1  right click on a Footman of slot 6, which Lost Temple does not have     s2  the same on its Farm
//   s3  Patrol on that Footman            s4  right click on it, once the slot is allied to the player
//   s5  right click on an invulnerable enemy      s6  Attack on it              s7  Attack on a Gold Mine
//   s8  right click on an enemy Gryphon Rider     s9  Attack on it
//   s10 two Footmen: right click on an own Farm   s11 two Footmen: right click on another own one
//   s12 Attack on an own invulnerable one         s13 right click on a Gold Mine
// Rows as input-order-events.j: the issued event, its order, the order read inside it and its target. "END <stage>" says
// 2.2 s after the click whether the first Footman has hurt the target, and its order.
// globals
//     unit array ow_unit
//     unit ow_aim = null
//     boolean ow_hit = false
// endglobals

function Ow_Order takes integer id returns string
    local string s = OrderId2String(id)
    if id == 0 then
        return "none"
    elseif s == null or s == "" then
        return I2S(id)
    endif
    return s
endfunction

function Ow_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "order"
    if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "point"
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "target"
    endif
    if GetOrderTargetUnit() == ow_aim and ow_aim != null then
        set s = s + " on aim"
    endif
    call IP_Row("EV " + IP_Name(GetTriggerUnit()) + " " + Ow_Order(GetIssuedOrderId()) + " " + s + " now " + Ow_Order(GetUnitCurrentOrder(GetTriggerUnit())))
endfunction

function Ow_Hurt takes nothing returns nothing
    if GetEventDamageSource() == ow_unit[0] then
        set ow_hit = true
    endif
endfunction

function Ow_End takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    if ow_hit then
        call IP_Row("END " + I2S(ip_stage) + " hit, " + Ow_Order(GetUnitCurrentOrder(ow_unit[0])))
    else
        call IP_Row("END " + I2S(ip_stage) + " no hit, " + Ow_Order(GetUnitCurrentOrder(ow_unit[0])))
    endif
endfunction

function Ow_Aim takes integer p, integer id, real dx returns nothing
    local trigger t = CreateTrigger()
    set ow_aim = IP_Make(Player(p), id, GetStartLocationX(0) + dx, GetStartLocationY(0), "aim")
    call TriggerRegisterUnitEvent(t, ow_aim, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function Ow_Hurt)
    call SetUnitAcquireRange(ow_aim, 0.0)
endfunction

function Scene_Stage takes nothing returns nothing
    set ow_hit = false
    set ow_unit[0] = IP_Make(Player(0), 'hfoo', GetStartLocationX(0), GetStartLocationY(0), "foot")
    call SetUnitAcquireRange(ow_unit[0], 0.0)
    call SelectUnit(ow_unit[0], true)
    call SetPlayerAlliance(Player(0), Player(6), ALLIANCE_PASSIVE, ip_stage == 4)
    call SetPlayerAlliance(Player(6), Player(0), ALLIANCE_PASSIVE, ip_stage == 4)
    if ip_stage == 1 or ip_stage == 3 or ip_stage == 4 then
        call Ow_Aim(6, 'hfoo', 160.0)
        call PauseUnit(ow_aim, true)
    elseif ip_stage == 2 then
        call Ow_Aim(6, 'hhou', 320.0)
    elseif ip_stage == 5 or ip_stage == 6 then
        call Ow_Aim(1, 'hfoo', 160.0)
        call PauseUnit(ow_aim, true)
    elseif ip_stage == 7 or ip_stage == 13 then
        call Ow_Aim(PLAYER_NEUTRAL_PASSIVE, 'ngol', 320.0)
    elseif ip_stage == 8 or ip_stage == 9 then
        call Ow_Aim(1, 'hgry', 160.0)
        call PauseUnit(ow_aim, true)
    elseif ip_stage == 10 then
        call Ow_Aim(0, 'hhou', 320.0)
    elseif ip_stage == 11 or ip_stage == 12 then
        call Ow_Aim(0, 'hfoo', 160.0)
    endif
    if ip_stage == 5 or ip_stage == 6 or ip_stage == 12 then
        call SetUnitInvulnerable(ow_aim, true)
    endif
    if ip_stage == 10 or ip_stage == 11 then
        set ow_unit[1] = IP_Make(Player(0), 'hfoo', GetStartLocationX(0) - 160.0, GetStartLocationY(0), "mate")
        call SelectUnit(ow_unit[1], true)
    endif
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call TimerStart(CreateTimer(), 3.5, false, function Ow_End)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Ow_Event)
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call IP_Begin(72.0)
endfunction

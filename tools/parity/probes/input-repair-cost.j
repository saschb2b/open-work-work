// SCENE for input-probe.py (#3322): what the player reads and what the worker does when Repair is clicked without enough
// gold or lumber. Chat line sN makes a Peasant 300 west of a damaged Farm that lies under the camera and selects it. The
// script presses R and clicks the Farm, or right-clicks it. The shots have the message and the card.
//   gold and lumber: s1 0 0, s2 500 0, s3 0 500, s4 500 500, s5 0 0 with a right-click, s6 0 0 with two Peasants
//   s7 500 500, and none from 2.5 s on; s8 0 0 and a Farm without damage; s9 0 0 and a Siege Engine; s10 1 1
// "issued NAME ORDER" is the event of an order a unit of player 0 gets.
// globals
//     real rk_x = 0.0
//     real rk_y = 0.0
//     timer rk_wait = null
// endglobals

function RK_Issued takes nothing returns nothing
    call IP_Row("issued " + IP_Name(GetTriggerUnit()) + " " + I2S(GetIssuedOrderId()))
endfunction

function RK_Money takes integer gold, integer lumber returns nothing
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, gold)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, lumber)
endfunction

function RK_Broke takes nothing returns nothing
    call RK_Money(0, 0)
endfunction

function RK_Worker takes real dy, string name returns nothing
    local unit u = IP_Make(Player(0), 'hpea', rk_x - 300.0, rk_y + dy, name)
    call IP_Watch(u)
    call SelectUnit(u, true)
    set u = null
endfunction

function Scene_Stage takes nothing returns nothing
    local unit t
    call SetCameraPosition(rk_x, rk_y)
    if ip_stage == 9 then
        set t = IP_Make(Player(0), 'hmtt', rk_x, rk_y, "tank")
    else
        set t = IP_Make(Player(0), 'hhou', rk_x, rk_y, "farm")
    endif
    if ip_stage != 8 then
        call SetUnitState(t, UNIT_STATE_LIFE, 100.0)
    endif
    if ip_stage == 2 then
        call RK_Money(500, 0)
    elseif ip_stage == 3 then
        call RK_Money(0, 500)
    elseif ip_stage == 4 or ip_stage == 7 then
        call RK_Money(500, 500)
    elseif ip_stage == 10 then
        call RK_Money(1, 1)
    else
        call RK_Money(0, 0)
    endif
    call RK_Worker(0.0, "peasant")
    if ip_stage == 6 then
        call RK_Worker(120.0, "second")
    elseif ip_stage == 7 then
        call TimerStart(rk_wait, 3.5, false, function RK_Broke)
    endif
    set t = null
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    set rk_wait = CreateTimer()
    set rk_x = GetStartLocationX(0)
    set rk_y = GetStartLocationY(0)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function RK_Issued)
    call SetCameraPosition(rk_x, rk_y)
    call IP_Begin(80.0)
    set t = null
endfunction

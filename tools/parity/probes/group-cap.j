//===========================================================================
// PROBE (issue #751): which units of a group larger than 12 a group order takes in 1.29.2, on the flat map
// unreachable.j uses (docs/games/warcraft-3/group-order-spread.md has the commands; result group-cap-flat.txt).
// Each scene makes units of Player 0 in a block around (-1500, 0), rows along x and columns along y, logs the group's
// ForGroup order with each unit's handle id, then gives the group one order. Triggers log every issued order with the
// unit's index (its creation order), so which units took it is read directly.
//   c1  24 Footmen, 6 x 4, GroupPointOrder "move"          c2  the same, added to the group in reverse
//   c3  24 Footmen, GroupImmediateOrder "holdposition"    c4  24 Footmen, GroupTargetOrder "move" on a Peasant
//   c5  13 Footmen in one column across                    c6  24 Footmen, the same GroupPointOrder twice at once
//   c7  12 Footmen and 12 Riflemen, every second one       c8  24 Footmen, GroupPointOrder "attack"
// Lines: "PROBE t=<s> <scene> P|O|E|G|I|T|M ...": G <i> <handle> in ForGroup order; I|T|M <i> <order> for point,
// target and immediate orders; E <i> <x> <y> <current order> at the end.
//
// globals
//         timer route_clock = null
//         string route_map = ""
//         string route_scene = "-"
//         integer route_step = 0
//         integer route_count = 0
//         unit array route_units
//         group route_group = null
//         unit route_target = null
// endglobals
//===========================================================================
function Route_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(route_clock), 1, 2) + " " + route_scene + " " + s)
endfunction

function Route_XY takes real x, real y returns string
    return R2SW(x, 1, 1) + " " + R2SW(y, 1, 1)
endfunction

// The unit's index in creation order, -1 when it is not one of the scene's.
function Route_Index takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= route_count
        if route_units[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function Route_Member takes nothing returns nothing
    call Route_Log("G " + I2S(Route_Index(GetEnumUnit())) + " " + I2S(GetHandleId(GetEnumUnit())))
endfunction

// rows x cols units of type id, id2 in every second place, 72 apart, centred on (-1500, 0); added in reverse when asked.
function Route_Block takes string name, integer id, integer id2, integer rows, integer cols, boolean reverse returns nothing
    local integer r = 0
    local integer c
    local integer i
    local unit u
    set route_scene = name
    set route_count = 0
    set route_group = CreateGroup()
    call Route_Log("S start")
    loop
        exitwhen r >= rows
        set c = 0
        loop
            exitwhen c >= cols
            if ModuloInteger(route_count, 2) == 1 then
                set u = CreateUnit(Player(0), id2, -1500.0 + (r - (rows - 1) * 0.5) * 72.0, (c - (cols - 1) * 0.5) * 72.0, 0.0)
            else
                set u = CreateUnit(Player(0), id, -1500.0 + (r - (rows - 1) * 0.5) * 72.0, (c - (cols - 1) * 0.5) * 72.0, 0.0)
            endif
            set route_units[route_count] = u
            call Route_Log("P f" + I2S(route_count) + " " + Route_XY(GetUnitX(u), GetUnitY(u)) + " " + I2S(GetHandleId(u)))
            set route_count = route_count + 1
            set c = c + 1
        endloop
        set r = r + 1
    endloop
    set i = 0
    loop
        exitwhen i >= route_count
        if reverse then
            call GroupAddUnit(route_group, route_units[route_count - 1 - i])
        else
            call GroupAddUnit(route_group, route_units[i])
        endif
        set i = i + 1
    endloop
    call ForGroup(route_group, function Route_Member)
    set u = null
endfunction

function Route_End takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= route_count
        call Route_Log("E f" + I2S(i) + " " + Route_XY(GetUnitX(route_units[i]), GetUnitY(route_units[i])) + " " + I2S(GetUnitCurrentOrder(route_units[i])))
        call RemoveUnit(route_units[i])
        set route_units[i] = null
        set i = i + 1
    endloop
    set route_count = 0
    if route_target != null then
        call RemoveUnit(route_target)
        set route_target = null
    endif
    call DestroyGroup(route_group)
    set route_group = null
    call PreloadGenEnd("group-cap-part.txt")
endfunction

function Route_Setup takes integer k returns nothing
    if k == 0 then
        call Route_Block("c1", 'hfoo', 'hfoo', 6, 4, false)
    elseif k == 1 then
        call Route_Block("c2", 'hfoo', 'hfoo', 6, 4, true)
    elseif k == 2 then
        call Route_Block("c3", 'hfoo', 'hfoo', 6, 4, false)
    elseif k == 3 then
        call Route_Block("c4", 'hfoo', 'hfoo', 6, 4, false)
        set route_target = CreateUnit(Player(0), 'hpea', 1000.0, 0.0, 0.0)
    elseif k == 4 then
        call Route_Block("c5", 'hfoo', 'hfoo', 1, 13, false)
    elseif k == 5 then
        call Route_Block("c6", 'hfoo', 'hfoo', 6, 4, false)
    elseif k == 6 then
        call Route_Block("c7", 'hfoo', 'hrif', 6, 4, false)
    elseif k == 7 then
        call Route_Block("c8", 'hfoo', 'hfoo', 6, 4, false)
    endif
endfunction

function Route_Orders takes integer k returns nothing
    call Route_Log("O")
    if k == 2 then
        call GroupImmediateOrder(route_group, "holdposition")
    elseif k == 3 then
        call GroupTargetOrder(route_group, "move", route_target)
    elseif k == 5 then
        call GroupPointOrder(route_group, "move", 1000.0, 0.0)
        call Route_Log("O again")
        call GroupPointOrder(route_group, "move", 1000.0, 0.0)
    elseif k == 7 then
        call GroupPointOrder(route_group, "attack", 1000.0, 0.0)
    else
        call GroupPointOrder(route_group, "move", 1000.0, 0.0)
    endif
endfunction

function Route_IssuedPoint takes nothing returns nothing
    call Route_Log("I " + I2S(Route_Index(GetTriggerUnit())) + " " + I2S(GetIssuedOrderId()) + " " + Route_XY(GetOrderPointX(), GetOrderPointY()))
endfunction

function Route_IssuedTarget takes nothing returns nothing
    call Route_Log("T " + I2S(Route_Index(GetTriggerUnit())) + " " + I2S(GetIssuedOrderId()))
endfunction

function Route_IssuedImmediate takes nothing returns nothing
    call Route_Log("M " + I2S(Route_Index(GetTriggerUnit())) + " " + I2S(GetIssuedOrderId()))
endfunction

// Scene k sets up at step 14k + 1, orders a second later and ends at 14k + 13.
function Route_Step takes nothing returns nothing
    local integer s = route_step
    local integer k = (s - 1) / 14
    set route_step = route_step + 1
    if s < 1 then
        return
    elseif k > 7 then
        set route_scene = "done"
        call Route_Log("S end")
        call PreloadGenEnd("group-cap-" + route_map + ".txt")
        call PauseTimer(GetExpiredTimer())
    elseif ModuloInteger(s - 1, 14) == 0 then
        call Route_Setup(k)
    elseif ModuloInteger(s - 1, 14) == 1 then
        call Route_Orders(k)
    elseif ModuloInteger(s - 1, 14) == 12 then
        call Route_End()
    endif
endfunction

function Route_Start takes string map returns nothing
    local trigger t
    set route_map = map
    set route_clock = CreateTimer()
    call TimerStart(route_clock, 100000.0, false, null)
    call SetGameSpeed(MAP_SPEED_FASTEST)
    call PreloadGenClear()
    call PreloadGenStart()
    call Route_Log("S map " + map)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function Route_IssuedPoint)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Route_IssuedTarget)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function Route_IssuedImmediate)
    call TimerStart(CreateTimer(), 1.0, true, function Route_Step)
    set t = null
endfunction

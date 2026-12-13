//===========================================================================
// PROBE (issue #718): whether 1.29.2's units wait behind a friendly unit in their way, on the flat map unreachable.j
// uses (docs/games/warcraft-3/move-yield.md has the commands; result move-converge-flat.txt). On (2)EchoIsles a
// 3 x 4 block of Footmen each ordered alone stopped for 0.5 to 0.9 s again and again while it filed into a column out
// of its base, and Open Work Work's never stopped. The lane scenes close the cells beside y = 0 from x -800 to 800,
// leaving a lane 128 wide.
//   v1  12 Footmen, 4 x 3, 72 apart, each ordered alone to (2000, 0)      v2  the same through the lane
//   v3  a Peasant 100 ahead of a Footman, both to (2000, 0)                v4  the same through the lane
//   v5  the 12 by one GroupPointOrder through the lane                     v6  2 Footmen 72 apart through the lane
// Lines as group-order.j's.
//
// globals
//         timer route_clock = null
//         string route_map = ""
//         string route_scene = "-"
//         integer route_step = 0
//         integer route_count = 0
//         unit array route_units
//         real array route_lx
//         real array route_ly
//         group route_group = null
//         trigger route_trig = null
//         boolean route_lane = false
// endglobals
//===========================================================================
function Route_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(route_clock), 1, 2) + " " + route_scene + " " + s)
endfunction

function Route_XY takes real x, real y returns string
    return R2SW(x, 1, 1) + " " + R2SW(y, 1, 1)
endfunction

function Route_Cells takes real x0, real y0, real x1, real y1, boolean walk returns nothing
    local real x = x0 + 16.0
    local real y
    loop
        exitwhen x > x1
        set y = y0 + 16.0
        loop
            exitwhen y > y1
            call SetTerrainPathable(x, y, PATHING_TYPE_WALKABILITY, walk)
            set y = y + 32.0
        endloop
        set x = x + 32.0
    endloop
endfunction

// The lane: walls beside y = 0 from x -800 to 800, 128 apart; opened again at the scene's end.
function Route_Lane takes boolean walk returns nothing
    call Route_Cells(-800.0, 64.0, 800.0, 448.0, walk)
    call Route_Cells(-800.0, -448.0, 800.0, -64.0, walk)
    set route_lane = not walk
    if not walk then
        call Route_Log("B lane")
    endif
endfunction

// One unit of Player 0 added to the scene.
function Route_Unit takes integer id, real x, real y returns nothing
    local unit u = CreateUnit(Player(0), id, x, y, 0.0)
    set route_units[route_count] = u
    set route_lx[route_count] = GetUnitX(u)
    set route_ly[route_count] = GetUnitY(u)
    call GroupAddUnit(route_group, u)
    call Route_Log("P f" + I2S(route_count) + " " + Route_XY(route_lx[route_count], route_ly[route_count]))
    set route_count = route_count + 1
    set u = null
endfunction

// rows x cols units of type id, id2 in every second place, gap apart, centred on (x, y).
function Route_Block takes string name, integer id, integer id2, integer rows, integer cols, real gap, real x, real y returns nothing
    local integer r = 0
    local integer c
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
                set u = CreateUnit(Player(0), id2, x + (r - (rows - 1) * 0.5) * gap, y + (c - (cols - 1) * 0.5) * gap, 0.0)
            else
                set u = CreateUnit(Player(0), id, x + (r - (rows - 1) * 0.5) * gap, y + (c - (cols - 1) * 0.5) * gap, 0.0)
            endif
            set route_units[route_count] = u
            set route_lx[route_count] = GetUnitX(u)
            set route_ly[route_count] = GetUnitY(u)
            call GroupAddUnit(route_group, u)
            call Route_Log("P f" + I2S(route_count) + " " + Route_XY(route_lx[route_count], route_ly[route_count]))
            set route_count = route_count + 1
            set c = c + 1
        endloop
        set r = r + 1
    endloop
    set u = null
endfunction

// The group order, or one order per unit when alone is true.
function Route_Order takes real x, real y, boolean alone returns nothing
    local integer i = 0
    if not alone then
        call GroupPointOrder(route_group, "move", x, y)
    endif
    loop
        exitwhen i >= route_count
        if alone then
            call IssuePointOrder(route_units[i], "move", x, y)
        endif
        call Route_Log("O f" + I2S(i) + " " + Route_XY(x, y))
        set i = i + 1
    endloop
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
    call DestroyGroup(route_group)
    set route_group = null
    if route_lane then
        call Route_Lane(true)
    endif
    call PreloadGenEnd("move-converge-part.txt")
endfunction

function Route_Tick takes nothing returns nothing
    local integer i = 0
    local unit u
    loop
        exitwhen i >= route_count
        set u = route_units[i]
        if RAbsBJ(GetUnitX(u) - route_lx[i]) > 1.0 or RAbsBJ(GetUnitY(u) - route_ly[i]) > 1.0 then
            set route_lx[i] = GetUnitX(u)
            set route_ly[i] = GetUnitY(u)
            call Route_Log("P f" + I2S(i) + " " + Route_XY(route_lx[i], route_ly[i]))
        endif
        set i = i + 1
    endloop
    set u = null
endfunction

// Scene k sets up at step 30k + 1, orders a second later and ends at 30k + 29.
function Route_Setup takes integer k returns nothing
    if k == 0 or k == 1 or k == 4 then
        call Route_Block("v" + I2S(k + 1), 'hfoo', 'hfoo', 4, 3, 72.0, -1500.0, 0.0)
    elseif k == 2 or k == 3 then
        set route_scene = "v" + I2S(k + 1)
        set route_count = 0
        set route_group = CreateGroup()
        call Route_Log("S start")
        call Route_Unit('hpea', -1400.0, 0.0)
        call Route_Unit('hfoo', -1500.0, 0.0)
    elseif k == 5 then
        set route_scene = "v6"
        set route_count = 0
        set route_group = CreateGroup()
        call Route_Log("S start")
        call Route_Unit('hfoo', -1428.0, 0.0)
        call Route_Unit('hfoo', -1500.0, 0.0)
    endif
    if k == 1 or k == 3 or k == 4 or k == 5 then
        call Route_Lane(false)
    endif
endfunction

function Route_Orders takes integer k returns nothing
    call Route_Order(2000.0, 0.0, k != 4)
endfunction

function Route_Issued takes nothing returns nothing
    call Route_Log("I " + Route_XY(GetUnitX(GetTriggerUnit()), GetUnitY(GetTriggerUnit())) + " " + I2S(GetIssuedOrderId()) + " " + Route_XY(GetOrderPointX(), GetOrderPointY()))
endfunction

function Route_Step takes nothing returns nothing
    local integer s = route_step
    local integer k = (s - 1) / 30
    set route_step = route_step + 1
    if s < 1 then
        return
    elseif k > 5 then
        set route_scene = "done"
        call Route_Log("S end")
        call PreloadGenEnd("move-converge-" + route_map + ".txt")
        call PauseTimer(GetExpiredTimer())
    elseif ModuloInteger(s - 1, 30) == 0 then
        call Route_Setup(k)
    elseif ModuloInteger(s - 1, 30) == 1 then
        call Route_Orders(k)
    elseif ModuloInteger(s - 1, 30) == 16 then
        call Route_End()
    endif
endfunction

function Route_Start takes string map returns nothing
    set route_map = map
    set route_clock = CreateTimer()
    call TimerStart(route_clock, 100000.0, false, null)
    call SetGameSpeed(MAP_SPEED_FASTEST)
    call PreloadGenClear()
    call PreloadGenStart()
    call Route_Log("S map " + map)
    set route_trig = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(route_trig, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(route_trig, function Route_Issued)
    call TimerStart(CreateTimer(), 0.1, true, function Route_Tick)
    call TimerStart(CreateTimer(), 1.0, true, function Route_Step)
endfunction

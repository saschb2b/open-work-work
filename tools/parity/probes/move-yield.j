//===========================================================================
// PROBE (issue #718): which of two walkers of one player 1.29.2 stands when one overtakes or crosses the other, on the
// flat map unreachable.j uses (docs/games/warcraft-3/move-yield.md has the commands; result move-yield-flat.txt). Each
// unit walks to a point of its own, 2000 east on its start line, unless said otherwise.
//   w1  Peasant 100 ahead of a Footman, same line, both to (2000, 0)   w2..w5  the Footman's line 40, 60, 90, 130 aside
//   w6  Footman 100 ahead of a Knight, same line                       w7  w1 with the Footman created first
//   w8  two Footmen crossing at right angles, meeting at (-300, 0)      w9  a Footman walking through an idle Peasant
//   w10 a Footman 100 ahead of a Footman, same line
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
//         real array route_dx
//         real array route_dy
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

// One unit of Player 0 added to the scene, walking to (dx, dy) when ordered; dx 99999 stays idle.
function Route_Walker takes integer id, real x, real y, real dx, real dy returns nothing
    local unit u = CreateUnit(Player(0), id, x, y, 0.0)
    set route_units[route_count] = u
    set route_lx[route_count] = GetUnitX(u)
    set route_ly[route_count] = GetUnitY(u)
    set route_dx[route_count] = dx
    set route_dy[route_count] = dy
    call GroupAddUnit(route_group, u)
    call Route_Log("P f" + I2S(route_count) + " " + Route_XY(route_lx[route_count], route_ly[route_count]))
    set route_count = route_count + 1
    set u = null
endfunction

// One unit of Player 0 added to the scene, to 2000 east on its line.
function Route_Unit takes integer id, real x, real y returns nothing
    call Route_Walker(id, x, y, 2000.0, y)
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
    call PreloadGenEnd("move-yield-part.txt")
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

// Scene k sets up at step 30k + 1, orders a second later and ends at 30k + 17.
function Route_Setup takes integer k returns nothing
    set route_scene = "w" + I2S(k + 1)
    set route_count = 0
    set route_group = CreateGroup()
    call Route_Log("S start")
    if k == 0 then
        call Route_Walker('hpea', -1400.0, 0.0, 2000.0, 0.0)
        call Route_Walker('hfoo', -1500.0, 0.0, 2000.0, 0.0)
    elseif k == 1 then
        call Route_Unit('hpea', -1400.0, 0.0)
        call Route_Unit('hfoo', -1500.0, 40.0)
    elseif k == 2 then
        call Route_Unit('hpea', -1400.0, 0.0)
        call Route_Unit('hfoo', -1500.0, 60.0)
    elseif k == 3 then
        call Route_Unit('hpea', -1400.0, 0.0)
        call Route_Unit('hfoo', -1500.0, 90.0)
    elseif k == 4 then
        call Route_Unit('hpea', -1400.0, 0.0)
        call Route_Unit('hfoo', -1500.0, 130.0)
    elseif k == 5 then
        call Route_Walker('hfoo', -1400.0, 0.0, 2000.0, 0.0)
        call Route_Walker('hkni', -1500.0, 0.0, 2000.0, 0.0)
    elseif k == 6 then
        call Route_Walker('hfoo', -1500.0, 0.0, 2000.0, 0.0)
        call Route_Walker('hpea', -1400.0, 0.0, 2000.0, 0.0)
    elseif k == 7 then
        call Route_Walker('hfoo', -300.0, -600.0, -300.0, 1400.0)
        call Route_Walker('hfoo', -900.0, 0.0, 1100.0, 0.0)
    elseif k == 8 then
        call Route_Walker('hpea', -1000.0, 0.0, 99999.0, 0.0)
        call Route_Walker('hfoo', -1500.0, 0.0, 2000.0, 0.0)
    elseif k == 9 then
        call Route_Walker('hfoo', -1400.0, 0.0, 2000.0, 0.0)
        call Route_Walker('hfoo', -1500.0, 0.0, 2000.0, 0.0)
    endif
endfunction

function Route_Orders takes integer k returns nothing
    local integer i = 0
    loop
        exitwhen i >= route_count
        if route_dx[i] < 99000.0 then
            call IssuePointOrder(route_units[i], "move", route_dx[i], route_dy[i])
            call Route_Log("O f" + I2S(i) + " " + Route_XY(route_dx[i], route_dy[i]))
        endif
        set i = i + 1
    endloop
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
    elseif k > 9 then
        set route_scene = "done"
        call Route_Log("S end")
        call PreloadGenEnd("move-yield-" + route_map + ".txt")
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

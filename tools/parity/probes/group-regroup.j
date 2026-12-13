//===========================================================================
// PROBE (issue #718): how far behind a member must fall before 1.29.2's GroupPointOrder group waits for it, and when
// the wait starts, on the flat map unreachable.j uses (result group-regroup-flat.txt). Footmen 72 apart across the
// travel at x -1500 and a straggler f<last> behind them on y 0, ordered by one GroupPointOrder to (3000, 0):
//   q1..q6  4 in front, the straggler 700, 800, 900, 1000, 1500, 1800 behind
//   q7  1 in front, 1200 behind          q8  8 in front (two rows, 72 apart), 1200 behind the first
//   q9  4 in front, 1200 behind, ordered to (500, 0) instead
// Lines as group-order.j's. 1.29.2 (docs/games/warcraft-3/formation-movement.md#waiting-for-a-straggler): the front
// walks 3.5 s, then stands until the straggler's lag behind its slot is about 490, in q1..q4 and q7..q9; in q5 and q6
// it never waits.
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
    call PreloadGenEnd("group-regroup-part.txt")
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

// Scene k sets up at step 40k + 1, orders a second later and ends at 40k + 38.
function Route_Setup takes integer k returns nothing
    local integer i = 0
    local integer n = 4
    local real d = 1200.0
    set route_scene = "q" + I2S(k + 1)
    set route_count = 0
    set route_group = CreateGroup()
    call Route_Log("S start")
    if k == 0 then
        set d = 700.0
    elseif k == 1 then
        set d = 800.0
    elseif k == 2 then
        set d = 900.0
    elseif k == 3 then
        set d = 1000.0
    elseif k == 4 then
        set d = 1500.0
    elseif k == 5 then
        set d = 1800.0
    elseif k == 6 then
        set n = 1
    elseif k == 7 then
        set n = 8
    endif
    loop
        exitwhen i >= n
        if n == 1 then
            call Route_Walker('hfoo', -1500.0, 0.0, 3000.0, 0.0)
        else
            call Route_Walker('hfoo', -1500.0 - 72.0 * (i / 4), (ModuloInteger(i, 4) - 1.5) * 72.0, 3000.0, 0.0)
        endif
        set i = i + 1
    endloop
    call Route_Walker('hfoo', -1500.0 - d, 0.0, 3000.0, 0.0)
endfunction

function Route_Orders takes integer k returns nothing
    local integer i = 0
    local real x = 3000.0
    if k == 8 then
        set x = 500.0
    endif
    call GroupPointOrder(route_group, "move", x, 0.0)
    loop
        exitwhen i >= route_count
        call Route_Log("O f" + I2S(i) + " " + Route_XY(x, 0.0))
        set i = i + 1
    endloop
endfunction

function Route_Issued takes nothing returns nothing
    call Route_Log("I " + Route_XY(GetUnitX(GetTriggerUnit()), GetUnitY(GetTriggerUnit())) + " " + I2S(GetIssuedOrderId()) + " " + Route_XY(GetOrderPointX(), GetOrderPointY()))
endfunction

function Route_Step takes nothing returns nothing
    local integer s = route_step
    local integer k = (s - 1) / 40
    set route_step = route_step + 1
    if s < 1 then
        return
    elseif k > 8 then
        set route_scene = "done"
        call Route_Log("S end")
        call PreloadGenEnd("group-regroup-" + route_map + ".txt")
        call PauseTimer(GetExpiredTimer())
    elseif ModuloInteger(s - 1, 40) == 0 then
        call Route_Setup(k)
    elseif ModuloInteger(s - 1, 40) == 1 then
        call Route_Orders(k)
    elseif ModuloInteger(s - 1, 40) == 37 then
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

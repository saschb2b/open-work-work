//===========================================================================
// PROBE (issue #752): how 1.29.2's flying units push each other apart (UnitBalance repulse, repulseParam,
// repulseGroup), on the flat map unreachable.j uses (docs/games/warcraft-3/flyer-repulse.md has the commands; result
// repulse-flat.txt). A group of Gryphon Riders arrives in the group grid, 96 apart, and drifts to 149 apart within a
// second; Frost Wyrms (repulseParam 1) drift to 205. Each
// scene makes two or three units 40 apart along y around (0, 0), without orders unless named:
//   r1  2 Gryphon Riders       r2  2 Frost Wyrms          r3  a Gryphon Rider and a Frost Wyrm
//   r4  a Gryphon Rider and a Neutral Passive one        r5  a Gryphon Rider over a Footman
//   r6  3 Gryphon Riders       r7  a Gryphon Rider and a Wyvern
//   r8  2 Gryphon Riders on hold position               r9  a Gryphon Rider flying past an idle one, 40 to its side
//   r10 2 Gryphon Riders 300 apart, ordered to one point between them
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
    call PreloadGenEnd("repulse-part.txt")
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

// Scene k sets up at step 16k + 1, orders a second later and ends at 16k + 15.
function Route_Pair takes string name, integer a, integer b, player pb returns nothing
    set route_scene = name
    set route_count = 0
    set route_group = CreateGroup()
    call Route_Log("S start")
    call Route_Unit(a, 0.0, -20.0)
    set route_units[route_count] = CreateUnit(pb, b, 0.0, 20.0, 0.0)
    set route_lx[route_count] = GetUnitX(route_units[route_count])
    set route_ly[route_count] = GetUnitY(route_units[route_count])
    call Route_Log("P f" + I2S(route_count) + " " + Route_XY(route_lx[route_count], route_ly[route_count]))
    set route_count = route_count + 1
endfunction

function Route_Setup takes integer k returns nothing
    if k == 0 then
        call Route_Pair("r1", 'hgry', 'hgry', Player(0))
    elseif k == 1 then
        call Route_Pair("r2", 'ufro', 'ufro', Player(0))
    elseif k == 2 then
        call Route_Pair("r3", 'hgry', 'ufro', Player(0))
    elseif k == 3 then
        call Route_Pair("r4", 'hgry', 'hgry', Player(PLAYER_NEUTRAL_PASSIVE))
    elseif k == 4 then
        call Route_Pair("r5", 'hgry', 'hfoo', Player(0))
    elseif k == 5 then
        call Route_Pair("r6", 'hgry', 'hgry', Player(0))
        call Route_Unit('hgry', 0.0, 60.0)
    elseif k == 6 then
        call Route_Pair("r7", 'hgry', 'owyv', Player(0))
    elseif k == 7 then
        call Route_Pair("r8", 'hgry', 'hgry', Player(0))
        call IssueImmediateOrder(route_units[0], "holdposition")
        call IssueImmediateOrder(route_units[1], "holdposition")
    elseif k == 8 then
        set route_scene = "r9"
        set route_count = 0
        set route_group = CreateGroup()
        call Route_Log("S start")
        call Route_Unit('hgry', 0.0, 0.0)
        call Route_Unit('hgry', -1500.0, 40.0)
    elseif k == 9 then
        set route_scene = "r10"
        set route_count = 0
        set route_group = CreateGroup()
        call Route_Log("S start")
        call Route_Unit('hgry', -150.0, 0.0)
        call Route_Unit('hgry', 150.0, 0.0)
    endif
endfunction

function Route_Orders takes integer k returns nothing
    if k == 8 then
        call IssuePointOrder(route_units[1], "move", 1500.0, 40.0)
        call Route_Log("O f1 " + Route_XY(1500.0, 40.0))
    elseif k == 9 then
        call IssuePointOrder(route_units[0], "move", 0.0, 0.0)
        call IssuePointOrder(route_units[1], "move", 0.0, 0.0)
        call Route_Log("O f0 " + Route_XY(0.0, 0.0))
    endif
endfunction

function Route_Issued takes nothing returns nothing
    call Route_Log("I " + Route_XY(GetUnitX(GetTriggerUnit()), GetUnitY(GetTriggerUnit())) + " " + I2S(GetIssuedOrderId()) + " " + Route_XY(GetOrderPointX(), GetOrderPointY()))
endfunction

function Route_Step takes nothing returns nothing
    local integer s = route_step
    local integer k = (s - 1) / 16
    set route_step = route_step + 1
    if s < 1 then
        return
    elseif k > 9 then
        set route_scene = "done"
        call Route_Log("S end")
        call PreloadGenEnd("repulse-" + route_map + ".txt")
        call PauseTimer(GetExpiredTimer())
    elseif ModuloInteger(s - 1, 16) == 0 then
        call Route_Setup(k)
    elseif ModuloInteger(s - 1, 16) == 1 then
        call Route_Orders(k)
    elseif ModuloInteger(s - 1, 16) == 14 then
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

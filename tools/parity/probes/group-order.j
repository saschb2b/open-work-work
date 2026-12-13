//===========================================================================
// PROBE (issue #682): how 1.29.2 spreads a group given one GroupPointOrder "move", the same script in 1.29.2 and in
// Open Work Work, on the flat map unreachable.j uses (docs/games/warcraft-3/group-order-spread.md has the commands).
// Each scene makes units of Player 0 in a block, rows along x (the direction of travel) and columns along y, and orders
// them east with one GroupPointOrder (g7: one IssuePointOrder each). A trigger logs every issued point order.
//   g1  12 Footmen, 4 x 3, 72 apart       g2  the same 48 apart          g3  the same 144 apart
//   g4  4 Footmen, 2 x 2                   g5  24 Footmen, 6 x 4          g6  12 Footmen in one column across
//   g7  12 Footmen, each ordered alone     g8  12 Footmen to a point 600 away                g9  12 in one row along
//   h1  4 Peasants   h2  4 Knights   h3  4 Tauren   h4  4 Gryphon Riders   h5  4 Abominations
//   h6  2 Footmen    h7  3   h8  6   h9  9   h10 2 Footmen and 2 Knights   h11 8 Footmen   h12 1 Footman
// Lines: "PROBE t=<s> <scene> P|O|E|I ...", written at the end to group-<map>.txt (group-part.txt after each scene);
// route_probe.py compare reads them.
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
// endglobals
//===========================================================================
function Route_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(route_clock), 1, 2) + " " + route_scene + " " + s)
endfunction

function Route_XY takes real x, real y returns string
    return R2SW(x, 1, 1) + " " + R2SW(y, 1, 1)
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
    call PreloadGenEnd("group-part.txt")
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

// Scene k sets up at step 18k + 1, orders a second later and ends at 18k + 17.
function Route_Setup takes integer k returns nothing
    if k == 0 then
        call Route_Block("g1", 'hfoo', 'hfoo', 4, 3, 72.0, -1500.0, 0.0)
    elseif k == 1 then
        call Route_Block("g2", 'hfoo', 'hfoo', 4, 3, 48.0, -1500.0, 0.0)
    elseif k == 2 then
        call Route_Block("g3", 'hfoo', 'hfoo', 4, 3, 144.0, -1500.0, 0.0)
    elseif k == 3 then
        call Route_Block("g4", 'hfoo', 'hfoo', 2, 2, 72.0, -1500.0, 0.0)
    elseif k == 4 then
        call Route_Block("g5", 'hfoo', 'hfoo', 6, 4, 72.0, -1500.0, 0.0)
    elseif k == 5 then
        call Route_Block("g6", 'hfoo', 'hfoo', 1, 12, 72.0, -1500.0, 0.0)
    elseif k == 6 then
        call Route_Block("g7", 'hfoo', 'hfoo', 4, 3, 72.0, -1500.0, 0.0)
    elseif k == 7 then
        call Route_Block("g8", 'hfoo', 'hfoo', 4, 3, 72.0, -1500.0, 0.0)
    elseif k == 8 then
        call Route_Block("g9", 'hfoo', 'hfoo', 12, 1, 72.0, -1500.0, 0.0)
    elseif k == 9 then
        call Route_Block("h1", 'hpea', 'hpea', 2, 2, 72.0, -1500.0, 0.0)
    elseif k == 10 then
        call Route_Block("h2", 'hkni', 'hkni', 2, 2, 96.0, -1500.0, 0.0)
    elseif k == 11 then
        call Route_Block("h3", 'otau', 'otau', 2, 2, 96.0, -1500.0, 0.0)
    elseif k == 12 then
        call Route_Block("h4", 'hgry', 'hgry', 2, 2, 96.0, -1500.0, 0.0)
    elseif k == 13 then
        call Route_Block("h5", 'uabo', 'uabo', 2, 2, 96.0, -1500.0, 0.0)
    elseif k == 14 then
        call Route_Block("h6", 'hfoo', 'hfoo', 2, 1, 72.0, -1500.0, 0.0)
    elseif k == 15 then
        call Route_Block("h7", 'hfoo', 'hfoo', 3, 1, 72.0, -1500.0, 0.0)
    elseif k == 16 then
        call Route_Block("h8", 'hfoo', 'hfoo', 3, 2, 72.0, -1500.0, 0.0)
    elseif k == 17 then
        call Route_Block("h9", 'hfoo', 'hfoo', 3, 3, 72.0, -1500.0, 0.0)
    elseif k == 18 then
        call Route_Block("h10", 'hfoo', 'hkni', 2, 2, 96.0, -1500.0, 0.0)
    elseif k == 19 then
        call Route_Block("h11", 'hfoo', 'hfoo', 4, 2, 72.0, -1500.0, 0.0)
    elseif k == 20 then
        call Route_Block("h12", 'hfoo', 'hfoo', 1, 1, 72.0, -1500.0, 0.0)
    endif
endfunction

function Route_Orders takes integer k returns nothing
    if k == 6 then
        call Route_Order(1000.0, 0.0, true)
    elseif k == 7 then
        call Route_Order(-900.0, 0.0, false)
    else
        call Route_Order(1000.0, 0.0, false)
    endif
endfunction

function Route_Issued takes nothing returns nothing
    call Route_Log("I " + Route_XY(GetUnitX(GetTriggerUnit()), GetUnitY(GetTriggerUnit())) + " " + I2S(GetIssuedOrderId()) + " " + Route_XY(GetOrderPointX(), GetOrderPointY()))
endfunction

function Route_Step takes nothing returns nothing
    local integer s = route_step
    local integer k = (s - 1) / 18
    set route_step = route_step + 1
    if s < 1 then
        return
    elseif k > 20 then
        set route_scene = "done"
        call Route_Log("S end")
        call PreloadGenEnd("group-" + route_map + ".txt")
        call PauseTimer(GetExpiredTimer())
    elseif ModuloInteger(s - 1, 18) == 0 then
        call Route_Setup(k)
    elseif ModuloInteger(s - 1, 18) == 1 then
        call Route_Orders(k)
    elseif ModuloInteger(s - 1, 18) == 16 then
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

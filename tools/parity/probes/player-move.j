//===========================================================================
// PROBE (issue #753): how 1.29.2 spreads a player's selection given one right-click on the ground, on the flat map
// unreachable.j uses (docs/games/warcraft-3/group-order-spread.md has the commands). Run it fullscreen with
// `tools/oww.py retail MAP --fullscreen --size 800x600 --clicks player-click.txt --result player-flat.txt`.
// Each scene makes units of Player 0 in a block around (-1500, 0), rows along x and columns along y as group-order.j's,
// selects them, puts the camera on (1000, 0) and asks the run for a right-click at the screen point (400, 250); a
// trigger logs every issued point order with its point, so the click's world point is read, not assumed.
//   p1  4 Footmen, 2 x 2    p2  8 Footmen, 4 x 2    p3  12 Footmen, 4 x 3    p4  12 Footmen in one column across
//   p5  2 Footmen and 2 Knights    p6  4 Footmen and 4 Riflemen    p7  1 Footman    p8  4 Gryphon Riders
// Lines: "PROBE t=<s> <scene> P|O|E|I ...", as group-order.j's; the click requests "CLICK <n> 3 400 250" go to
// player-click.txt, the trace after the last scene to player-<map>.txt.
//
// globals
//         timer route_clock = null
//         string route_map = ""
//         string route_scene = "-"
//         integer route_step = 0
//         integer route_count = 0
//         integer route_clicks = 0
//         unit array route_units
//         real array route_lx
//         real array route_ly
//         trigger route_trig = null
// endglobals
//===========================================================================
function Route_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(route_clock), 1, 2) + " " + route_scene + " " + s)
endfunction

function Route_XY takes real x, real y returns string
    return R2SW(x, 1, 1) + " " + R2SW(y, 1, 1)
endfunction

// rows x cols units of type id, id2 in every second place, gap apart, centred on (x, y), selected for Player 0.
function Route_Block takes string name, integer id, integer id2, integer rows, integer cols, real gap, real x, real y returns nothing
    local integer r = 0
    local integer c
    local unit u
    set route_scene = name
    set route_count = 0
    call ClearSelection()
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
            call SelectUnit(u, true)
            call Route_Log("P f" + I2S(route_count) + " " + Route_XY(route_lx[route_count], route_ly[route_count]))
            set route_count = route_count + 1
            set c = c + 1
        endloop
        set r = r + 1
    endloop
    set u = null
endfunction

// The camera on the click's point, then one right-click request for the run.
function Route_Click takes nothing returns nothing
    call SetCameraPosition(1000.0, 0.0)
    set route_clicks = route_clicks + 1
    call Route_Log("CLICK " + I2S(route_clicks) + " 3 400 250")
    call PreloadGenEnd("player-click.txt")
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
    call PreloadGenEnd("player-part.txt")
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

// Scene k sets up at step 20k + 1, asks for the click a second later and ends at 20k + 19.
function Route_Setup takes integer k returns nothing
    if k == 0 then
        call Route_Block("p1", 'hfoo', 'hfoo', 2, 2, 72.0, -1500.0, 0.0)
    elseif k == 1 then
        call Route_Block("p2", 'hfoo', 'hfoo', 4, 2, 72.0, -1500.0, 0.0)
    elseif k == 2 then
        call Route_Block("p3", 'hfoo', 'hfoo', 4, 3, 72.0, -1500.0, 0.0)
    elseif k == 3 then
        call Route_Block("p4", 'hfoo', 'hfoo', 1, 12, 72.0, -1500.0, 0.0)
    elseif k == 4 then
        call Route_Block("p5", 'hfoo', 'hkni', 2, 2, 96.0, -1500.0, 0.0)
    elseif k == 5 then
        call Route_Block("p6", 'hfoo', 'hrif', 4, 2, 72.0, -1500.0, 0.0)
    elseif k == 6 then
        call Route_Block("p7", 'hfoo', 'hfoo', 1, 1, 72.0, -1500.0, 0.0)
    elseif k == 7 then
        call Route_Block("p8", 'hgry', 'hgry', 2, 2, 96.0, -1500.0, 0.0)
    endif
endfunction

function Route_Issued takes nothing returns nothing
    call Route_Log("I " + Route_XY(GetUnitX(GetTriggerUnit()), GetUnitY(GetTriggerUnit())) + " " + I2S(GetIssuedOrderId()) + " " + Route_XY(GetOrderPointX(), GetOrderPointY()))
endfunction

function Route_Step takes nothing returns nothing
    local integer s = route_step
    local integer k = (s - 1) / 20
    set route_step = route_step + 1
    if s < 1 then
        return
    elseif k > 7 then
        set route_scene = "done"
        call Route_Log("S end")
        call PreloadGenEnd("player-" + route_map + ".txt")
        call PauseTimer(GetExpiredTimer())
    elseif ModuloInteger(s - 1, 20) == 0 then
        call Route_Setup(k)
    elseif ModuloInteger(s - 1, 20) == 1 then
        call Route_Click()
    elseif ModuloInteger(s - 1, 20) == 18 then
        call Route_End()
    endif
endfunction

function Route_Start takes string map returns nothing
    set route_map = map
    set route_clock = CreateTimer()
    call TimerStart(route_clock, 100000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call Route_Log("S map " + map)
    set route_trig = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(route_trig, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(route_trig, function Route_Issued)
    call TimerStart(CreateTimer(), 0.1, true, function Route_Tick)
    call TimerStart(CreateTimer(), 1.0, true, function Route_Step)
endfunction

//===========================================================================
// PROBE (issue #792): whether 1.29.2 keeps formation on a player's attack-move, on the flat map unreachable.j uses.
// Each scene makes 3 Footmen, 3 Riflemen and a Knight of Player 0 around (-1500, 0), the Knight in the back row,
// selects them, puts the camera on (1000, 0) and asks the run's driver for input: a right-click at (400, 250), or the
// A key then a left click there (attack-move), or Alt-F (the formation toggle) first. Formation keeps the Knight at
// the group's 270 a second; without it the Knight runs at 350.
//   m1  formation on, right-click move          m2  formation on, attack-move
//   m3  Alt-F (off), right-click move           m4  formation off, attack-move
//   m5  Alt-F (on again), attack-move
// Lines: "PROBE t=<s> <scene> P|O|E|I ...", as group-order.j's; the requests "CLICK <n> <button> 400 250" and
// "KEY <n> a|alt+f" go to fm-ask.txt, the trace after the last scene to fm-<map>.txt. Run it fullscreen
// (`tools/oww.py retail MAP --fullscreen --size 800x600 --result fm-flat.txt --driver CMD`) with a driver that sends
// each numbered request once, in order, through XTest on the run's display. The results are in
// docs/games/warcraft-3/formation-movement.md.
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

// One request for the run's driver: "CLICK <button> <x> <y>" or "KEY <spec>", numbered.
function Route_Ask takes string kind, string what returns nothing
    set route_clicks = route_clicks + 1
    call Route_Log(kind + " " + I2S(route_clicks) + " " + what)
    call PreloadGenEnd("fm-ask.txt")
endfunction

// The camera on the click's point, then the scene's order: a right-click, or A and a left click.
function Route_Click takes boolean attack returns nothing
    call SetCameraPosition(1000.0, 0.0)
    if attack then
        call Route_Ask("KEY", "a")
        call Route_Ask("CLICK", "1 400 250")
    else
        call Route_Ask("CLICK", "3 400 250")
    endif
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
    call PreloadGenEnd("fm-part.txt")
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

// Scene k sets up at step 14k + 1, asks for the order a second later and ends at 14k + 13.
// The scene's group: Footmen in the front row, Riflemen behind them, the Knight at the back, all selected.
function Route_Unit takes integer id, real x, real y returns nothing
    local unit u = CreateUnit(Player(0), id, x, y, 0.0)
    set route_units[route_count] = u
    set route_lx[route_count] = GetUnitX(u)
    set route_ly[route_count] = GetUnitY(u)
    call SelectUnit(u, true)
    call Route_Log("P f" + I2S(route_count) + " " + Route_XY(route_lx[route_count], route_ly[route_count]))
    set route_count = route_count + 1
    set u = null
endfunction

function Route_Setup takes integer k returns nothing
    set route_scene = "m" + I2S(k + 1)
    set route_count = 0
    call ClearSelection()
    call Route_Log("S start")
    if k == 2 or k == 4 then
        call Route_Ask("KEY", "alt+f")
    endif
    call Route_Unit('hfoo', -1500.0, -72.0)
    call Route_Unit('hfoo', -1500.0, 0.0)
    call Route_Unit('hfoo', -1500.0, 72.0)
    call Route_Unit('hrif', -1572.0, -72.0)
    call Route_Unit('hrif', -1572.0, 0.0)
    call Route_Unit('hrif', -1572.0, 72.0)
    call Route_Unit('hkni', -1660.0, 0.0)
endfunction

function Route_Issued takes nothing returns nothing
    call Route_Log("I " + Route_XY(GetUnitX(GetTriggerUnit()), GetUnitY(GetTriggerUnit())) + " " + I2S(GetIssuedOrderId()) + " " + Route_XY(GetOrderPointX(), GetOrderPointY()))
endfunction

function Route_Step takes nothing returns nothing
    local integer s = route_step
    local integer k = (s - 1) / 14
    set route_step = route_step + 1
    if s < 1 then
        return
    elseif k > 4 then
        set route_scene = "done"
        call Route_Log("S end")
        call PreloadGenEnd("fm-" + route_map + ".txt")
        call PauseTimer(GetExpiredTimer())
    elseif ModuloInteger(s - 1, 14) == 0 then
        call Route_Setup(k)
    elseif ModuloInteger(s - 1, 14) == 1 then
        call Route_Click(k == 1 or k == 3 or k == 4)
    elseif ModuloInteger(s - 1, 14) == 12 then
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

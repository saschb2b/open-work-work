//===========================================================================
// PROBE (issues #855 and #856): how many columns 1.29.2 stands a group of two formation ranks in, and how wide, when
// the ranks' sizes or collisions differ, on the flat map unreachable.j uses. Each scene makes its units of Player 0 in
// rows of four across the travel from x -1500 back, 72 apart, the first kind first, selects them, puts the camera on
// (1000, 0) and asks for a right-click at (400, 250), about 2500 ahead. Formation stays on. UnitData formation and
// UnitBalance collision: Footman 0 and 31, Rifleman 2 and 32, Tauren 0 and 48, Headhunter 2 and 32, Grunt 0 and 32,
// Shaman 2 and 16, Peasant 4 and 16, Abomination 0 and 48.
// #855, Footmen and Riflemen:
//   c1 3+3   c2 5+5   c3 6+6   c4 7+7   c5 5+4   c6 4+5   c7 5+3   c8 3+5   c9 6+4   c10 4+6   c11 5+6   c12 6+5
//   c13 10 Footmen   c14 3+4
// #856, collisions:
//   d1 4 Tauren, 4 Headhunters   d2 2, 2   d3 1, 3   d4 3, 3   d5 4 Tauren   d6 4 Grunts, 4 Shamans
//   d7 4 Headhunters, 4 Peasants   d8 4 Tauren, 4 Grunts   d9 4 Headhunters, 4 Shamans   d10 4 Grunts
//   d11 2 Tauren, 6 Headhunters   d12 6 Tauren, 2 Headhunters   d13 4 Footmen, 4 Abominations   d14 4 Shamans
// Lines: "PROBE t=<s> <scene> P|O|E|I ...", as group-order.j's; the requests "CLICK <n> <button> 400 250" go to
// fm-ask.txt, the trace after the last scene to fm-<map>.txt. Run it fullscreen: `tools/oww.py retail MAP
// --fullscreen --size 800x600 --result fm-flat.txt --clicks fm-ask.txt`. The results are in
// docs/games/warcraft-3/formation-ranks.md.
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

// Scene k sets up at step 20k + 1, asks for the click a second later and ends at 20k + 19.
// One unit of the scene's group, selected and logged with its start point.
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

// The scene's next unit of type id, in rows of four across the travel from x -1500 back, 72 apart.
function Route_Next takes integer id returns nothing
    call Route_Unit(id, -1500.0 - 72.0 * (route_count / 4), -108.0 + 72.0 * ModuloInteger(route_count, 4))
endfunction

// f Footmen, then r Riflemen, then p Peasants, all selected.
// n1 units of type a, then n2 of type b, all selected.
function Route_Two takes integer a, integer n1, integer b, integer n2 returns nothing
    loop
        exitwhen n1 <= 0
        call Route_Next(a)
        set n1 = n1 - 1
    endloop
    loop
        exitwhen n2 <= 0
        call Route_Next(b)
        set n2 = n2 - 1
    endloop
endfunction

function Route_Mix takes integer f, integer r, integer p returns nothing
    loop
        exitwhen f <= 0
        call Route_Next('hfoo')
        set f = f - 1
    endloop
    loop
        exitwhen r <= 0
        call Route_Next('hrif')
        set r = r - 1
    endloop
    loop
        exitwhen p <= 0
        call Route_Next('hpea')
        set p = p - 1
    endloop
endfunction

// Scene k's kinds and counts: the first kind's units first.
function Route_Kinds takes integer k returns nothing
    if k == 0 then
        call Route_Two('hfoo', 3, 'hrif', 3)
    elseif k == 1 then
        call Route_Two('hfoo', 5, 'hrif', 5)
    elseif k == 2 then
        call Route_Two('hfoo', 6, 'hrif', 6)
    elseif k == 3 then
        call Route_Two('hfoo', 7, 'hrif', 7)
    elseif k == 4 then
        call Route_Two('hfoo', 5, 'hrif', 4)
    elseif k == 5 then
        call Route_Two('hfoo', 4, 'hrif', 5)
    elseif k == 6 then
        call Route_Two('hfoo', 5, 'hrif', 3)
    elseif k == 7 then
        call Route_Two('hfoo', 3, 'hrif', 5)
    elseif k == 8 then
        call Route_Two('hfoo', 6, 'hrif', 4)
    elseif k == 9 then
        call Route_Two('hfoo', 4, 'hrif', 6)
    elseif k == 10 then
        call Route_Two('hfoo', 5, 'hrif', 6)
    elseif k == 11 then
        call Route_Two('hfoo', 6, 'hrif', 5)
    elseif k == 12 then
        call Route_Two('hfoo', 10, 'hrif', 0)
    elseif k == 13 then
        call Route_Two('hfoo', 3, 'hrif', 4)
    elseif k == 14 then
        call Route_Two('otau', 4, 'ohun', 4)
    elseif k == 15 then
        call Route_Two('otau', 2, 'ohun', 2)
    elseif k == 16 then
        call Route_Two('otau', 1, 'ohun', 3)
    elseif k == 17 then
        call Route_Two('otau', 3, 'ohun', 3)
    elseif k == 18 then
        call Route_Two('otau', 4, 'ohun', 0)
    elseif k == 19 then
        call Route_Two('ogru', 4, 'oshm', 4)
    elseif k == 20 then
        call Route_Two('ohun', 4, 'hpea', 4)
    elseif k == 21 then
        call Route_Two('otau', 4, 'ogru', 4)
    elseif k == 22 then
        call Route_Two('ohun', 4, 'oshm', 4)
    elseif k == 23 then
        call Route_Two('ogru', 4, 'ohun', 0)
    elseif k == 24 then
        call Route_Two('otau', 2, 'ohun', 6)
    elseif k == 25 then
        call Route_Two('otau', 6, 'ohun', 2)
    elseif k == 26 then
        call Route_Two('hfoo', 4, 'uabo', 4)
    else
        call Route_Two('oshm', 4, 'ohun', 0)
    endif
endfunction

function Route_Setup takes integer k returns nothing
    if k < 14 then
        set route_scene = "c" + I2S(k + 1)
    else
        set route_scene = "d" + I2S(k - 13)
    endif
    set route_count = 0
    call ClearSelection()
    call Route_Log("S start")
    call Route_Kinds(k)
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
    elseif k > 27 then
        set route_scene = "done"
        call Route_Log("S end")
        call PreloadGenEnd("fm-" + route_map + ".txt")
        call PauseTimer(GetExpiredTimer())
    elseif ModuloInteger(s - 1, 20) == 0 then
        call Route_Setup(k)
    elseif ModuloInteger(s - 1, 20) == 1 then
        call Route_Click(false)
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

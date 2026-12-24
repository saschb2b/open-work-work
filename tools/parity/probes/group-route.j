// Group route: how soon everybody of a group sets out when its goal is far off and not in sight. Computers' armies stood
// for seconds after each order on Lost Temple, one soldier after the other setting out (#3397). Footmen at each of its four
// start locations, four abreast and 80 apart, get one order to the next start location, all of them 1 s in:
//   0  12, AImove (a computer's captain gives it)    1  12, move    2  12, attack    3  24, AImove, twelve to an order
// Lines: "PROBE <group> <n> <t>" for the n-th that has walked 30, at t seconds, and after 20 s
// "PROBE <group> of <n> <d>", with how far the last one has come by then.
// `python3 tools/oww.py parity group-route --stock "Maps/FrozenThrone/(4)LostTemple.w3x" --record`.
// See docs/games/warcraft-3/formation-movement.md.
// globals
// unit array route_men
// integer array route_of
// integer array route_off
// boolean array route_out
// real array route_x
// real array route_y
// real array route_way
// integer route_count = 0
// integer route_tick = 0
// endglobals

function Route_Order takes integer it, group g, integer order returns nothing
    call GroupPointOrderById(g, order, GetStartLocationX((it + 1) - (it + 1) / 4 * 4), GetStartLocationY((it + 1) - (it + 1) / 4 * 4))
    call GroupClear(g)
endfunction

function Route_Group takes integer it, integer men, integer order returns nothing
    local integer i = 0
    local group g = CreateGroup()
    set route_way[it] = 100000.0
    loop
        exitwhen i == men
        set route_men[route_count] = CreateUnit(Player(0), 'hfoo', GetStartLocationX(it) - 120.0 + 80.0 * (i - i / 4 * 4), GetStartLocationY(it) - 160.0 + 80.0 * (i / 4), 0.0)
        set route_of[route_count] = it
        set route_x[route_count] = GetUnitX(route_men[route_count])
        set route_y[route_count] = GetUnitY(route_men[route_count])
        call GroupAddUnit(g, route_men[route_count])
        set route_count = route_count + 1
        set i = i + 1
        if i / 12 * 12 == i then
            call Route_Order(it, g, order)
        endif
    endloop
    call DestroyGroup(g)
    set g = null
endfunction

function Route_Look takes nothing returns nothing
    local integer i = 0
    local integer it
    local real way
    set route_tick = route_tick + 1
    loop
        exitwhen i == route_count
        set it = route_of[i]
        set way = SquareRoot((GetUnitX(route_men[i]) - route_x[i]) * (GetUnitX(route_men[i]) - route_x[i]) + (GetUnitY(route_men[i]) - route_y[i]) * (GetUnitY(route_men[i]) - route_y[i]))
        if way > 30.0 and not route_out[i] then
            set route_out[i] = true
            set route_off[it] = route_off[it] + 1
            call Preload("PROBE " + I2S(it) + " " + I2S(route_off[it]) + " " + I2S(route_tick / 10) + "." + I2S(route_tick - route_tick / 10 * 10))
        endif
        if route_tick == 200 and way < route_way[it] then
            set route_way[it] = way
        endif
        set i = i + 1
    endloop
    if route_tick == 200 then
        set i = 0
        loop
            exitwhen i == 4
            call Preload("PROBE " + I2S(i) + " of " + I2S(route_off[i]) + " " + I2S(R2I(route_way[i])))
            set i = i + 1
        endloop
        call Preload("PROBE done S end")
        call PreloadGenEnd("group-route.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Route_Go takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call Route_Group(0, 12, 851988)
    call Route_Group(1, 12, 851986)
    call Route_Group(2, 12, 851983)
    call Route_Group(3, 24, 851988)
    call TimerStart(CreateTimer(), 0.1, true, function Route_Look)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 1.0, false, function Route_Go)
endfunction

//===========================================================================
// PROBE (issue #594): routes, group spread and tight corners, the same script in 1.29.2 and in Open Work Work.
// tools/parity/route_probe.py splices it into a stock melee map's war3map.j: these globals into the map's globals,
// these functions before main, main's InitCustomTriggers and RunInitializationTriggers dropped (no melee start units,
// no AI, no victory check) and Route_Start("<map>") called at its end. Every unit of the map that is not a building
// is removed first (creeps, critters); gold mines, shops and the fountain stay as obstacles.
//
// Scenes, one after another on the map's own clock, units of Player 0, each unit's X/Y logged every 0.1 s it moved:
//   lt (4)LostTemple.w3m
//     s1  a Footman from each start location to the centre (0, 0), where the Fountain of Health stands
//     s2  12 Footmen in a 3x4 block down the start-0 ramp to (900, -3500), then back up to (1000, -5600)
//     s5  two blocks of 8 Footmen crossing head-on, (-3700, -2880) <-> (-1300, -2880)
//     s3  a row of 20 Farms along y -2880 with a 64-wide gap at x -2400: a Footman, then a Knight, ordered
//         straight through the gap; then each round the row's east end, a tight corner
//     s4  four Peasants: across a tree line, into a walled-off pit, into deep water, into a forest
//     s6  where CreateUnit puts a Farm, a Ziggurat and a Lumber Mill asked for off the 64 grid
//   echo (2)EchoIsles.w3x (no ramps on this map)
//     s2  12 Footmen in a 3x4 block out of the start-0 base to the south island (-3712, -2240)
//     s7  the same, each Footman ordered on its own (IssuePointOrder) to the same point
// Lines: "PROBE t=<s> <scene> <what> ...": P (position), O (order), E (scene end), B (building placed).
// Every line also goes to Preload at once and the file is written at each scene's end (routes-<map>.txt), so a cut
// run keeps what it measured. tools/parity/route_probe.py compare reads two such files.
//
// globals
//         timer route_clock = null
//         string route_map = ""
//         string route_scene = "-"
//         integer route_step = 0
//         unit array route_unit
//         string array route_name
//         real array route_lx
//         real array route_ly
//         integer route_n = 0
//         group route_group = CreateGroup()
//         group route_farms = CreateGroup()
// endglobals
//===========================================================================
function Route_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(route_clock), 1, 2) + " " + route_scene + " " + s)
endfunction

function Route_XY takes real x, real y returns string
    return R2SW(x, 1, 1) + " " + R2SW(y, 1, 1)
endfunction

function Route_Unit takes integer id, string name, real x, real y, real face returns unit
    local unit u = CreateUnit(Player(0), id, x, y, face)
    set route_unit[route_n] = u
    set route_name[route_n] = name
    set route_lx[route_n] = GetUnitX(u)
    set route_ly[route_n] = GetUnitY(u)
    set route_n = route_n + 1
    call GroupAddUnit(route_group, u)
    call Route_Log("P " + name + " " + Route_XY(GetUnitX(u), GetUnitY(u)))
    return u
endfunction

function Route_Name takes unit u returns string
    local integer i = 0
    loop
        exitwhen i >= route_n
        if route_unit[i] == u then
            return route_name[i]
        endif
        set i = i + 1
    endloop
    return "?"
endfunction

function Route_Order takes unit u, real x, real y returns nothing
    call IssuePointOrder(u, "move", x, y)
    call Route_Log("O " + Route_Name(u) + " " + Route_XY(x, y))
endfunction

// The scene's units as one group, as a player's selection would be ordered.
function Route_GroupOrder takes string prefix, real x, real y returns nothing
    local group g = CreateGroup()
    local integer i = 0
    loop
        exitwhen i >= route_n
        if SubString(route_name[i], 0, StringLength(prefix)) == prefix then
            call GroupAddUnit(g, route_unit[i])
            call Route_Log("O " + route_name[i] + " " + Route_XY(x, y))
        endif
        set i = i + 1
    endloop
    call GroupPointOrder(g, "move", x, y)
    call DestroyGroup(g)
endfunction

// The same units ordered one by one to the same point, to tell a group order's own placement from a crowd's.
function Route_EachOrder takes string prefix, real x, real y returns nothing
    local integer i = 0
    loop
        exitwhen i >= route_n
        if SubString(route_name[i], 0, StringLength(prefix)) == prefix then
            call Route_Order(route_unit[i], x, y)
        endif
        set i = i + 1
    endloop
endfunction

function Route_Tick takes nothing returns nothing
    local integer i = 0
    local unit u
    loop
        exitwhen i >= route_n
        set u = route_unit[i]
        if RAbsBJ(GetUnitX(u) - route_lx[i]) > 1.0 or RAbsBJ(GetUnitY(u) - route_ly[i]) > 1.0 then
            set route_lx[i] = GetUnitX(u)
            set route_ly[i] = GetUnitY(u)
            call Route_Log("P " + route_name[i] + " " + Route_XY(route_lx[i], route_ly[i]))
        endif
        set i = i + 1
    endloop
    set u = null
endfunction

// Each unit's last place and order, then the scene's units go and the file is written.
function Route_End takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= route_n
        call Route_Log("E " + route_name[i] + " " + Route_XY(GetUnitX(route_unit[i]), GetUnitY(route_unit[i])) + " " + I2S(GetUnitCurrentOrder(route_unit[i])))
        call RemoveUnit(route_unit[i])
        set route_unit[i] = null
        set i = i + 1
    endloop
    set route_n = 0
    call GroupClear(route_group)
    call PreloadGenEnd("routes-" + route_map + ".txt")
endfunction

function Route_Block takes string prefix, real cx, real cy returns nothing
    local integer c
    local integer r = 0
    loop
        exitwhen r > 3
        set c = 0
        loop
            exitwhen c > 2
            call Route_Unit('hfoo', prefix + I2S(r * 3 + c), cx + (c - 1) * 72.0, cy + (r - 1.5) * 72.0, 90.0)
            set c = c + 1
        endloop
        set r = r + 1
    endloop
endfunction

function Route_Cross takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 7
        call Route_Unit('hfoo', "a" + I2S(i), -3732.0 + ModuloInteger(i, 2) * 64.0, -2784.0 - (i / 2) * 64.0, 0.0)
        call Route_Unit('hfoo', "b" + I2S(i), -1332.0 + ModuloInteger(i, 2) * 64.0, -2784.0 - (i / 2) * 64.0, 180.0)
        set i = i + 1
    endloop
endfunction

// 20 Farms, 128 wide, centred on y -2880, leaving x -2432 .. -2368 free: two pathing cells, the narrowest gap 1.29.2
// leaves between buildings, whose centres it puts on the 64 grid (a first run asked for one cell, x -2528, and got
// -2496).
function Route_Farms takes nothing returns nothing
    local integer k = 0
    local unit f
    loop
        exitwhen k > 9
        set f = CreateUnit(Player(0), 'hhou', -2496.0 - k * 128.0, -2880.0, 270.0)
        call GroupAddUnit(route_farms, f)
        call Route_Log("B farm" + I2S(k) + "w " + Route_XY(GetUnitX(f), GetUnitY(f)))
        set f = CreateUnit(Player(0), 'hhou', -2304.0 + k * 128.0, -2880.0, 270.0)
        call GroupAddUnit(route_farms, f)
        call Route_Log("B farm" + I2S(k) + "e " + Route_XY(GetUnitX(f), GetUnitY(f)))
        set k = k + 1
    endloop
    set f = null
endfunction

function Route_RemoveFarm takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// Where CreateUnit puts a building asked for off the grid: a Farm (4x4 cells), a Ziggurat (6x6) and a Lumber Mill
// (10x10), each 0, 8, ... 56 off a multiple of 64 in both x and y.
function Route_Snap takes nothing returns nothing
    local integer j = 0
    local real o
    local unit f
    loop
        exitwhen j > 7
        set o = j * 8.0
        set f = CreateUnit(Player(0), 'hhou', -3968.0 + j * 400.0 + o, -3264.0 + o, 270.0)
        call GroupAddUnit(route_farms, f)
        call Route_Log("B hhou+" + I2S(j * 8) + " " + Route_XY(GetUnitX(f), GetUnitY(f)))
        set f = CreateUnit(Player(0), 'uzig', -3968.0 + j * 400.0 + o, -2944.0 + o, 270.0)
        call GroupAddUnit(route_farms, f)
        call Route_Log("B uzig+" + I2S(j * 8) + " " + Route_XY(GetUnitX(f), GetUnitY(f)))
        set f = CreateUnit(Player(0), 'hlum', -3968.0 + j * 400.0 + o, -2560.0 + o, 270.0)
        call GroupAddUnit(route_farms, f)
        call Route_Log("B hlum+" + I2S(j * 8) + " " + Route_XY(GetUnitX(f), GetUnitY(f)))
        set j = j + 1
    endloop
    set f = null
endfunction

function Route_Scene takes string name returns nothing
    set route_scene = name
    call Route_Log("S start")
endfunction

// One step a second; each scene sets up, orders half a second later and ends after its time.
function Route_Step takes nothing returns nothing
    local integer s = route_step
    set route_step = route_step + 1
    if route_map == "echo" then
        if s == 1 then
            call Route_Scene("s2")
            call Route_Block("f", -5184.0, 2500.0)
        elseif s == 2 then
            call Route_GroupOrder("f", -3712.0, -2240.0)
        elseif s == 40 then
            call Route_End()
            call Route_Scene("s7")
            call Route_Block("f", -5184.0, 2500.0)
        elseif s == 41 then
            call Route_EachOrder("f", -3712.0, -2240.0)
        elseif s == 80 then
            call Route_End()
            call Route_Scene("done")
            call Route_Log("S end")
            call PreloadGenEnd("routes-" + route_map + ".txt")
        endif
        return
    endif
    if s == 1 then
        call Route_Scene("s1")
        call Route_Unit('hfoo', "f0", 1280.0, -6848.0, 90.0)
        call Route_Unit('hfoo', "f1", -6784.0, -2752.0, 0.0)
        call Route_Unit('hfoo', "f2", -576.0, 6272.0, 270.0)
        call Route_Unit('hfoo', "f3", 6848.0, 1792.0, 180.0)
    elseif s == 2 then
        call Route_Order(route_unit[0], 0.0, 0.0)
        call Route_Order(route_unit[1], 0.0, 0.0)
        call Route_Order(route_unit[2], 0.0, 0.0)
        call Route_Order(route_unit[3], 0.0, 0.0)
    elseif s == 45 then
        call Route_End()
        call Route_Scene("s2")
        call Route_Block("f", 1000.0, -5600.0)
    elseif s == 46 then
        call Route_GroupOrder("f", 900.0, -3500.0)
    elseif s == 66 then
        call Route_GroupOrder("f", 1000.0, -5600.0)
    elseif s == 86 then
        call Route_End()
        call Route_Scene("s5")
        call Route_Cross()
    elseif s == 87 then
        call Route_GroupOrder("a", -1300.0, -2880.0)
        call Route_GroupOrder("b", -3700.0, -2880.0)
    elseif s == 102 then
        call Route_End()
        call Route_Scene("s3")
        call Route_Farms()
        call Route_Unit('hfoo', "gapfoot", -2400.0, -2480.0, 270.0)
    elseif s == 103 then
        call Route_Order(route_unit[0], -2400.0, -3280.0)
    elseif s == 118 then
        call Route_End()
        call Route_Unit('hkni', "gapknight", -2400.0, -2480.0, 270.0)
    elseif s == 119 then
        call Route_Order(route_unit[0], -2400.0, -3280.0)
    elseif s == 134 then
        call Route_End()
        call Route_Unit('hfoo', "cornerfoot", -1184.0, -2700.0, 270.0)
    elseif s == 135 then
        call Route_Order(route_unit[0], -1184.0, -3060.0)
    elseif s == 147 then
        call Route_End()
        call Route_Unit('hkni', "cornerknight", -1184.0, -2700.0, 270.0)
    elseif s == 148 then
        call Route_Order(route_unit[0], -1184.0, -3060.0)
    elseif s == 160 then
        call Route_End()
        call ForGroup(route_farms, function Route_RemoveFarm)
        call Route_Scene("s4")
        call Route_Unit('hpea', "treeline", -2624.0, -326.0, 270.0)
        call Route_Unit('hpea', "pit", -1500.0, 1232.0, 180.0)
        call Route_Unit('hpea', "water", 1600.0, -6400.0, 0.0)
        call Route_Unit('hpea', "forest", -3900.0, -1040.0, 180.0)
    elseif s == 161 then
        call Route_Order(route_unit[0], -2624.0, -826.0)
        call Route_Order(route_unit[1], -2384.0, 1232.0)
        call Route_Order(route_unit[2], 3728.0, -7024.0)
        call Route_Order(route_unit[3], -4912.0, -1040.0)
    elseif s == 191 then
        call Route_End()
        call Route_Scene("s6")
        call Route_Snap()
    elseif s == 193 then
        call ForGroup(route_farms, function Route_RemoveFarm)
        call Route_Scene("done")
        call Route_Log("S end")
        call PreloadGenEnd("routes-" + route_map + ".txt")
    endif
endfunction

function Route_Clear takes nothing returns nothing
    local unit u = GetEnumUnit()
    if not IsUnitType(u, UNIT_TYPE_STRUCTURE) then
        call RemoveUnit(u)
    endif
    set u = null
endfunction

function Route_Start takes string map returns nothing
    local integer p = 0
    local group g = CreateGroup()
    set route_map = map
    set route_clock = CreateTimer()
    call TimerStart(route_clock, 100000.0, false, null)
    call SetGameSpeed(MAP_SPEED_FASTEST)
    loop
        exitwhen p >= 16
        call GroupEnumUnitsOfPlayer(g, Player(p), null)
        call ForGroup(g, function Route_Clear)
        call GroupClear(g)
        set p = p + 1
    endloop
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call Route_Log("S map " + map)
    call TimerStart(CreateTimer(), 0.1, true, function Route_Tick)
    call TimerStart(CreateTimer(), 1.0, true, function Route_Step)
endfunction

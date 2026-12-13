//===========================================================================
// PROBE (issue #685): where a unit ordered to a point it cannot reach stops, the same script in 1.29.2 and in Open
// Work Work. Spliced as routes.j is (tools/parity/route_probe.py), into a flat map New Map makes (`maptool -newmap`,
// playable x -3328 .. 3328, y -3584 .. 3072, every pathing cell 32 wide from -4096): the shapes are unwalkable cells
// SetTerrainPathable draws, and each scene opens its cells again when it ends.
//
// Scenes, one after another, each a Peasant (collision 16) of Player 0 ordered to the shape's centre (0, 0):
//   c1  solid square of 8x8 cells (x and y -128 .. 128), from (-800, 0)
//   c2  solid square of 24x24 cells (-384 .. 384), from (-1200, 0)
//   c3  the same square from (0, -1200)
//   c4  the same square from (-1000, -700)
//   c5  a ring: the 24x24 square's outer two cells, its inside walkable but closed, from (-1200, 0)
//   c6  a bar of 48x8 cells (x -768 .. 768, y -128 .. 128), from (-1400, 0): the bar's nearest point to the goal is
//       (0, -144), its nearest to the Peasant (-784, 0)
//   c7  the same bar from (0, -900)
//   c8  the same bar from (-1400, -900)
//   c9  the 24x24 square from (-3000, 0)
//   c10 a solid square of 64x64 cells (-1024 .. 1024), from (-2400, 0)
//   c11 the 64x64 square from (-2400, -2400)
//   c12 the 24x24 square, a Knight (collision 24 in 1.29.2's data) from (-1200, 0)
// Lines as routes.j's: "PROBE t=<s> <scene> P|O|E ...", written at each scene's end to unreachable-<map>.txt;
// route_probe.py compare reads them.
//
// globals
//         timer route_clock = null
//         string route_map = ""
//         string route_scene = "-"
//         integer route_step = 0
//         unit route_unit = null
//         string route_name = ""
//         real route_lx = 0.0
//         real route_ly = 0.0
//         real array route_shape
// endglobals
//===========================================================================
function Route_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(route_clock), 1, 2) + " " + route_scene + " " + s)
endfunction

function Route_XY takes real x, real y returns string
    return R2SW(x, 1, 1) + " " + R2SW(y, 1, 1)
endfunction

// Every 32-unit cell of x0 .. x1, y0 .. y1 walkable or not; ring > 0 leaves the inside ring cells in from the edge.
function Route_Cells takes real x0, real y0, real x1, real y1, integer ring, boolean walk returns nothing
    local real x = x0 + 16.0
    local real y
    loop
        exitwhen x > x1
        set y = y0 + 16.0
        loop
            exitwhen y > y1
            if ring == 0 or x < x0 + ring * 32.0 or x > x1 - ring * 32.0 or y < y0 + ring * 32.0 or y > y1 - ring * 32.0 then
                call SetTerrainPathable(x, y, PATHING_TYPE_WALKABILITY, walk)
            endif
            set y = y + 32.0
        endloop
        set x = x + 32.0
    endloop
endfunction

// The scene's shape: x0, y0, x1, y1 and its ring, drawn now and opened again at the scene's end.
function Route_Shape takes real x0, real y0, real x1, real y1, integer ring returns nothing
    set route_shape[0] = x0
    set route_shape[1] = y0
    set route_shape[2] = x1
    set route_shape[3] = y1
    set route_shape[4] = ring
    call Route_Cells(x0, y0, x1, y1, ring, false)
    call Route_Log("B shape " + Route_XY(x0, y0) + " " + Route_XY(x1, y1) + " " + I2S(ring))
endfunction

function Route_Scene takes string name, integer id, real x, real y returns nothing
    set route_scene = name
    call Route_Log("S start")
    set route_unit = CreateUnit(Player(0), id, x, y, 0.0)
    set route_name = "p"
    set route_lx = GetUnitX(route_unit)
    set route_ly = GetUnitY(route_unit)
    call Route_Log("P p " + Route_XY(route_lx, route_ly))
endfunction

function Route_Order takes nothing returns nothing
    call IssuePointOrder(route_unit, "move", 0.0, 0.0)
    call Route_Log("O p " + Route_XY(0.0, 0.0))
endfunction

function Route_End takes nothing returns nothing
    call Route_Log("E p " + Route_XY(GetUnitX(route_unit), GetUnitY(route_unit)) + " " + I2S(GetUnitCurrentOrder(route_unit)))
    call RemoveUnit(route_unit)
    set route_unit = null
    call Route_Cells(route_shape[0], route_shape[1], route_shape[2], route_shape[3], R2I(route_shape[4]), true)
    call PreloadGenEnd("unreachable-" + route_map + ".txt")
endfunction

function Route_Tick takes nothing returns nothing
    if route_unit != null and (RAbsBJ(GetUnitX(route_unit) - route_lx) > 1.0 or RAbsBJ(GetUnitY(route_unit) - route_ly) > 1.0) then
        set route_lx = GetUnitX(route_unit)
        set route_ly = GetUnitY(route_unit)
        call Route_Log("P p " + Route_XY(route_lx, route_ly))
    endif
endfunction

// Scene k sets up at step 26k + 1, orders a second later and ends at 26k + 25.
function Route_Setup takes integer k returns nothing
    if k == 0 then
        call Route_Scene("c1", 'hpea', -800.0, 0.0)
        call Route_Shape(-128.0, -128.0, 128.0, 128.0, 0)
    elseif k == 1 then
        call Route_Scene("c2", 'hpea', -1200.0, 0.0)
        call Route_Shape(-384.0, -384.0, 384.0, 384.0, 0)
    elseif k == 2 then
        call Route_Scene("c3", 'hpea', 0.0, -1200.0)
        call Route_Shape(-384.0, -384.0, 384.0, 384.0, 0)
    elseif k == 3 then
        call Route_Scene("c4", 'hpea', -1000.0, -700.0)
        call Route_Shape(-384.0, -384.0, 384.0, 384.0, 0)
    elseif k == 4 then
        call Route_Scene("c5", 'hpea', -1200.0, 0.0)
        call Route_Shape(-384.0, -384.0, 384.0, 384.0, 2)
    elseif k == 5 then
        call Route_Scene("c6", 'hpea', -1400.0, 0.0)
        call Route_Shape(-768.0, -128.0, 768.0, 128.0, 0)
    elseif k == 6 then
        call Route_Scene("c7", 'hpea', 0.0, -900.0)
        call Route_Shape(-768.0, -128.0, 768.0, 128.0, 0)
    elseif k == 7 then
        call Route_Scene("c8", 'hpea', -1400.0, -900.0)
        call Route_Shape(-768.0, -128.0, 768.0, 128.0, 0)
    elseif k == 8 then
        call Route_Scene("c9", 'hpea', -3000.0, 0.0)
        call Route_Shape(-384.0, -384.0, 384.0, 384.0, 0)
    elseif k == 9 then
        call Route_Scene("c10", 'hpea', -2400.0, 0.0)
        call Route_Shape(-1024.0, -1024.0, 1024.0, 1024.0, 0)
    elseif k == 10 then
        call Route_Scene("c11", 'hpea', -2400.0, -2400.0)
        call Route_Shape(-1024.0, -1024.0, 1024.0, 1024.0, 0)
    elseif k == 11 then
        call Route_Scene("c12", 'hkni', -1200.0, 0.0)
        call Route_Shape(-384.0, -384.0, 384.0, 384.0, 0)
    endif
endfunction

function Route_Step takes nothing returns nothing
    local integer s = route_step
    local integer k = (s - 1) / 26
    set route_step = route_step + 1
    if s < 1 then
        return
    elseif k > 11 then
        set route_scene = "done"
        call Route_Log("S end")
        call PreloadGenEnd("unreachable-" + route_map + ".txt")
        call PauseTimer(GetExpiredTimer())
    elseif ModuloInteger(s - 1, 26) == 0 then
        call Route_Setup(k)
    elseif ModuloInteger(s - 1, 26) == 1 then
        call Route_Order()
    elseif ModuloInteger(s - 1, 26) == 24 then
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
    call TimerStart(CreateTimer(), 0.1, true, function Route_Tick)
    call TimerStart(CreateTimer(), 1.0, true, function Route_Step)
endfunction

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
//   c12 the 24x24 square, a Knight (collision 32 in 1.29.2's UnitBalance.slk) from (-1200, 0)
// Part 2 (sizes, sides, the bar off its axis, the ring, a goal on a cell centre):
//   c13 c14            the 24x24 square, a Peasant from (1200, 0) and (0, 1200)
//   c15 c16 c17 c18    the same, a Footman (collision 31) from the west, south, east and north (1200 out)
//   c19 c20 c21        the same, a Knight from the south, east and north
//   c22 c23 c24 c25    the same, a Tauren (collision 48) from the west, south, east and north
//   c26 c27            the bar, a Peasant from (-1400, 200) and (-1400, -200)
//   c28 c29            the bar, a Peasant from (1400, 0) and (0, 900)
//   c30                the bar, a Knight from (0, -900)
//   c31 c32            the ring, a Peasant from (1200, 0) and (0, -1200)
//   c33 c34            the 24x24 square, a Peasant ordered to the cell centre (16, 16), from (-1200, 0) and (1200, 0)
// Part 3 (is the walk round bounded by its length?):
//   c35 .. c40         a Knight from (0, -900) to (0, 0); bars 8 cells tall (y -128 .. 128), 8, 16, 24, 32, 40, 48
//                      cells long
//   c41 .. c46         the same bars, a Peasant from (0, -900) to (0, 96): the north face is the nearer
//   c47 .. c51         a Knight from 816 west of a solid square to (0, 0); squares 32, 40, 48, 56, 64 cells wide
// route_first skips the scenes before it (0: all of them), for a run of one part.
// Lines as routes.j's: "PROBE t=<s> <scene> P|O|E ...", written at each scene's end to unreachable-part.txt and
// after the last to unreachable-<map>.txt; route_probe.py compare reads them.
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
//         real route_gx = 0.0
//         real route_gy = 0.0
//         integer route_first = 0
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
    set route_gx = 0.0
    set route_gy = 0.0
    call Route_Log("P p " + Route_XY(route_lx, route_ly))
endfunction

function Route_Order takes nothing returns nothing
    call IssuePointOrder(route_unit, "move", route_gx, route_gy)
    call Route_Log("O p " + Route_XY(route_gx, route_gy))
endfunction

function Route_End takes nothing returns nothing
    call Route_Log("E p " + Route_XY(GetUnitX(route_unit), GetUnitY(route_unit)) + " " + I2S(GetUnitCurrentOrder(route_unit)))
    call RemoveUnit(route_unit)
    set route_unit = null
    call Route_Cells(route_shape[0], route_shape[1], route_shape[2], route_shape[3], R2I(route_shape[4]), true)
    // A cut run keeps what it measured; the whole trace is written once, at the end, as tools/oww.py retail waits for
    // the first file of its name.
    call PreloadGenEnd("unreachable-part.txt")
endfunction

function Route_Tick takes nothing returns nothing
    if route_unit != null and (RAbsBJ(GetUnitX(route_unit) - route_lx) > 1.0 or RAbsBJ(GetUnitY(route_unit) - route_ly) > 1.0) then
        set route_lx = GetUnitX(route_unit)
        set route_ly = GetUnitY(route_unit)
        call Route_Log("P p " + Route_XY(route_lx, route_ly))
    endif
endfunction

// Part 2's scenes (k 12 .. 33): the shape and goal of each, as listed at the top.
function Route_Setup2 takes integer k returns nothing
    local integer array id
    local real array sx
    local real array sy
    local integer i = k - 12
    // c13 .. c25: the 24x24 square by size and side
    set id[0] = 'hpea'
    set sx[0] = 1200.0
    set sy[0] = 0.0
    set id[1] = 'hpea'
    set sx[1] = 0.0
    set sy[1] = 1200.0
    set id[2] = 'hfoo'
    set sx[2] = -1200.0
    set sy[2] = 0.0
    set id[3] = 'hfoo'
    set sx[3] = 0.0
    set sy[3] = -1200.0
    set id[4] = 'hfoo'
    set sx[4] = 1200.0
    set sy[4] = 0.0
    set id[5] = 'hfoo'
    set sx[5] = 0.0
    set sy[5] = 1200.0
    set id[6] = 'hkni'
    set sx[6] = 0.0
    set sy[6] = -1200.0
    set id[7] = 'hkni'
    set sx[7] = 1200.0
    set sy[7] = 0.0
    set id[8] = 'hkni'
    set sx[8] = 0.0
    set sy[8] = 1200.0
    set id[9] = 'otau'
    set sx[9] = -1200.0
    set sy[9] = 0.0
    set id[10] = 'otau'
    set sx[10] = 0.0
    set sy[10] = -1200.0
    set id[11] = 'otau'
    set sx[11] = 1200.0
    set sy[11] = 0.0
    set id[12] = 'otau'
    set sx[12] = 0.0
    set sy[12] = 1200.0
    // c26 .. c30: the bar
    set id[13] = 'hpea'
    set sx[13] = -1400.0
    set sy[13] = 200.0
    set id[14] = 'hpea'
    set sx[14] = -1400.0
    set sy[14] = -200.0
    set id[15] = 'hpea'
    set sx[15] = 1400.0
    set sy[15] = 0.0
    set id[16] = 'hpea'
    set sx[16] = 0.0
    set sy[16] = 900.0
    set id[17] = 'hkni'
    set sx[17] = 0.0
    set sy[17] = -900.0
    // c31 c32: the ring; c33 c34: the square with the goal on a cell centre
    set id[18] = 'hpea'
    set sx[18] = 1200.0
    set sy[18] = 0.0
    set id[19] = 'hpea'
    set sx[19] = 0.0
    set sy[19] = -1200.0
    set id[20] = 'hpea'
    set sx[20] = -1200.0
    set sy[20] = 0.0
    set id[21] = 'hpea'
    set sx[21] = 1200.0
    set sy[21] = 0.0
    call Route_Scene("c" + I2S(k + 1), id[i], sx[i], sy[i])
    if i >= 13 and i <= 17 then
        call Route_Shape(-768.0, -128.0, 768.0, 128.0, 0)
    elseif i == 18 or i == 19 then
        call Route_Shape(-384.0, -384.0, 384.0, 384.0, 2)
    else
        call Route_Shape(-384.0, -384.0, 384.0, 384.0, 0)
    endif
    if i >= 20 then
        set route_gx = 16.0
        set route_gy = 16.0
    endif
endfunction

// Part 3's scenes (k 34 .. 50), as listed at the top.
function Route_Setup3 takes integer k returns nothing
    local integer i = k - 34
    local real h
    if i < 12 then
        set h = 128.0 * (ModuloInteger(i, 6) + 1)
        if i < 6 then
            call Route_Scene("c" + I2S(k + 1), 'hkni', 0.0, -900.0)
        else
            call Route_Scene("c" + I2S(k + 1), 'hpea', 0.0, -900.0)
            set route_gy = 96.0
        endif
        call Route_Shape(-h, -128.0, h, 128.0, 0)
    else
        set h = 512.0 + (i - 12) * 128.0
        call Route_Scene("c" + I2S(k + 1), 'hkni', -h - 816.0, 0.0)
        call Route_Shape(-h, -h, h, h, 0)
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
    elseif k < 34 then
        call Route_Setup2(k)
    else
        call Route_Setup3(k)
    endif
endfunction

function Route_Step takes nothing returns nothing
    local integer s = route_step
    local integer k = (s - 1) / 26 + route_first
    set route_step = route_step + 1
    if s < 1 then
        return
    elseif k > 50 then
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

// Which cells SetTerrainPathable closed: the 24x24 square is drawn, IsTerrainPathable (true where the point is NOT
// pathable, as 1.29.2 answers) read every 4 units across its west and east faces on y 16 and its south and north faces
// on x 16, and the square opened again. Lines "C <axis> <coordinate> <1 closed | 0 open>".
function Route_CellProbe takes nothing returns nothing
    local real v = -432.0
    call Route_Cells(-384.0, -384.0, 384.0, 384.0, 0, false)
    loop
        exitwhen v > 432.0
        if RAbsBJ(v) >= 336.0 then
            call Route_Log("C x " + R2SW(v, 1, 0) + " " + I2S(IntegerTertiaryOp(IsTerrainPathable(v, 16.0, PATHING_TYPE_WALKABILITY), 1, 0)))
            call Route_Log("C y " + R2SW(v, 1, 0) + " " + I2S(IntegerTertiaryOp(IsTerrainPathable(16.0, v, PATHING_TYPE_WALKABILITY), 1, 0)))
        endif
        set v = v + 4.0
    endloop
    call Route_Cells(-384.0, -384.0, 384.0, 384.0, 0, true)
endfunction

function Route_Start takes string map returns nothing
    set route_map = map
    set route_clock = CreateTimer()
    call TimerStart(route_clock, 100000.0, false, null)
    call SetGameSpeed(MAP_SPEED_FASTEST)
    call PreloadGenClear()
    call PreloadGenStart()
    call Route_Log("S map " + map)
    call Route_CellProbe()
    call TimerStart(CreateTimer(), 0.1, true, function Route_Tick)
    call TimerStart(CreateTimer(), 1.0, true, function Route_Step)
endfunction

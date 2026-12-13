//===========================================================================
// PROBE (issue #684): where CreateUnit puts a structure, the same script in 1.29.2 and in Open Work Work, on the flat
// map of unreachable.j (docs/games/warcraft-3/create-structure-snap.md). Lines, written to structure-<map>.txt:
//   PROBE t=<s> <scene> C <type> <asked x> <asked y> <x> <y>    a structure created and removed again
//   PROBE t=<s> <scene> B patch <x> <y>                         the unbuildable 128x128 patch of the next C line
//   PROBE t=<s> <scene> A|U <type> <x> <y>                      a structure or unit left standing for the next lines
//   PROBE t=<s> <scene> M mine <asked> <placed> start <x> <y>   a gold mine and the night elf start beside it
//   PROBE t=<s> <scene> N <type> <x> <y>                        a unit within 900 of that mine 4 s later
//
// globals
//         timer route_clock = null
//         string route_map = ""
//         string route_scene = "-"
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
            call SetTerrainPathable(x, y, PATHING_TYPE_BUILDABILITY, walk)
            set y = y + 32.0
        endloop
        set x = x + 32.0
    endloop
endfunction

function Route_Make takes integer id, string name, real x, real y returns nothing
    local unit u = CreateUnit(Player(0), id, x, y, 270.0)
    call Route_Log("C " + name + " " + Route_XY(x, y) + " " + Route_XY(GetUnitX(u), GetUnitY(u)))
    call RemoveUnit(u)
    set u = null
endfunction

// Each type at offsets 0 .. 63 from a multiple of 64, in the -x -y and +x +y quarters.
function Route_Grid takes integer id, string name returns nothing
    local integer i = 0
    local real d
    loop
        exitwhen i > 8
        set d = I2R(i * 8)
        if i == 8 then
            set d = 63.0
        endif
        call Route_Make(id, name, -1024.0 + d, -1024.0 + d)
        call Route_Make(id, name, 1024.0 + d, 1024.0 + 63.0 - d)
        set i = i + 1
    endloop
endfunction

// A 4x4-cell unbuildable patch beside where the structure would snap; the structure asked for at (x, y).
function Route_Blocked takes integer id, string name, real x, real y, real px, real py returns nothing
    call Route_Cells(px, py, px + 128.0, py + 128.0, false)
    call Route_Log("B patch " + Route_XY(px, py))
    call Route_Make(id, name, x, y)
    call Route_Cells(px, py, px + 128.0, py + 128.0, true)
endfunction

function Route_Patch takes integer id, string name, real px, real py, boolean walk, boolean build returns nothing
    local real x = px + 16.0
    local real y
    loop
        exitwhen x > px + 128.0
        set y = py + 16.0
        loop
            exitwhen y > py + 128.0
            call SetTerrainPathable(x, y, PATHING_TYPE_WALKABILITY, walk)
            call SetTerrainPathable(x, y, PATHING_TYPE_BUILDABILITY, build)
            set y = y + 32.0
        endloop
        set x = x + 32.0
    endloop
    call Route_Make(id, name, 0.0, 0.0)
    call Route_Cells(px, py, px + 128.0, py + 128.0, true)
endfunction

function Route_Name takes integer id returns string
    if id == 'egol' then
        return "egol"
    elseif id == 'ngol' then
        return "ngol"
    elseif id == 'etol' then
        return "etol"
    elseif id == 'ewsp' then
        return "ewsp"
    endif
    return "other"
endfunction

function Route_Report takes real mx, real my returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRange(g, mx, my, 900.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call Route_Log("N " + Route_Name(GetUnitTypeId(u)) + " " + Route_XY(GetUnitX(u), GetUnitY(u)))
    endloop
    call DestroyGroup(g)
    set g = null
endfunction

function Route_Start1 takes real mx, real my, real dx, real dy returns nothing
    local unit m = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', mx, my, 270.0)
    call SetResourceAmount(m, 12500)
    call Route_Log("M mine " + Route_XY(mx, my) + " " + Route_XY(GetUnitX(m), GetUnitY(m)) + " start " + Route_XY(mx + dx, my + dy))
    call MeleeStartingUnitsNightElf(Player(0), Location(mx + dx, my + dy), false, false, false)
    set m = null
endfunction

function Route_Check takes nothing returns nothing
    set route_scene = "a"
    call Route_Report(-1500.0, -1500.0)
    set route_scene = "b"
    call Route_Report(1500.0, -1500.0)
    set route_scene = "c"
    call Route_Report(-1500.0, 1500.0)
    set route_scene = "d"
    call Route_Report(1500.0, 1500.0)
    set route_scene = "done"
    call Route_Log("S end")
    call PreloadGenEnd("structure-" + route_map + ".txt")
endfunction

function Route_Run takes nothing returns nothing
    local unit a
    local unit f
    set route_scene = "grid"
    call Route_Grid('hhou', "farm")
    call Route_Grid('uzig', "zig")
    call Route_Grid('hlum', "mill")
    call Route_Grid('hbar', "barracks")
    call Route_Grid('htow', "hall")
    set route_scene = "blocked"
    // A Farm asked for at (0, 0) covers -64 .. 64; a patch on each side of it, overlapping by 32.
    call Route_Blocked('hhou', "farm", 0.0, 0.0, 32.0, -64.0)
    call Route_Blocked('hhou', "farm", 0.0, 0.0, -160.0, -64.0)
    call Route_Blocked('hhou', "farm", 0.0, 0.0, -64.0, 32.0)
    call Route_Blocked('hhou', "farm", 0.0, 0.0, -64.0, -160.0)
    call Route_Blocked('hhou', "farm", 0.0, 0.0, -64.0, -64.0)
    call Route_Blocked('hhou', "farm", 0.0, 0.0, 32.0, 32.0)
    // A Lumber Mill asked for at (0, 0) snaps to (32, 32) and covers -128 .. 192: patches over and beside each edge.
    call Route_Blocked('hlum', "mill", 0.0, 0.0, 96.0, -64.0)
    call Route_Blocked('hlum', "mill", 0.0, 0.0, -256.0, -64.0)
    call Route_Blocked('hlum', "mill", 0.0, 0.0, -64.0, 96.0)
    call Route_Blocked('hlum', "mill", 0.0, 0.0, -64.0, -256.0)
    call Route_Blocked('hlum', "mill", 0.0, 0.0, -64.0, -64.0)
    set route_scene = "unit"
    // A Footman standing on the spot.
    set f = CreateUnit(Player(1), 'hfoo', 0.0, 0.0, 0.0)
    call Route_Make('hhou', "farm", 0.0, 0.0)
    call Route_Log("U foot " + Route_XY(GetUnitX(f), GetUnitY(f)))
    call RemoveUnit(f)
    set f = null
    set route_scene = "zero"
    call Route_Make('hhou', "farm", 8.0, -8.0)
    call Route_Make('hhou', "farm", 40.0, -40.0)
    call Route_Make('hhou', "farm", -0.5, 0.5)
    call Route_Make('uzig', "zig", 8.0, -8.0)
    call Route_Make('uzig', "zig", 40.0, -40.0)
    call Route_Make('uzig', "zig", -0.5, 0.5)
    call Route_Make('uzig', "zig", 0.0, 0.0)
    call Route_Make('unp1', "necro", 1000.0, 1000.0)
    call Route_Make('ugol', "hmine", 1000.0, 1000.0)
    call Route_Make('ngol', "mine", 1000.0, 1000.0)
    call Route_Make('hwtw', "tower", 1000.0, 1000.0)
    set route_scene = "kind"
    // The centre patch, unwalkable only, unbuildable only.
    call Route_Patch('hhou', "farm", -64.0, -64.0, false, true)
    call Route_Patch('hhou', "farm", -64.0, -64.0, true, false)
    set route_scene = "building"
    set a = CreateUnit(Player(0), 'hhou', 0.0, 0.0, 270.0)
    call Route_Log("A farm " + Route_XY(GetUnitX(a), GetUnitY(a)))
    call Route_Make('hhou', "farm", 64.0, 0.0)
    call Route_Make('hhou', "farm", 128.0, 0.0)
    call RemoveUnit(a)
    set route_scene = "units"
    // A Footman (collision 31) 5 outside the footprint's edge, then 5 and 25 inside it, then a Gryphon Rider over it.
    set f = CreateUnit(Player(1), 'hfoo', 100.0, 0.0, 0.0)
    call Route_Make('hhou', "farm", 0.0, 0.0)
    call Route_Log("U foot " + Route_XY(GetUnitX(f), GetUnitY(f)))
    call SetUnitX(f, 90.0)
    call Route_Make('hhou', "farm", 0.0, 0.0)
    call SetUnitX(f, 70.0)
    call Route_Make('hhou', "farm", 0.0, 0.0)
    call RemoveUnit(f)
    set f = CreateUnit(Player(1), 'hgry', 0.0, 0.0, 0.0)
    call Route_Make('hhou', "farm", 0.0, 0.0)
    call RemoveUnit(f)
    set route_scene = "a"
    call Route_Start1(-1500.0, -1500.0, 700.0, 300.0)
    set route_scene = "b"
    call Route_Start1(1500.0, -1500.0, -650.0, 400.0)
    set route_scene = "c"
    call Route_Start1(-1500.0, 1500.0, 200.0, -750.0)
    set route_scene = "d"
    call Route_Start1(1500.0, 1500.0, -500.0, -500.0)
    call TimerStart(CreateTimer(), 4.0, false, function Route_Check)
endfunction

function Route_Start takes string map returns nothing
    set route_map = map
    set route_clock = CreateTimer()
    call TimerStart(route_clock, 100000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call Route_Log("S map " + map)
    call TimerStart(CreateTimer(), 1.0, false, function Route_Run)
endfunction

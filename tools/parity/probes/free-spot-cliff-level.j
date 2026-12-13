//===========================================================================
// PROBE (issue #968): which cells CreateUnit's free-spot search takes beside a ramp. Not a map of its own: paste these
// functions above `main` in Wintermaul DV 4's war3map.j (its Shades have collision 0 and no abilities) and add
// `call TimerStart(CreateTimer(), 2.0, false, function WEast)` to `main`; rebuild with `maptool -script` and run it
// with `tools/oww.py retail MAP --result wmeast.txt --driver CMD`, the driver clicking (512,605) every 5 s to pass the
// loading screen. Rows "WE path x= y= walk= build= cliff= z=" read GetTerrainCliffLevel and the height across the
// ramp east of the east spawn (4960,-592); rows "WE pile <A|B|C> <n> -> x,y cliff= z=" place twelve Shades made on one
// point, each kept while the next is made, after rows "WE make" of one Shade made on the ramp and removed: A on level 2, 48 east of a level 2 corner; B on level 1, 80 east of it;
// C on flat level 4 ground. The result is in docs/games/warcraft-3/unit-placement-cells.md.
//===========================================================================
function WEPath takes real x, real y returns string
    local string s = "WE path x=" + R2SW(x, 1, 0) + " y=" + R2SW(y, 1, 0)
    set s = s + " walk=" + I2S(IntegerTertiaryOp(IsTerrainPathable(x, y, PATHING_TYPE_WALKABILITY), 0, 1))
    set s = s + " build=" + I2S(IntegerTertiaryOp(IsTerrainPathable(x, y, PATHING_TYPE_BUILDABILITY), 0, 1))
    set s = s + " cliff=" + I2S(GetTerrainCliffLevel(x, y)) + " z=" + R2SW(GetLocationZ(Location(x, y)), 1, 1)
    return s
endfunction

function WEMake takes integer id, real x, real y returns nothing
    local unit u = CreateUnit(Player(11), id, x, y, 0.0)
    call Preload("WE make " + I2S(id) + " at " + R2SW(x, 1, 0) + "," + R2SW(y, 1, 0) + " -> " + R2SW(GetUnitX(u), 1, 1) + "," + R2SW(GetUnitY(u), 1, 1))
    call RemoveUnit(u)
endfunction


function WEPile takes real x, real y, string what returns nothing
    local group g = CreateGroup()
    local unit u
    local integer i = 0
    loop
        exitwhen i >= 12
        set u = CreateUnit(Player(11), 'ushd', x, y, 0.0)
        call GroupAddUnit(g, u)
        call Preload("WE pile " + what + " " + I2S(i) + " -> " + R2SW(GetUnitX(u), 1, 1) + "," + R2SW(GetUnitY(u), 1, 1) + " cliff=" + I2S(GetTerrainCliffLevel(GetUnitX(u), GetUnitY(u))) + " z=" + R2SW(GetLocationZ(Location(GetUnitX(u), GetUnitY(u))), 1, 1))
        set i = i + 1
    endloop
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
endfunction
function WEast takes nothing returns nothing
    local real x = 4944.0
    call Preload("WE world maxx=" + R2S(GetRectMaxX(GetWorldBounds())) + " playable maxx=" + R2S(GetRectMaxX(GetPlayableMapRect())) + " camera maxx=" + R2S(GetCameraBoundMaxX()) + " margin=" + R2S(GetCameraMargin(CAMERA_MARGIN_RIGHT)))
    loop
        exitwhen x > 5200.0
        call Preload(WEPath(x, -592.0))
        call Preload(WEPath(x, -496.0))
        set x = x + 16.0
    endloop
    call WEMake('ushd', 5072.0, -592.0)
    call WEMake('ushd', 5104.0, -592.0)
    call WEPile(5040.0, -592.0, "A")
    call WEPile(5072.0, -592.0, "B")
    call WEPile(4976.0, -1104.0, "C")
    call PreloadGenEnd("wmeast.txt")
endfunction

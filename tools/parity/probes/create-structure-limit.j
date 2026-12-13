// #1077. On a flat map leave exactly one buildable footprint, so leftover Blight cannot shift it.
// For each run set the site centre, size in pathing cells, Blight point and type as described in
// docs/games/warcraft-3/create-structure-snap.md. Rows give ring, direction, request and placement.
// globals
// integer scene = 0
// integer centre = 1056
// integer size = 6
// integer blight = 1024
// integer kind = 'uzig'
// endglobals
function SpotStep takes nothing returns nothing
    local integer row = scene/8
    local integer side = ModuloInteger(scene,8)
    local real d = (row+14)*64.
    local real x = d
    local real y = d
    local unit u
    if side == 1 or side == 2 or side == 5 then
        set x = -d
    endif
    if side == 2 or side == 3 or side == 7 then
        set y = -d
    endif
    if side == 4 or side == 5 then
        set y = 0.
    endif
    if side >= 6 then
        set x = 0.
    endif
    set x = x+centre
    set y = y+centre
    set u = CreateUnit(Player(0),kind,x,y,270.)
    call Preload("PROBE " + I2S(row+14) + " " + I2S(side) + " " + I2S(R2I(x)) + " " + I2S(R2I(y)) + " " + I2S(R2I(GetUnitX(u))) + " " + I2S(R2I(GetUnitY(u))))
    call RemoveUnit(u)
    set u = null
    set scene = scene+1
    if scene >= 40 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("spot.txt")
    endif
endfunction
function BlockRow takes nothing returns nothing
    local integer x = -105
    local integer y = scene-105
    local integer lo = centre/32-size/2
    loop
        exitwhen x >= 105
        if x < lo or x >= lo+size or y < lo or y >= lo+size then
            call SetTerrainPathable(32.*x+16.,32.*y+16.,PATHING_TYPE_BUILDABILITY,false)
        endif
        set x = x+1
    endloop
    set scene = scene+1
    if scene >= 210 then
        call PauseTimer(GetExpiredTimer())
        set scene = 0
        call TimerStart(CreateTimer(),0.1,true,function SpotStep)
    endif
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    if kind == 'uzig' then
        call SetBlightPoint(Player(0),blight,blight,true)
    endif
    call TimerStart(CreateTimer(),0.01,true,function BlockRow)
endfunction

// #685. One fresh order per map to a point inside a blocked shape on a flat map, to bound how long a walk round
// 1.29.2's search for the nearest reachable point still takes. shape 0 is a square of half-side h, 1 a bar of
// half-length h and half-height hh, both centred on (0, 0). The unit (0 Knight, 1 Peasant) is created at (sx, sy)
// and ordered at 1 s to (gx, gy). Each line gives deciseconds, position, order and facing.
// See docs/games/warcraft-3/move-unreachable-goal.md.
// globals
// unit mover = null
// integer shape = 0
// real h = 768.
// real hh = 128.
// integer utype = 0
// real sx = -1072.
// real sy = 0.
// real gx = 0.
// real gy = 0.
// integer tick = 0
// endglobals
function Paint takes nothing returns nothing
    local real x = -h + 16.
    local real y
    local real top = h
    if shape == 1 then
        set top = hh
    endif
    loop
        exitwhen x >= h
        set y = -top + 16.
        loop
            exitwhen y >= top
            call SetTerrainPathable(x, y, PATHING_TYPE_WALKABILITY, false)
            set y = y + 32.
        endloop
        set x = x + 32.
    endloop
endfunction
function Run takes nothing returns nothing
    local boolean done
    set tick = tick + 1
    set done = tick > 10 and GetUnitCurrentOrder(mover) == 0
    if (tick >= 10 and tick <= 13) or ModuloInteger(tick, 10) == 0 or done or tick >= 300 then
        call Preload("PROBE " + I2S(tick) + " " + R2S(GetUnitX(mover)) + " " + R2S(GetUnitY(mover)) + " " + I2S(GetUnitCurrentOrder(mover)) + " " + R2S(GetUnitFacing(mover)))
    endif
    if tick == 10 then
        call IssuePointOrder(mover, "move", gx, gy)
    endif
    if done or tick >= 300 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("walkcap.txt")
    endif
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Paint()
    if utype == 1 then
        set mover = CreateUnit(Player(0), 'hpea', sx, sy, 0.)
    else
        set mover = CreateUnit(Player(0), 'hkni', sx, sy, 0.)
    endif
    call TimerStart(CreateTimer(), 0.1, true, function Run)
endfunction

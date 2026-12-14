//===========================================================================
// PROBE (issue #2125): where CreateUnit's site search takes a structure on (4)LostTemple, the same script in 1.29.2
// and in Open Work Work (docs/games/warcraft-3/create-structure-snap.md#the-ring-order-and-the-cliff-level-2125).
//   python3 tools/oww.py parity tools/parity/probes/create-structure-walk.j --record
// One trial per timer tick, each removed and its cells restored before the next:
//   PROBE R <kind> <half> <x> <y>        a Farm or a Barracks asked for in the middle of an unbuildable square of
//                                        that half-size round (2496, -1920), south of y 0 and east of x 0
//   PROBE P <sx> <sy> <side> <dx> <dy>   a Farm beside a 128x128 unbuildable patch east (E) or north (N) of it, one
//                                        site per quadrant and one on y 0: the ring order turns with the quadrant
//   PROBE T <ax> <x1> <y1> <x2> <y2>     two Barracks asked for at (ax, -1664): on the high ground (1472) 1.29.2
//                                        finds no site on its cliff level and stacks them, below the cliff (2752)
//                                        the second one moves
//
// globals
//         integer csw_step = 0
// endglobals
//===========================================================================
function Csw_Box takes real x0, real y0, real x1, real y1, boolean on returns nothing
    local real x = x0 + 16.0
    local real y
    loop
        exitwhen x > x1
        set y = y0 + 16.0
        loop
            exitwhen y > y1
            call SetTerrainPathable(x, y, PATHING_TYPE_BUILDABILITY, on)
            set y = y + 32.0
        endloop
        set x = x + 32.0
    endloop
endfunction

function Csw_Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Csw_XY takes unit u returns string
    return I2S(R2I(GetUnitX(u))) + " " + I2S(R2I(GetUnitY(u)))
endfunction

// Trials 0 to 3: the squares (Farm 128, Farm 256, Barracks 128, Barracks 256).
function Csw_Square takes integer t, integer phase returns nothing
    local real h = 128.0 * (1 + ModuloInteger(t, 2))
    local integer kind = 'hhou'
    local unit u
    if t >= 2 then
        set kind = 'hbar'
    endif
    if phase == 0 then
        call Csw_Box(2496.0 - h, -1920.0 - h, 2496.0 + h, -1920.0 + h, false)
    elseif phase == 1 then
        set u = CreateUnit(Player(0), kind, 2496.0, -1920.0, 270.0)
        call Csw_Log("R " + UnitId2String(kind) + " " + I2S(R2I(h)) + " " + Csw_XY(u))
        call RemoveUnit(u)
    else
        call Csw_Box(2496.0 - h, -1920.0 - h, 2496.0 + h, -1920.0 + h, true)
    endif
endfunction

// Trials 4 to 13: the patches, five sites (north-east, south-west, south-east, y 0 east, north-west) by two sides.
function Csw_Side takes integer t, integer phase returns nothing
    local integer site = (t - 4) / 2
    local real sx = 2560.0
    local real sy = 2560.0
    local real px = 32.0
    local real py = -64.0
    local string side = "E"
    local unit u
    if site == 1 then
        set sx = -3584.0
        set sy = -3584.0
    elseif site == 2 then
        set sy = -2048.0
    elseif site == 3 then
        set sx = 3584.0
        set sy = 0.0
    elseif site == 4 then
        set sx = -3840.0
        set sy = 1024.0
    endif
    if ModuloInteger(t, 2) == 1 then
        set px = -64.0
        set py = 32.0
        set side = "N"
    endif
    if phase == 0 then
        call Csw_Box(sx + px, sy + py, sx + px + 128.0, sy + py + 128.0, false)
    elseif phase == 1 then
        set u = CreateUnit(Player(0), 'hhou', sx, sy, 270.0)
        call Csw_Log("P " + I2S(R2I(sx)) + " " + I2S(R2I(sy)) + " " + side + " " + I2S(R2I(GetUnitX(u) - sx)) + " " + I2S(R2I(GetUnitY(u) - sy)))
        call RemoveUnit(u)
    else
        call Csw_Box(sx + px, sy + py, sx + px + 128.0, sy + py + 128.0, true)
    endif
endfunction

// Trials 14 and 15: the stacked Barracks.
function Csw_Stack takes integer t returns nothing
    local real ax = 1472.0 + 1280.0 * (t - 14)
    local unit a = CreateUnit(Player(0), 'hbar', ax, -1664.0, 270.0)
    local unit b = CreateUnit(Player(0), 'hbar', ax, -1664.0, 270.0)
    call Csw_Log("T " + I2S(R2I(ax)) + " " + Csw_XY(a) + " " + Csw_XY(b))
    call RemoveUnit(a)
    call RemoveUnit(b)
endfunction

function Csw_Go takes nothing returns nothing
    local integer t = csw_step / 3
    local integer phase = ModuloInteger(csw_step, 3)
    set csw_step = csw_step + 1
    if t < 4 then
        call Csw_Square(t, phase)
    elseif t < 14 then
        call Csw_Side(t, phase)
    elseif t < 16 then
        if phase == 1 then
            call Csw_Stack(t)
        endif
    else
        call PauseTimer(GetExpiredTimer())
        call Csw_Log("done S end")
        call PreloadGenEnd("create-structure-walk.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.1, true, function Csw_Go)
endfunction

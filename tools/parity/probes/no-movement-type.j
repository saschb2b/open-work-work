// #2939: what a unit type without a movement type (umvt=) walks through. Lost Temple's creeps are removed first. Twelve
// units stand 700 by 500 apart, each inside a ring of 240 by 240, and get a move order 300 east:
//   the Footman type without a movement type in a ring of unwalkable, unflyable, unfloatable and unbuildable cells, of
//   Guard Towers, of paused Footmen and of paused Footmen of its own type;
//   the Gryphon type without one in an unwalkable and an unflyable ring;
//   controls: a stock Footman in an unwalkable ring, in a ring of paused types without one and in the open.
// "PROBE <scene> at <tenths> x,y" rows: its place every 0.5 s in steps of 10, and the farthest it left the straight line.
// Run: python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/no-movement-type.j
// globals
//     unit array nt_u
//     string array nt_name
//     real array nt_off
//     integer nt_n = 0
//     integer nt_tick = 0
// endglobals

function NT_Type takes integer id, string name returns nothing
endfunction

function NT_Types takes nothing returns nothing
    call NT_Type('h000', "hfoo.umvt=")
    call NT_Type('h001', "hgry.umvt=")
endfunction

function NT_X takes integer n returns real
    return -3584.0 + 704.0 * ModuloInteger(n, 4)
endfunction

function NT_Y takes integer n returns real
    return -3392.0 + 512.0 * (n / 4)
endfunction

function NT_Cells takes pathingtype t returns nothing
    local real x = NT_X(nt_n)
    local real y = NT_Y(nt_n)
    local integer i = -4
    loop
        exitwhen i > 4
        call SetTerrainPathable(x + 32.0 * i, y - 128.0, t, false)
        call SetTerrainPathable(x + 32.0 * i, y + 128.0, t, false)
        call SetTerrainPathable(x - 128.0, y + 32.0 * i, t, false)
        call SetTerrainPathable(x + 128.0, y + 32.0 * i, t, false)
        set i = i + 1
    endloop
endfunction

function NT_One takes integer id, real x, real y returns nothing
    local unit u = CreateUnit(Player(0), id, x, y, 0.0)
    call SetUnitPathing(u, false)
    call SetUnitX(u, x)
    call SetUnitY(u, y)
    call SetUnitPathing(u, true)
    call PauseUnit(u, true)
endfunction

function NT_Units takes integer id, integer half, real step returns nothing
    local real x = NT_X(nt_n)
    local real y = NT_Y(nt_n)
    local integer i = -half
    loop
        exitwhen i > half
        call NT_One(id, x + step * i, y - step * half)
        call NT_One(id, x + step * i, y + step * half)
        if i > -half and i < half then
            call NT_One(id, x - step * half, y + step * i)
            call NT_One(id, x + step * half, y + step * i)
        endif
        set i = i + 1
    endloop
endfunction

function NT_Scene takes string name, integer id returns nothing
    set nt_name[nt_n] = name
    set nt_u[nt_n] = CreateUnit(Player(0), id, NT_X(nt_n), NT_Y(nt_n), 0.0)
    set nt_off[nt_n] = 0.0
    set nt_n = nt_n + 1
endfunction

function NT_Tick takes nothing returns nothing
    local integer n = 0
    local real off
    set nt_tick = nt_tick + 1
    loop
        exitwhen n >= nt_n
        if nt_tick == 10 then
            call Preload("PROBE " + nt_name[n] + " move " + I2S(IntegerTertiaryOp(IssuePointOrder(nt_u[n], "move", NT_X(n) + 300.0, NT_Y(n)), 1, 0)))
        elseif nt_tick > 10 then
            set off = RAbsBJ(GetUnitY(nt_u[n]) - NT_Y(n))
            if off > nt_off[n] then
                set nt_off[n] = off
            endif
            if ModuloInteger(nt_tick, 5) == 0 and nt_tick <= 30 then
                call Preload("PROBE " + nt_name[n] + " at " + I2S(nt_tick) + " " + I2S(10 * R2I((GetUnitX(nt_u[n]) - NT_X(n) + 1005.0) / 10.0) - 1000) + "," + I2S(10 * R2I((GetUnitY(nt_u[n]) - NT_Y(n) + 1005.0) / 10.0) - 1000))
            endif
        endif
        if nt_tick == 60 then
            call Preload("PROBE " + nt_name[n] + " end " + I2S(10 * R2I((GetUnitX(nt_u[n]) - NT_X(n) + 1005.0) / 10.0) - 1000) + " off " + I2S(R2I(nt_off[n] / 10.0 + 0.5)) + "0 order " + I2S(GetUnitCurrentOrder(nt_u[n])))
        endif
        set n = n + 1
    endloop
    if nt_tick == 60 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("no-movement-type.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function NT_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function NT_Remove)
    call DestroyGroup(g)
    call NT_Cells(PATHING_TYPE_WALKABILITY)
    call NT_Scene("unwalkable", 'h000')
    call NT_Cells(PATHING_TYPE_FLYABILITY)
    call NT_Scene("unflyable", 'h000')
    call NT_Cells(PATHING_TYPE_FLOATABILITY)
    call NT_Scene("unfloatable", 'h000')
    call NT_Cells(PATHING_TYPE_BUILDABILITY)
    call NT_Scene("unbuildable", 'h000')
    call NT_Units('hgtw', 1, 128.0)
    call NT_Scene("towers", 'h000')
    call NT_Units('hfoo', 2, 60.0)
    call NT_Scene("footmen", 'h000')
    call NT_Units('h000', 2, 60.0)
    call NT_Scene("own", 'h000')
    call NT_Cells(PATHING_TYPE_WALKABILITY)
    call NT_Scene("flyer-unwalkable", 'h001')
    call NT_Cells(PATHING_TYPE_FLYABILITY)
    call NT_Scene("flyer-unflyable", 'h001')
    call NT_Cells(PATHING_TYPE_WALKABILITY)
    call NT_Scene("stock-unwalkable", 'hfoo')
    call NT_Units('h000', 2, 60.0)
    call NT_Scene("stock-own", 'hfoo')
    call NT_Scene("stock-open", 'hfoo')
    call TimerStart(CreateTimer(), 0.1, true, function NT_Tick)
endfunction

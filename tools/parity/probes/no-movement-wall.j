// #2939: whether a unit type without a movement type (umvt=) goes around a wall that leaves a way around it. The closed
// rings of no-movement-type.j cannot tell. Lost Temple's creeps are removed first. Twelve units stand 704 by 512 apart,
// each with a wall 130 east of it, 290 long from north to south, and get a move order 320 east:
//   the Footman type without a movement type at a wall of unwalkable, unflyable and unbuildable cells, of Guard Towers,
//   of trees and of paused Footmen, and inside a closed ring of trees;
//   the Gryphon type without one at unwalkable cells and at trees;
//   a stock Footman after SetUnitPathing(u, false) at unwalkable cells and at trees, and a plain one at trees.
// "PROBE <scene> at <tenths> x,y" rows: its place every 0.5 s in steps of 10, and the farthest it left the straight line.
// Run: python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/no-movement-wall.j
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
    local real x = NT_X(nt_n) + 128.0
    local real y = NT_Y(nt_n)
    local integer i = -4
    loop
        exitwhen i > 4
        call SetTerrainPathable(x, y + 32.0 * i, t, false)
        call SetTerrainPathable(x + 32.0, y + 32.0 * i, t, false)
        set i = i + 1
    endloop
endfunction

function NT_Trees takes boolean ring returns nothing
    local real x = NT_X(nt_n)
    local real y = NT_Y(nt_n)
    local integer i = -2
    loop
        exitwhen i > 2
        call CreateDestructable('LTlt', x + 128.0, y + 64.0 * i, 0.0, 1.0, 0)
        if ring then
            call CreateDestructable('LTlt', x - 128.0, y + 64.0 * i, 0.0, 1.0, 0)
            call CreateDestructable('LTlt', x + 64.0 * i, y - 128.0, 0.0, 1.0, 0)
            call CreateDestructable('LTlt', x + 64.0 * i, y + 128.0, 0.0, 1.0, 0)
        endif
        set i = i + 1
    endloop
endfunction

function NT_Units takes integer id, integer half, real step returns nothing
    local unit u
    local integer i = -half
    loop
        exitwhen i > half
        set u = CreateUnit(Player(0), id, NT_X(nt_n) + 128.0, NT_Y(nt_n) + step * i, 0.0)
        call PauseUnit(u, true)
        set i = i + 1
    endloop
    set u = null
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
            call Preload("PROBE " + nt_name[n] + " move " + I2S(IntegerTertiaryOp(IssuePointOrder(nt_u[n], "move", NT_X(n) + 320.0, NT_Y(n)), 1, 0)))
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
        call PreloadGenEnd("no-movement-wall.txt")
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
    call NT_Cells(PATHING_TYPE_BUILDABILITY)
    call NT_Scene("unbuildable", 'h000')
    call NT_Units('hgtw', 1, 128.0)
    call NT_Scene("towers", 'h000')
    call NT_Trees(false)
    call NT_Scene("trees", 'h000')
    call NT_Units('hfoo', 2, 64.0)
    call NT_Scene("footmen", 'h000')
    call NT_Trees(true)
    call NT_Scene("tree-ring", 'h000')
    call NT_Cells(PATHING_TYPE_WALKABILITY)
    call NT_Scene("flyer-unwalkable", 'h001')
    call NT_Trees(false)
    call NT_Scene("flyer-trees", 'h001')
    call NT_Cells(PATHING_TYPE_WALKABILITY)
    call NT_Scene("unpathed-unwalkable", 'hfoo')
    call SetUnitPathing(nt_u[nt_n - 1], false)
    call NT_Trees(false)
    call NT_Scene("unpathed-trees", 'hfoo')
    call SetUnitPathing(nt_u[nt_n - 1], false)
    call NT_Trees(false)
    call NT_Scene("stock-trees", 'hfoo')
    call TimerStart(CreateTimer(), 0.1, true, function NT_Tick)
endfunction

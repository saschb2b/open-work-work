// PROBE (#1601): where a scripted move ends short of its point in open ground, and why. attackmove-end.j found
// 1.29.2's Footman ending 9 short of a point 300 north, 15 of 800 north and 12 of 400 east; the engine reaches it.
// Lost Temple's centre creeps are removed first. Player 0 units facing north, ordered at 0.5 s to "move", cases
// NAME = unit, distance, direction (start):
//   f100 f200 f300 f400 f600 f800   Footman north from y 0 (x -1600 .. -600)
//   k300 p300                       Knight, Peasant 300 north from y 0 (x -400, -200)
//   g300                            Footman 300 north from y 5, off the 16 grid (x -1500)
//   e300 e150                       Footman 300, 150 east from (600, 0), (1200, 0); first turns 90 degrees
//   d300                            Footman 300 north-east (diagonal) from (1600, 0)
// Logged: "NAME p X Y T" every 0.01 s while the unit moves (two decimals, T in thousandths of a second since the
// order), "NAME order ID T" at each change of its current order, and "NAME end X Y LEFT" at 4 s.
// globals
//     unit array me_unit
//     string array me_name
//     real array me_px
//     real array me_py
//     real array me_lx
//     real array me_ly
//     integer array me_order
//     integer me_count = 0
//     integer me_ticks = 0
// endglobals

function Me_Add takes string name, integer id, real x, real y, real px, real py returns nothing
    set me_count = me_count + 1
    set me_unit[me_count] = CreateUnit(Player(0), id, x, y, 90.0)
    set me_name[me_count] = name
    set me_px[me_count] = px
    set me_py[me_count] = py
    set me_lx[me_count] = GetUnitX(me_unit[me_count])
    set me_ly[me_count] = GetUnitY(me_unit[me_count])
    set me_order[me_count] = 0
    call Preload("PROBE " + name + " at " + R2SW(me_lx[me_count], 1, 2) + " " + R2SW(me_ly[me_count], 1, 2))
endfunction

function Me_Left takes integer i returns real
    local real dx = GetUnitX(me_unit[i]) - me_px[i]
    local real dy = GetUnitY(me_unit[i]) - me_py[i]
    return SquareRoot(dx * dx + dy * dy)
endfunction

function Me_Tick takes nothing returns nothing
    local integer i = 1
    local integer t
    local integer o
    set me_ticks = me_ticks + 1
    if me_ticks == 50 then
        loop
            exitwhen i > me_count
            call IssuePointOrder(me_unit[i], "move", me_px[i], me_py[i])
            set i = i + 1
        endloop
        set i = 1
    endif
    set t = (me_ticks - 50) * 10
    loop
        exitwhen i > me_count
        if GetUnitX(me_unit[i]) != me_lx[i] or GetUnitY(me_unit[i]) != me_ly[i] then
            set me_lx[i] = GetUnitX(me_unit[i])
            set me_ly[i] = GetUnitY(me_unit[i])
            call Preload("PROBE " + me_name[i] + " p " + R2SW(me_lx[i], 1, 2) + " " + R2SW(me_ly[i], 1, 2) + " " + I2S(t))
        endif
        set o = GetUnitCurrentOrder(me_unit[i])
        if o != me_order[i] then
            set me_order[i] = o
            call Preload("PROBE " + me_name[i] + " order " + I2S(o) + " " + I2S(t))
        endif
        set i = i + 1
    endloop
    if me_ticks >= 400 then
        set i = 1
        loop
            exitwhen i > me_count
            call Preload("PROBE " + me_name[i] + " end " + R2SW(GetUnitX(me_unit[i]), 1, 2) + " " + R2SW(GetUnitY(me_unit[i]), 1, 2) + " " + R2SW(Me_Left(i), 1, 2))
            set i = i + 1
        endloop
        call Preload("PROBE done S end")
        call PreloadGenEnd("move-end.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 2500.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetOwningPlayer(u) == Player(PLAYER_NEUTRAL_AGGRESSIVE) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    call Me_Add("f100", 'hfoo', -1600.0, 0.0, -1600.0, 100.0)
    call Me_Add("f200", 'hfoo', -1400.0, 0.0, -1400.0, 200.0)
    call Me_Add("f300", 'hfoo', -1200.0, 0.0, -1200.0, 300.0)
    call Me_Add("f400", 'hfoo', -1000.0, 0.0, -1000.0, 400.0)
    call Me_Add("f600", 'hfoo', -800.0, 0.0, -800.0, 600.0)
    call Me_Add("f800", 'hfoo', -600.0, 0.0, -600.0, 800.0)
    call Me_Add("k300", 'hkni', -400.0, 0.0, -400.0, 300.0)
    call Me_Add("p300", 'hpea', -200.0, 0.0, -200.0, 300.0)
    call Me_Add("g300", 'hfoo', -1500.0, 5.0, -1500.0, 305.0)
    call Me_Add("e300", 'hfoo', 600.0, 0.0, 900.0, 0.0)
    call Me_Add("e150", 'hfoo', 1200.0, 0.0, 1350.0, 0.0)
    call Me_Add("d300", 'hfoo', 1600.0, 0.0, 1812.13, 212.13)
    call TimerStart(CreateTimer(), 0.01, true, function Me_Tick)
endfunction

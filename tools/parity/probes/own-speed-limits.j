// #3245: which limit holds a unit type's speed in 1.29.2 when its own maximum (umas) is below MiscGame's minimum (150, for
// a building 25), its own minimum (umis) above MiscGame's maximum (400), or its own two cross. LegoWars' Siege Tower has
// umvs=10 umas=10 and its Star Destroyer umvs=120 umas=120.
// "PROBE <type> made A set50 B set600 C walked D": GetUnitMoveSpeed as made and after SetUnitMoveSpeed 50 and 600, then
// the way walked in 2 s at the speed it was made with, in steps of 10.
// Run: python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/own-speed-limits.j
// globals
//     unit array sl_u
//     string array sl_row
//     real array sl_x
//     integer sl_n = 0
//     integer sl_tick = 0
// endglobals

function SL_Speed takes unit u returns string
    return I2S(R2I(GetUnitMoveSpeed(u) + 0.5))
endfunction

function SL_Type takes integer id, string name returns nothing
    local unit u = CreateUnit(Player(0), id, -3584.0, -3392.0 + 256.0 * sl_n, 0.0)
    set sl_row[sl_n] = name + " made " + SL_Speed(u)
    call SetUnitMoveSpeed(u, 50.0)
    set sl_row[sl_n] = sl_row[sl_n] + " set50 " + SL_Speed(u)
    call SetUnitMoveSpeed(u, 600.0)
    set sl_row[sl_n] = sl_row[sl_n] + " set600 " + SL_Speed(u)
    call RemoveUnit(u)
    set sl_u[sl_n] = CreateUnit(Player(0), id, -3584.0, -3392.0 + 256.0 * sl_n, 0.0)
    set sl_n = sl_n + 1
endfunction

function SL_Types takes nothing returns nothing
    call SL_Type('h000', "hfoo.umas=120")
    call SL_Type('h001', "hfoo.umvs=100;umas=120")
    call SL_Type('h002', "hfoo.umis=450")
    call SL_Type('h003', "hfoo.umis=300;umas=200")
    call SL_Type('h004', "hgtw.umvs=10;umas=10;umvr=0.3")
    call SL_Type('h005', "hgtw.umvs=10;umvr=0.3")
    call SL_Type('hfoo', "stock")
endfunction

function SL_Tick takes nothing returns nothing
    local integer n = 0
    set sl_tick = sl_tick + 1
    loop
        exitwhen n >= sl_n
        if sl_tick == 1 then
            call IssuePointOrder(sl_u[n], "move", GetUnitX(sl_u[n]) + 1500.0, GetUnitY(sl_u[n]))
        elseif sl_tick == 2 then
            set sl_x[n] = GetUnitX(sl_u[n])
        elseif sl_tick == 4 then
            call Preload("PROBE " + sl_row[n] + " walked " + I2S(10 * R2I((GetUnitX(sl_u[n]) - sl_x[n] + 5.0) / 10.0)))
        endif
        set n = n + 1
    endloop
    if sl_tick == 4 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("own-speed-limits.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function SL_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function SL_Remove)
    call DestroyGroup(g)
    call SL_Types()
    call TimerStart(CreateTimer(), 1.0, true, function SL_Tick)
endfunction

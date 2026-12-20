// #3245: how long an order lasts that a unit cannot carry out because it stands in its own footprint (upat), in 1.29.2.
// Lost Temple's creeps are removed first. Three types, five times each, are made on the build grid, 704 by 256 apart,
// facing east, and get one order 1 s later: a Move 300 east, 300 north and 1500 east, a Patrol and an Attack-Move 300
// east. "PROBE <type> <order> ..." rows: the place, the facing and the order 0.1 s, 0.5 s, 1 s and 2 s after it, and the
// tenth of a second in which the order was over, up to 9 s.
// Run: python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/moving-building-held.j
// globals
//     unit array mh_u
//     string array mh_name
//     string array mh_what
//     integer array mh_end
//     integer mh_n = 0
//     integer mh_tick = 0
// endglobals

function MH_X takes integer n returns real
    return -3584.0 + 704.0 * ModuloInteger(n, 4)
endfunction

function MH_Y takes integer n returns real
    return -3392.0 + 256.0 * (n / 4)
endfunction

function MH_Ten takes real v returns string
    return I2S(10 * R2I((v + 1005.0) / 10.0) - 1000)
endfunction

function MH_Row takes integer n, string s returns nothing
    call Preload("PROBE " + mh_name[n] + " " + mh_what[ModuloInteger(n, 5)] + " " + s)
endfunction

function MH_Type takes integer id, string name returns nothing
    local integer i = 0
    loop
        exitwhen i == 5
        set mh_u[mh_n] = CreateUnit(Player(0), id, MH_X(mh_n), MH_Y(mh_n), 0.0)
        call SetUnitAcquireRange(mh_u[mh_n], 0.0)
        set mh_name[mh_n] = name
        set mh_n = mh_n + 1
        set i = i + 1
    endloop
endfunction

function MH_Types takes nothing returns nothing
    call MH_Type('h000', "hfoo.ubdg=1;umvs=100;upat=PathTextures\\4x4SimpleSolid.tga")
    call MH_Type('h001', "hgtw.umvs=100;umvr=0.3;umvt=foot")
    call MH_Type('h002', "hbar.umvs=270;umvr=0.6;umvt=foot")
endfunction

function MH_Order takes integer n returns nothing
    local integer k = ModuloInteger(n, 5)
    local boolean took
    if k == 0 then
        set took = IssuePointOrder(mh_u[n], "move", GetUnitX(mh_u[n]) + 300.0, GetUnitY(mh_u[n]))
    elseif k == 1 then
        set took = IssuePointOrder(mh_u[n], "move", GetUnitX(mh_u[n]), GetUnitY(mh_u[n]) + 300.0)
    elseif k == 2 then
        set took = IssuePointOrder(mh_u[n], "move", GetUnitX(mh_u[n]) + 1500.0, GetUnitY(mh_u[n]) + 300.0)
    elseif k == 3 then
        set took = IssuePointOrder(mh_u[n], "patrol", GetUnitX(mh_u[n]) + 300.0, GetUnitY(mh_u[n]))
    else
        set took = IssuePointOrder(mh_u[n], "attack", GetUnitX(mh_u[n]) + 300.0, GetUnitY(mh_u[n]))
    endif
    call MH_Row(n, "takes " + I2S(IntegerTertiaryOp(took, 1, 0)) + " at " + MH_Ten(GetUnitX(mh_u[n]) - MH_X(n)) + "," + MH_Ten(GetUnitY(mh_u[n]) - MH_Y(n)))
endfunction

function MH_Tick takes nothing returns nothing
    local integer n = 0
    set mh_tick = mh_tick + 1
    loop
        exitwhen n >= mh_n
        if mh_tick == 10 then
            call MH_Order(n)
        elseif mh_tick > 10 then
            if mh_end[n] == 0 and GetUnitCurrentOrder(mh_u[n]) == 0 then
                set mh_end[n] = mh_tick - 10
            endif
            if mh_tick == 11 or mh_tick == 15 or mh_tick == 20 or mh_tick == 30 then
                call MH_Row(n, "t" + I2S(mh_tick - 10) + " at " + MH_Ten(GetUnitX(mh_u[n]) - MH_X(n)) + "," + MH_Ten(GetUnitY(mh_u[n]) - MH_Y(n)) + " faces " + MH_Ten(GetUnitFacing(mh_u[n])) + " order " + I2S(GetUnitCurrentOrder(mh_u[n])))
            elseif mh_tick == 100 then
                call MH_Row(n, "over after " + I2S(mh_end[n]) + " faces " + MH_Ten(GetUnitFacing(mh_u[n])))
            endif
        endif
        set n = n + 1
    endloop
    if mh_tick == 100 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("moving-building-held.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function MH_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    set mh_what[0] = "east"
    set mh_what[1] = "north"
    set mh_what[2] = "far"
    set mh_what[3] = "patrol"
    set mh_what[4] = "attack"
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function MH_Remove)
    call DestroyGroup(g)
    call MH_Types()
    call TimerStart(CreateTimer(), 0.1, true, function MH_Tick)
endfunction

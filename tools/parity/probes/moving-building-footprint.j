// #3245: what becomes of the footprint (upat) of a unit that walks, in 1.29.2. Lost Temple's creeps are removed first.
// Five types, four times each, are made on the build grid, 704 by 256 apart, and get a Move 300 east. 4.8 s later the
// first of a type stays, the second is put at 320 east with SetUnitPosition, the third is removed and the fourth killed.
// "PROBE <type> <what> ..." rows: the place and order after the Move, and the cells a footprint holds in a row and a
// column through the place the unit was made on ("old") and the one 320 east ("new"), before and 4 s after that. An item
// made on a cell moves off it when the cell is taken (#) and stays when it is free (.). Units do not move items.
// Run: python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/moving-building-footprint.j
// globals
//     unit array mf_u
//     string array mf_name
//     string array mf_what
//     integer mf_n = 0
//     integer mf_tick = 0
// endglobals

function MF_X takes integer n returns real
    return -3584.0 + 704.0 * ModuloInteger(n, 4)
endfunction

function MF_Y takes integer n returns real
    return -3392.0 + 256.0 * (n / 4)
endfunction

function MF_Ten takes real v returns string
    return I2S(10 * R2I((v + 1005.0) / 10.0) - 1000)
endfunction

function MF_Row takes integer n, string s returns nothing
    call Preload("PROBE " + mf_name[n] + " " + mf_what[ModuloInteger(n, 4)] + " " + s)
endfunction

function MF_Type takes integer id, string name returns nothing
    local integer i = 0
    loop
        exitwhen i == 4
        set mf_u[mf_n] = CreateUnit(Player(0), id, MF_X(mf_n), MF_Y(mf_n), 0.0)
        call SetUnitAcquireRange(mf_u[mf_n], 0.0)
        set mf_name[mf_n] = name
        set mf_n = mf_n + 1
        set i = i + 1
    endloop
endfunction

function MF_Types takes nothing returns nothing
    call MF_Type('h000', "hgtw.umvs=100;umvr=0.3")
    call MF_Type('h001', "hgtw.umvs=100;umvr=0.3;umvt=fly;umvh=200")
    call MF_Type('h002', "hfoo.ubdg=1;umvs=100;upat=PathTextures\\4x4SimpleSolid.tga")
    call MF_Type('h003', "hfoo.umvs=100;upat=PathTextures\\4x4SimpleSolid.tga")
    call MF_Type('h004', "hgtw.umvs=100;umvr=0.3;umvt=foot")
endfunction

function MF_Cell takes real x, real y returns string
    local item it = CreateItem('ratf', x, y)
    local string s = "."
    if RAbsBJ(GetItemX(it) - x) > 2.0 or RAbsBJ(GetItemY(it) - y) > 2.0 then
        set s = "#"
    endif
    call RemoveItem(it)
    set it = null
    return s
endfunction

function MF_Cells takes real x, real y returns string
    local integer i = 0
    local string row = ""
    local string col = ""
    loop
        exitwhen i == 6
        set row = row + MF_Cell(x - 80.0 + 32.0 * i, y + 16.0)
        set col = col + MF_Cell(x + 16.0, y - 80.0 + 32.0 * i)
        set i = i + 1
    endloop
    return row + " " + col
endfunction

function MF_Map takes integer n, string s returns nothing
    call MF_Row(n, s + " old " + MF_Cells(MF_X(n), MF_Y(n)) + " new " + MF_Cells(MF_X(n) + 320.0, MF_Y(n)))
endfunction

function MF_Tick takes nothing returns nothing
    local integer n = 0
    set mf_tick = mf_tick + 1
    loop
        exitwhen n >= mf_n
        if mf_tick == 1 then
            call MF_Map(n, "made")
        elseif mf_tick == 2 then
            call IssuePointOrder(mf_u[n], "move", MF_X(n) + 300.0, MF_Y(n))
        elseif mf_tick == 49 then
            call MF_Row(n, "at " + MF_Ten(GetUnitX(mf_u[n]) - MF_X(n)) + "," + MF_Ten(GetUnitY(mf_u[n]) - MF_Y(n)) + " order " + I2S(GetUnitCurrentOrder(mf_u[n])))
            call MF_Map(n, "walked")
        elseif mf_tick == 50 then
            if ModuloInteger(n, 4) == 1 then
                call SetUnitPosition(mf_u[n], MF_X(n) + 320.0, MF_Y(n))
            elseif ModuloInteger(n, 4) == 2 then
                call RemoveUnit(mf_u[n])
            elseif ModuloInteger(n, 4) == 3 then
                call KillUnit(mf_u[n])
            endif
        elseif mf_tick == 90 then
            call MF_Map(n, "after")
        endif
        set n = n + 1
    endloop
    if mf_tick == 90 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("moving-building-footprint.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function MF_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    set mf_what[0] = "stays"
    set mf_what[1] = "positioned"
    set mf_what[2] = "removed"
    set mf_what[3] = "killed"
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function MF_Remove)
    call DestroyGroup(g)
    call MF_Types()
    call TimerStart(CreateTimer(), 0.1, true, function MF_Tick)
endfunction

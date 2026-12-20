// #3245: which unit types marked as buildings (ubdg=1) walk in 1.29.2. Lost Temple's creeps are removed first. Each type
// of MB_Types, 704 by 512 apart, is made 10 off the build grid and then
//   0.5 s   gets Stop, Hold Position, Patrol, Attack, Smart and Move orders; the Move goes 300 east
//   9 s     a Footman walks over the place the type was made on ("old"), then over the place it stands on now ("now")
//   15 s    SetUnitFacing 90, its facing 2 s later
//   17 s    Smart 200 north, Stop 1 s later
// "PROBE <type> <word> ..." rows: what the natives say, the orders taken, the place every 0.5 s in steps of 10 and how far
// the Footman had to leave its straight line.
// Run: python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/moving-building.j
// globals
//     unit array mb_u
//     unit array mb_f
//     string array mb_name
//     real array mb_off
//     integer mb_n = 0
//     integer mb_tick = 0
// endglobals

function MB_X takes integer n returns real
    return -3584.0 + 704.0 * ModuloInteger(n, 4)
endfunction

function MB_Y takes integer n returns real
    return -3392.0 + 512.0 * ModuloInteger(n / 4, 4)
endfunction

function MB_Row takes integer n, string s returns nothing
    call Preload("PROBE " + mb_name[n] + " " + s)
endfunction

function MB_Bool takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function MB_Ten takes real v returns string
    return I2S(10 * R2I((v + 1005.0) / 10.0) - 1000)
endfunction

function MB_At takes integer n returns string
    return MB_Ten(GetUnitX(mb_u[n]) - MB_X(n)) + "," + MB_Ten(GetUnitY(mb_u[n]) - MB_Y(n))
endfunction

function MB_Type takes integer id, string name returns nothing
    local unit u = CreateUnit(Player(0), id, MB_X(mb_n) + 10.0, MB_Y(mb_n) + 10.0, 0.0)
    set mb_u[mb_n] = u
    set mb_name[mb_n] = name
    set mb_n = mb_n + 1
    call MB_Row(mb_n - 1, "is structure " + MB_Bool(IsUnitType(u, UNIT_TYPE_STRUCTURE)) + " ground " + MB_Bool(IsUnitType(u, UNIT_TYPE_GROUND)) + " speed " + I2S(R2I(GetUnitMoveSpeed(u))) + " default " + I2S(R2I(GetUnitDefaultMoveSpeed(u))) + " turn " + I2S(R2I(100.0 * GetUnitTurnSpeed(u) + 0.5)) + " Amov " + I2S(GetUnitAbilityLevel(u, 'Amov')) + " at " + MB_At(mb_n - 1))
endfunction

function MB_Types takes nothing returns nothing
    call MB_Type('e000', "ebal.ubdg=1;umvs=100;umvt=hover;umvr=0.1;ucol=24;uaen=0;uabi=ACrd;utar=structure")
    call MB_Type('h000', "hfoo.ubdg=1")
    call MB_Type('h001', "hfoo.ubdg=1;umvs=0")
    call MB_Type('h002', "hfoo.ubdg=1;umvt=")
    call MB_Type('h003', "hfoo.ubdg=1;umvt=fly;umvh=200")
    call MB_Type('h004', "hfoo.ubdg=1;umvs=100;upat=PathTextures\\4x4SimpleSolid.tga")
    call MB_Type('h005', "hfoo.umvs=100;upat=PathTextures\\4x4SimpleSolid.tga")
    call MB_Type('h006', "hgtw.umvs=100")
    call MB_Type('h007', "hgtw.umvs=100;umvr=0.3")
    call MB_Type('h008', "hgtw.umvs=100;umvr=0.3;umvt=foot")
    call MB_Type('e001', "etrp.umvs=100;uabi=")
    call MB_Type('e002', "etrp.umvs=100")
    call MB_Type('h009', "hbar.umvs=100;umvr=0.5;umvt=foot")
    call MB_Type('h00A', "hbar.umvs=100;umvr=0.5;umvt=hover;upat=")
    call MB_Type('h00B', "hgtw.umvt=foot;umvr=0.3")
    call MB_Type('hfoo', "stock")
endfunction

function MB_Walker takes integer n returns nothing
    set mb_f[n] = CreateUnit(Player(0), 'hfoo', MB_X(n) - 180.0, MB_Y(n), 0.0)
    call SetUnitAcquireRange(mb_f[n], 0.0)
    set mb_off[n] = 0.0
    call IssuePointOrder(mb_f[n], "move", MB_X(n) + 130.0, MB_Y(n))
endfunction

function MB_Orders takes integer n returns nothing
    local unit u = mb_u[n]
    local string s = "takes stop " + MB_Bool(IssueImmediateOrder(u, "stop")) + " holdposition " + MB_Bool(IssueImmediateOrder(u, "holdposition"))
    set s = s + " patrol " + MB_Bool(IssuePointOrder(u, "patrol", MB_X(n) + 300.0, MB_Y(n)))
    set s = s + " attack " + MB_Bool(IssuePointOrder(u, "attack", MB_X(n) + 300.0, MB_Y(n)))
    set s = s + " smart " + MB_Bool(IssuePointOrder(u, "smart", MB_X(n) + 300.0, MB_Y(n))) + " as " + I2S(GetUnitCurrentOrder(u))
    set s = s + " move " + MB_Bool(IssuePointOrder(u, "move", MB_X(n) + 300.0, MB_Y(n))) + " as " + I2S(GetUnitCurrentOrder(u))
    call MB_Row(n, s)
endfunction

function MB_Tick takes nothing returns nothing
    local integer n = 0
    local real off
    set mb_tick = mb_tick + 1
    loop
        exitwhen n >= mb_n
        if mb_tick == 5 then
            call MB_Orders(n)
        elseif mb_tick > 5 and mb_tick < 80 and ModuloInteger(mb_tick, 5) == 0 then
            if mb_tick <= 40 or mb_tick == 75 then
                call MB_Row(n, "at " + I2S(mb_tick) + " " + MB_At(n) + " faces " + MB_Ten(GetUnitFacing(mb_u[n])))
            endif
        elseif mb_tick == 90 then
            call MB_Walker(n)
        elseif mb_tick > 90 and mb_tick < 150 then
            set off = RAbsBJ(GetUnitY(mb_f[n]) - MB_Y(n))
            if off > mb_off[n] then
                set mb_off[n] = off
            endif
            if mb_tick == 115 then
                call MB_Row(n, "old place, footman leaves its line by " + MB_Ten(mb_off[n]))
                set mb_off[n] = 0.0
                call IssuePointOrder(mb_f[n], "move", MB_X(n) + 480.0, MB_Y(n))
            elseif mb_tick == 149 then
                call MB_Row(n, "now place, footman leaves its line by " + MB_Ten(mb_off[n]) + " reaches " + MB_Ten(GetUnitX(mb_f[n]) - MB_X(n)) + " the unit is at " + MB_At(n))
                call RemoveUnit(mb_f[n])
            endif
        elseif mb_tick == 150 then
            call SetUnitFacing(mb_u[n], 90.0)
        elseif mb_tick == 170 then
            call MB_Row(n, "SetUnitFacing 90 faces " + MB_Ten(GetUnitFacing(mb_u[n])))
            call MB_Row(n, "smart " + MB_Bool(IssuePointOrder(mb_u[n], "smart", GetUnitX(mb_u[n]), GetUnitY(mb_u[n]) + 200.0)))
        elseif mb_tick == 180 then
            call MB_Row(n, "after 1 s at " + MB_At(n) + " stop " + MB_Bool(IssueImmediateOrder(mb_u[n], "stop")))
        elseif mb_tick == 190 then
            call MB_Row(n, "stopped at " + MB_At(n) + " order " + I2S(GetUnitCurrentOrder(mb_u[n])))
        endif
        set n = n + 1
    endloop
    if mb_tick == 190 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("moving-building.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function MB_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function MB_Remove)
    call DestroyGroup(g)
    call MB_Types()
    call TimerStart(CreateTimer(), 0.1, true, function MB_Tick)
endfunction

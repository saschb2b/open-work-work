// #1525, continued from unit-use-item.j: UnitUseItem of a unit-target item a hurt hero could take on itself (a Healing
// Salve), beside one it could not (a Wand of Lightning Shield, on a hurt hero too), and UnitUseItemPoint of a Scroll
// of Town Portal at a point without a town hall. Logged as in unit-use-item.j.
// globals
//     unit array probe_u
//     item array probe_it
//     string array probe_name
//     integer probe_n = 0
// endglobals

function Probe_Hero takes string name, integer itemid, real life returns integer
    local integer n = probe_n
    set probe_u[n] = CreateUnit(Player(0), 'Hpal', -1536.0 + 384.0 * n, 0.0, 270.0)
    set probe_name[n] = name
    set probe_it[n] = UnitAddItemById(probe_u[n], itemid)
    if life > 0.0 then
        call SetUnitState(probe_u[n], UNIT_STATE_LIFE, life)
    endif
    set probe_n = n + 1
    return n
endfunction

function Probe_Ret takes integer n, boolean b returns nothing
    if b then
        call Preload("PROBE " + probe_name[n] + " ret=true")
    else
        call Preload("PROBE " + probe_name[n] + " ret=false")
    endif
endfunction

function Probe_After takes nothing returns nothing
    local integer n = 0
    local string has
    loop
        exitwhen n >= probe_n
        set has = "false"
        if UnitHasItem(probe_u[n], probe_it[n]) then
            set has = "true"
        endif
        call Preload("PROBE " + probe_name[n] + " after charges=" + I2S(GetItemCharges(probe_it[n])) + " has=" + has + " life=" + I2S(R2I(GetUnitState(probe_u[n], UNIT_STATE_LIFE))) + " order=" + I2S(GetUnitCurrentOrder(probe_u[n])))
        set n = n + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("unit-use-item-salve.txt")
endfunction

function Probe_Use takes nothing returns nothing
    call Probe_Ret(0, UnitUseItem(probe_u[0], probe_it[0]))
    call Probe_Ret(1, UnitUseItem(probe_u[1], probe_it[1]))
    call Probe_Ret(2, UnitUseItemPoint(probe_u[2], probe_it[2], 0.0, 2048.0))
    call Probe_Ret(3, UnitUseItem(probe_u[3], probe_it[3]))
    call Preload("PROBE fgun-instant order-now=" + I2S(GetUnitCurrentOrder(probe_u[3])))
    call TimerStart(CreateTimer(), 2.0, false, function Probe_After)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Probe_Hero("hslv-instant-hurt", 'hslv', 100.0)
    call Probe_Hero("wlsd-instant-hurt", 'wlsd', 100.0)
    call Probe_Hero("stwp-point", 'stwp', 0.0)
    call Probe_Hero("fgun-instant", 'fgun', 0.0)
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Use)
endfunction

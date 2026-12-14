// #1525, continued from unit-use-item.j: more point-target items and target forms, at midnight. One Paladin of Player 0
// per case, 384 apart, holding its item from map start. At 0.5 s every case calls its native ("PROBE <case>
// ret=<bool>"); at 2.5 s it logs the item's charges, whether the hero still has it, the hero's life and whether the
// case's target point (y = 2048, out of the heroes' sight) is visible ("PROBE <case> after ...").
// globals
//     unit array probe_u
//     item array probe_it
//     string array probe_name
//     integer probe_n = 0
// endglobals

function Probe_X takes integer n returns real
    return -2688.0 + 384.0 * n
endfunction

function Probe_Hero takes string name, integer itemid, real life returns integer
    local integer n = probe_n
    set probe_u[n] = CreateUnit(Player(0), 'Hpal', Probe_X(n), 0.0, 270.0)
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
    local string vis
    loop
        exitwhen n >= probe_n
        set has = "false"
        set vis = "false"
        if UnitHasItem(probe_u[n], probe_it[n]) then
            set has = "true"
        endif
        if IsVisibleToPlayer(Probe_X(n), 2048.0, Player(0)) then
            set vis = "true"
        endif
        call Preload("PROBE " + probe_name[n] + " after charges=" + I2S(GetItemCharges(probe_it[n])) + " has=" + has + " life=" + I2S(R2I(GetUnitState(probe_u[n], UNIT_STATE_LIFE))) + " vis=" + vis)
        set n = n + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("unit-use-item-more.txt")
endfunction

function Probe_Use takes nothing returns nothing
    local unit foot = CreateUnit(Player(0), 'hfoo', Probe_X(4), -256.0, 90.0)
    call Probe_Ret(0, UnitUseItemPoint(probe_u[0], probe_it[0], Probe_X(0), 2048.0))
    call Probe_Ret(1, UnitUseItemPoint(probe_u[1], probe_it[1], Probe_X(1), 2048.0))
    call Probe_Ret(2, UnitUseItemPoint(probe_u[2], probe_it[2], Probe_X(2), 2048.0))
    call Probe_Ret(3, UnitUseItemPoint(probe_u[3], probe_it[3], 100000.0, 100000.0))
    call Probe_Ret(4, UnitUseItemTarget(probe_u[4], probe_it[4], foot))
    call Probe_Ret(5, UnitUseItem(probe_u[5], probe_it[5]))
    call Probe_Ret(6, UnitUseItemTarget(probe_u[6], probe_it[6], probe_u[6]))
    call Probe_Ret(7, IssuePointOrderById(probe_u[7], 852008, Probe_X(7), 2048.0))
    call Probe_Ret(8, UnitUseItemPoint(probe_u[8], probe_it[8], Probe_X(8), 2048.0))
    call Probe_Ret(9, UnitUseItem(probe_u[9], probe_it[9]))
    call Probe_Ret(10, UnitUseItemTarget(probe_u[10], probe_it[10], probe_u[10]))
    call TimerStart(CreateTimer(), 2.0, false, function Probe_After)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(0.0)
    call SuspendTimeOfDay(true)
    call Probe_Hero("crys-point", 'crys', 0.0)
    call Probe_Hero("infs-point", 'infs', 0.0)
    call Probe_Hero("fgun-point-repeat", 'fgun', 0.0)
    call Probe_Hero("fgun-point-outside", 'fgun', 0.0)
    call Probe_Hero("fgun-unit-target", 'fgun', 0.0)
    call Probe_Hero("crys-instant", 'crys', 0.0)
    call Probe_Hero("phea-unit-target-self", 'phea', 100.0)
    call Probe_Hero("fgun-useslot1-order", 'fgun', 0.0)
    call Probe_Hero("ssil-point", 'ssil', 0.0)
    call Probe_Hero("wlsd-instant", 'wlsd', 0.0)
    call Probe_Hero("fgun-unit-target-self", 'fgun', 0.0)
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Use)
endfunction

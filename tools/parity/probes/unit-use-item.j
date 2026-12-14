// #1525: what UnitUseItem, UnitUseItemPoint and UnitUseItemTarget return, and whether the item was used. One Paladin
// of Player 0 per case, 256 apart; each holds its item from map start unless the case adds it in the same call.
// At 0.5 s every case calls its native ("PROBE <case> ret=<bool>"); at 2 s it logs the item's charges, whether the
// hero still has it and the hero's life ("PROBE <case> after ...").
// globals
//     unit array probe_u
//     item array probe_it
//     string array probe_name
//     integer probe_n = 0
// endglobals

function Probe_Hero takes string name, integer itemid, real life returns integer
    local integer n = probe_n
    set probe_u[n] = CreateUnit(Player(0), 'Hpal', -1536.0 + 256.0 * n, 0.0, 270.0)
    set probe_name[n] = name
    if itemid != 0 then
        set probe_it[n] = UnitAddItemById(probe_u[n], itemid)
    endif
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
        call Preload("PROBE " + probe_name[n] + " after charges=" + I2S(GetItemCharges(probe_it[n])) + " has=" + has + " life=" + I2S(R2I(GetUnitState(probe_u[n], UNIT_STATE_LIFE))))
        set n = n + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("unit-use-item.txt")
endfunction

function Probe_Use takes nothing returns nothing
    local unit wlsd_target = CreateUnit(Player(0), 'hfoo', -1536.0 + 256.0 * 7, -128.0, 90.0)
    set probe_it[0] = UnitAddItemById(probe_u[0], 'fgun')
    call Probe_Ret(0, UnitUseItemPoint(probe_u[0], probe_it[0], 0.0, 1024.0))
    call Probe_Ret(1, UnitUseItemPoint(probe_u[1], probe_it[1], 0.0, 1024.0))
    call Probe_Ret(2, UnitUseItem(probe_u[2], probe_it[2]))
    call Probe_Ret(3, UnitUseItem(probe_u[3], probe_it[3]))
    call Probe_Ret(4, UnitUseItemPoint(probe_u[4], probe_it[4], 0.0, 1024.0))
    call Probe_Ret(5, UnitUseItem(probe_u[5], probe_it[5]))
    call Probe_Ret(6, UnitUseItemTarget(probe_u[6], probe_it[6], wlsd_target))
    call Probe_Ret(7, UnitUseItemPoint(probe_u[7], probe_it[7], -1536.0 + 256.0 * 7, 0.0))
    call TimerStart(CreateTimer(), 1.5, false, function Probe_After)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Probe_Hero("point-added-same-call", 0, 0.0)
    call Probe_Hero("point-held", 'fgun', 0.0)
    call Probe_Hero("instant-hurt", 'phea', 100.0)
    call Probe_Hero("instant-full", 'phea', 0.0)
    call Probe_Hero("instant-as-point", 'phea', 100.0)
    call Probe_Hero("point-as-instant", 'fgun', 0.0)
    call Probe_Hero("unit-target", 'wlsd', 0.0)
    call Probe_Hero("unit-target-as-point", 'wlsd', 0.0)
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Use)
endfunction

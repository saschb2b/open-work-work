// #3000: UnitDropItemPoint walks. Lost Temple's centre creeps are removed first. Player 0's Paladins stand 200 apart,
// each with a Claws of Attack +15; at 1 s a script makes each one drop it:
//   1 1200 north  2 400 north  3 200 north  4 100 north  5 at its own place  6 64 north, SetItemDroppable false
//   7 400 north, paused  8 400 north, dead  9 400 north, on a Farm  10 UnitDropItemTarget at the Paladin 11
//   12 400 north, told to stop at 1.5 s  13 400 north, holding its position  14 a Guard Tower with an inventory, 90
//   south  15 another, 400 north  16 400 north on an attack-move  17 400 north, then a second call for 900 north
// "PROBE call <n> <result> <order right after> item=<x>,<y from the Paladin's first place> held=<0 or 1>",
// "PROBE ev <ms> <n> <event> <order id> at <x>,<y>" for the point, target and drop events, with where the Paladin is,
// "PROBE end <n> <order> held=<0 or 1> hero=<x>,<y> item=<x>,<y>" at 9 s.
// globals
//     unit array di_unit
//     item array di_item
//     real array di_x
//     integer di_ms = 0
// endglobals

constant function Di_Y takes nothing returns real
    return -600.0
endfunction

function Di_N takes unit u returns integer
    return GetUnitUserData(u)
endfunction

function Di_At takes integer n, real x, real y returns string
    return I2S(R2I(x - di_x[n])) + "," + I2S(R2I(y - Di_Y()))
endfunction

function Di_Held takes integer n returns string
    if UnitHasItem(di_unit[n], di_item[n]) then
        return "1"
    endif
    return "0"
endfunction

function Di_Event takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local integer n = Di_N(u)
    local string s = "order"
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_DROP_ITEM then
        set s = "drop"
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_PICKUP_ITEM then
        set s = "pickup"
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "point"
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "target"
    endif
    if di_ms > 750 then
        call Preload("PROBE ev " + I2S(di_ms) + " " + I2S(n) + " " + s + " " + I2S(GetIssuedOrderId()) + " cur=" + I2S(GetUnitCurrentOrder(u)) + " at " + Di_At(n, GetUnitX(u), GetUnitY(u)))
    endif
endfunction

function Di_Call takes integer n returns nothing
    local real d = 400.0
    local boolean b
    if n == 1 then
        set d = 1200.0
    elseif n == 3 then
        set d = 200.0
    elseif n == 4 then
        set d = 100.0
    elseif n == 5 then
        set d = 0.0
    elseif n == 6 then
        set d = 64.0
    endif
    if n == 14 then
        set b = UnitDropItemPoint(di_unit[n], di_item[n], GetUnitX(di_unit[n]), GetUnitY(di_unit[n]) - 90.0)
    elseif n == 10 then
        set b = UnitDropItemTarget(di_unit[n], di_item[n], di_unit[11])
    else
        set b = UnitDropItemPoint(di_unit[n], di_item[n], di_x[n], Di_Y() + d)
    endif
    if n == 17 then
        set b = UnitDropItemPoint(di_unit[n], di_item[n], di_x[n], Di_Y() + 900.0)
    endif
    if b then
        set d = 1.0
    else
        set d = 0.0
    endif
    call Preload("PROBE call " + I2S(n) + " " + I2S(R2I(d)) + " " + I2S(GetUnitCurrentOrder(di_unit[n])) + " item=" + Di_At(n, GetItemX(di_item[n]), GetItemY(di_item[n])) + " held=" + Di_Held(n))
endfunction

function Di_Tick takes nothing returns nothing
    local integer n = 1
    set di_ms = di_ms + 250
    if di_ms == 750 then
        call SetItemDroppable(di_item[6], false)
        call PauseUnit(di_unit[7], true)
        call KillUnit(di_unit[8])
        call IssueImmediateOrder(di_unit[13], "holdposition")
        call IssuePointOrder(di_unit[16], "attack", di_x[16], 1400.0)
    elseif di_ms == 1500 then
        call IssueImmediateOrder(di_unit[12], "stop")
    endif
    if di_ms == 1000 or di_ms == 9000 then
        loop
            exitwhen n > 17
            if di_ms == 1000 and n != 11 then
                call Di_Call(n)
            elseif di_ms == 9000 then
                call Preload("PROBE end " + I2S(n) + " " + I2S(GetUnitCurrentOrder(di_unit[n])) + " held=" + Di_Held(n) + " hero=" + Di_At(n, GetUnitX(di_unit[n]), GetUnitY(di_unit[n])) + " item=" + Di_At(n, GetItemX(di_item[n]), GetItemY(di_item[n])))
            endif
            set n = n + 1
        endloop
    endif
    if di_ms == 9000 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("drop-item-point.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local integer n = 1
    local trigger t = CreateTrigger()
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
    loop
        exitwhen n > 17
        set di_x[n] = -1400.0 + 200.0 * I2R(n)
        if n == 17 then
            set di_x[n] = -1400.0
        endif
        if n == 14 or n == 15 then
            set di_unit[n] = CreateUnit(Player(0), 'hgtw', di_x[n], Di_Y(), 90.0)
            call UnitAddAbility(di_unit[n], 'AInv')
        else
            set di_unit[n] = CreateUnit(Player(0), 'Hpal', di_x[n], Di_Y(), 90.0)
        endif
        call SetUnitUserData(di_unit[n], n)
        set di_item[n] = UnitAddItemById(di_unit[n], 'ratf')
        set n = n + 1
    endloop
    call SetUnitPosition(di_unit[11], di_x[10], Di_Y() + 1200.0)
    call CreateUnit(Player(0), 'hhou', di_x[9], Di_Y() + 400.0, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DROP_ITEM, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_PICKUP_ITEM, null)
    call TriggerAddAction(t, function Di_Event)
    call TimerStart(CreateTimer(), 0.25, true, function Di_Tick)
endfunction

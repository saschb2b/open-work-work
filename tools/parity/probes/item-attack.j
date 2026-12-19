// #3025: units ordered to attack an item. Lost Temple's centre creeps are removed first. Rounds of three pairs 1000
// apart, the unit at y -100 and the Claws of Attack north of it. At 1 s Ia_Order gives the order of the kind, at 3 s
// Ia_Later changes the item of some kinds, each round lasts 9 s.
// "PROBE order <kind> <0/1: the order was taken> <current order id>" at once,
// "PROBE ev <kind> <ms after the order> <order> <item|target|point|none> <y> <x>" for each order event (the point from
// the unit's place), "PROBE at <kind> <ms> <order> <y> <x>" every 0.5 s when it changed,
// "PROBE life <kind> <ms> <item's life x100> <0/1: it exists>" whenever it changes, and
// "PROBE death <kind> <ms> <0/1: GetKillingUnit is the unit>" for the item's death event. The kinds are in Ia_Set.
// globals
//     unit array ia_unit
//     item array ia_item
//     item array ia_near
//     real array ia_x
//     real array ia_y
//     integer array ia_owner
//     integer array ia_id
//     real array ia_far
//     real array ia_life
//     string array ia_seen
//     string array ia_stood
//     trigger ia_death = null
//     integer ia_ms = 0
//     integer ia_first = 1
//     integer ia_n = 0
//     constant integer IA_KINDS = 33
// endglobals

function Ia_Add takes integer owner, integer id, real far, real life returns nothing
    set ia_n = ia_n + 1
    set ia_owner[ia_n] = owner
    set ia_id[ia_n] = id
    set ia_far[ia_n] = far
    set ia_life[ia_n] = life
endfunction

function Ia_Set takes nothing returns nothing
    call Ia_Add(0, 'hfoo', 300.0, 75.0) // 1 to 3: melee, the item whole, weak, beside the unit
    call Ia_Add(0, 'hfoo', 300.0, 20.0)
    call Ia_Add(0, 'hfoo', 60.0, 20.0)
    call Ia_Add(0, 'hrif', 300.0, 30.0) // 4 to 8: ranged
    call Ia_Add(0, 'hmtm', 500.0, 75.0)
    call Ia_Add(0, 'esen', 200.0, 30.0)
    call Ia_Add(0, 'hmpr', 300.0, 30.0)
    call Ia_Add(0, 'ebal', 500.0, 75.0)
    call Ia_Add(0, 'hpea', 200.0, 20.0) // 9 to 12: a Peasant, a Wisp (no weapon), a Gyrocopter (air only), a Chimaera
    call Ia_Add(0, 'ewsp', 200.0, 20.0)
    call Ia_Add(0, 'hgyr', 300.0, 20.0)
    call Ia_Add(0, 'echm', 300.0, 75.0)
    call Ia_Add(0, 'hgtw', 400.0, 30.0) // 13 to 15: a tower in reach and out of reach, a Hero
    call Ia_Add(0, 'hgtw', 900.0, 30.0)
    call Ia_Add(0, 'Hpal', 200.0, 30.0)
    call Ia_Add(0, 'hfoo', 300.0, 30.0) // 16: an invulnerable item
    call Ia_Add(0, 'hfoo', 300.0, 30.0) // 17: a hidden item
    call Ia_Add(1, 'hfoo', 300.0, 30.0) // 18: the computer's
    call Ia_Add(0, 'hfoo', 300.0, 30.0) // 19 and 20: "attackonce" and "smart"
    call Ia_Add(0, 'hfoo', 300.0, 30.0)
    call Ia_Add(0, 'hfoo', 300.0, 75.0) // 21 to 25: at 3 s picked up, removed, made invulnerable, moved, hidden
    call Ia_Add(0, 'hfoo', 300.0, 75.0)
    call Ia_Add(0, 'hfoo', 300.0, 75.0)
    call Ia_Add(0, 'hfoo', 300.0, 75.0)
    call Ia_Add(0, 'hfoo', 300.0, 75.0)
    call Ia_Add(0, 'hmtm', 500.0, 75.0) // 26: "attackground" on the item's place
    call Ia_Add(0, 'hmtm', 150.0, 75.0) // 27: the item inside the minimum range
    call Ia_Add(0, 'hfoo', 300.0, 75.0) // 28: on Hold Position, the item out of reach
    call Ia_Add(0, 'hfoo', 300.0, 75.0) // 29: carried by its Paladin
    call Ia_Add(0, 'Hpal', 200.0, 75.0) // 30: his own, carried
    call Ia_Add(0, 'hfoo', 1500.0, 75.0) // 31: out of sight
    call Ia_Add(0, 'hfoo', 300.0, 20.0) // 32: then Shift: a move behind it
    call Ia_Add(0, 'hfoo', 300.0, 20.0) // 33: a dead item
endfunction

function Ia_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Ia_Where takes integer n, real x, real y returns string
    return " " + I2S(R2I(y - ia_y[n])) + " " + I2S(R2I(x - ia_x[n]))
endfunction

function Ia_Life takes item i returns string
    return I2S(R2I(GetWidgetLife(i) * 100.0 + 0.5)) + " " + Ia_B(GetItemTypeId(i) != 0)
endfunction

function Ia_Event takes nothing returns nothing
    local integer n = 1
    local string s
    loop
        exitwhen n > 3 or ia_unit[n] == GetTriggerUnit()
        set n = n + 1
    endloop
    if n > 3 or ia_ms < 1000 then
        return
    endif
    set s = "PROBE ev " + I2S(ia_first + n - 1) + " " + I2S(ia_ms - 1000) + " " + I2S(GetIssuedOrderId())
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + " point" + Ia_Where(n, GetOrderPointX(), GetOrderPointY())
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        if GetOrderTargetItem() == ia_item[n] then
            set s = s + " item"
        else
            set s = s + " target"
        endif
    else
        set s = s + " none"
    endif
    call Preload(s)
endfunction

function Ia_Death takes nothing returns nothing
    local integer n = 1
    loop
        exitwhen n > 3 or ia_item[n] == GetTriggerWidget()
        set n = n + 1
    endloop
    call Preload("PROBE death " + I2S(ia_first + n - 1) + " " + I2S(ia_ms - 1000) + " " + Ia_B(GetKillingUnit() == ia_unit[n]))
endfunction

function Ia_Make takes nothing returns nothing
    local integer n = 1
    local integer k
    local real x
    loop
        exitwhen n > 3
        set k = ia_first + n - 1
        if ia_unit[n] != null then
            call RemoveUnit(ia_unit[n])
            call RemoveItem(ia_item[n])
            call RemoveItem(ia_near[n])
        endif
        set x = -2250.0 + 1000.0 * I2R(n)
        set ia_unit[n] = CreateUnit(Player(ia_owner[k]), ia_id[k], x, -100.0, 90.0)
        set ia_item[n] = CreateItem('ratf', x, -100.0 + ia_far[k])
        set ia_near[n] = CreateItem('ratf', x + 60.0, -100.0 + ia_far[k])
        call SetWidgetLife(ia_item[n], ia_life[k])
        call TriggerRegisterDeathEvent(ia_death, ia_item[n])
        set ia_seen[n] = ""
        set ia_stood[n] = ""
        set n = n + 1
    endloop
    set ia_ms = 0
endfunction

function Ia_Order takes integer n, integer k returns nothing
    local boolean b
    local unit u = ia_unit[n]
    set ia_x[n] = GetUnitX(u)
    set ia_y[n] = GetUnitY(u)
    if k == 16 then
        call SetItemInvulnerable(ia_item[n], true)
    elseif k == 17 then
        call SetItemVisible(ia_item[n], false)
    elseif k == 28 then
        call IssueImmediateOrder(u, "holdposition")
    elseif k == 29 then
        call UnitAddItem(CreateUnit(Player(0), 'Hpal', ia_x[n] + 300.0, ia_y[n], 90.0), ia_item[n])
    elseif k == 30 then
        call UnitAddItem(u, ia_item[n])
    elseif k == 33 then
        call SetWidgetLife(ia_item[n], 0.0)
    endif
    if k == 19 then
        set b = IssueTargetOrder(u, "attackonce", ia_item[n])
    elseif k == 20 then
        set b = IssueTargetOrder(u, "smart", ia_item[n])
    elseif k == 26 then
        set b = IssuePointOrder(u, "attackground", GetItemX(ia_item[n]), GetItemY(ia_item[n]))
    else
        set b = IssueTargetOrder(u, "attack", ia_item[n])
    endif
    call Preload("PROBE order " + I2S(k) + " " + Ia_B(b) + " " + I2S(GetUnitCurrentOrder(u)))
endfunction

function Ia_Later takes integer n, integer k returns nothing
    if k == 21 then
        call UnitAddItem(CreateUnit(Player(0), 'Hpal', ia_x[n] + 300.0, ia_y[n], 90.0), ia_item[n])
    elseif k == 22 then
        call RemoveItem(ia_item[n])
    elseif k == 23 then
        call SetItemInvulnerable(ia_item[n], true)
    elseif k == 24 then
        call SetItemPosition(ia_item[n], ia_x[n] - 200.0, ia_y[n] + 300.0)
    elseif k == 25 then
        call SetItemVisible(ia_item[n], false)
    endif
endfunction

function Ia_Step takes integer n returns nothing
    local integer k = ia_first + n - 1
    local integer after = ia_ms - 1000
    local string s
    if after == 0 then
        call Ia_Order(n, k)
    elseif after == 2000 then
        call Ia_Later(n, k)
    endif
    if after < 0 then
        return
    endif
    set s = Ia_Life(ia_item[n]) + " " + Ia_Life(ia_near[n])
    if s != ia_seen[n] then
        set ia_seen[n] = s
        call Preload("PROBE life " + I2S(k) + " " + I2S(after) + " " + s)
    endif
    if ModuloInteger(after, 500) == 0 then
        set s = I2S(GetUnitCurrentOrder(ia_unit[n])) + Ia_Where(n, GetUnitX(ia_unit[n]), GetUnitY(ia_unit[n]))
        if s != ia_stood[n] then
            set ia_stood[n] = s
            call Preload("PROBE at " + I2S(k) + " " + I2S(after) + " " + s)
        endif
    endif
endfunction

function Ia_Tick takes nothing returns nothing
    set ia_ms = ia_ms + 50
    call Ia_Step(1)
    call Ia_Step(2)
    call Ia_Step(3)
    if ia_ms == 9000 then
        set ia_first = ia_first + 3
        if ia_first > IA_KINDS then
            call Preload("PROBE done S end")
            call PreloadGenEnd("item-attack.txt")
            call PauseTimer(GetExpiredTimer())
        else
            call Ia_Make()
        endif
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local unit u
    local integer p = 0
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
        exitwhen p > 1
        call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
        set p = p + 1
    endloop
    call TriggerAddAction(t, function Ia_Event)
    set ia_death = CreateTrigger()
    call TriggerAddAction(ia_death, function Ia_Death)
    call Ia_Set()
    call Ia_Make()
    call TimerStart(CreateTimer(), 0.05, true, function Ia_Tick)
endfunction

// #2988 and #3025, the rest of what item-life.j, item-death.j and item-attack.j leave open. Lost Temple's centre creeps
// are removed; every kind has its place at y -100 and starts at 1 s:
// 1 to 3 a Paladin sent by "smart" to a Tome of Strength, a Rune of Lesser Healing and a pile of gold 300 away,
// 4 the same to a dead Claws of Attack, 5 a Guard Tower ordered to attack one 300 away, 6 a Guard Tower ordered to
// attack a paused enemy Footman 900 away, 7 a Footman ordered "attackonce" on one 300 away, 8 UnitDamageTarget on a
// dead item, 9 a dead item in a Paladin's bag dropped by UnitRemoveItem.
// "PROBE order <kind> <taken> <order id>", "PROBE <event> <kind> <ms>" for pick, use, drop and death, "PROBE ev <kind>
// <ms> <order id> <kind of order>", and "PROBE at <kind> <ms> <order id> <life x100> t<type set> v<visible>" whenever it
// changes, until 6 s after.
// globals
//     item array iu_item
//     unit array iu_unit
//     unit iu_foe = null
//     unit iu_prey = null
//     string array iu_last
//     integer iu_ms = 0
//     constant integer IU_KINDS = 9
// endglobals

function Iu_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Iu_Item takes widget w returns integer
    local integer k = 1
    loop
        exitwhen k > IU_KINDS or (iu_item[k] != null and iu_item[k] == w)
        set k = k + 1
    endloop
    return k
endfunction

function Iu_Unit takes unit u returns integer
    local integer k = 1
    loop
        exitwhen k > IU_KINDS or iu_unit[k] == u
        set k = k + 1
    endloop
    return k
endfunction

function Iu_Say takes string what, integer k returns nothing
    call Preload("PROBE " + what + " " + I2S(k) + " " + I2S(iu_ms - 1000))
endfunction

function Iu_Death takes nothing returns nothing
    call Iu_Say("death", Iu_Item(GetTriggerWidget()))
endfunction

function Iu_Event takes nothing returns nothing
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_DROP_ITEM then
        call Iu_Say("drop", Iu_Item(GetManipulatedItem()))
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_USE_ITEM then
        call Iu_Say("use", Iu_Item(GetManipulatedItem()))
    else
        call Iu_Say("pick", Iu_Item(GetManipulatedItem()))
    endif
endfunction

function Iu_Order takes nothing returns nothing
    local string s = "none"
    if iu_ms < 1000 then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "point"
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "target"
    endif
    call Preload("PROBE ev " + I2S(Iu_Unit(GetTriggerUnit())) + " " + I2S(iu_ms - 1000) + " " + I2S(GetIssuedOrderId()) + " " + s)
endfunction

function Iu_Do takes integer k returns nothing
    local boolean b
    if k <= 4 then
        if k == 4 then
            call SetWidgetLife(iu_item[k], 0.0)
        endif
        set b = IssueTargetOrder(iu_unit[k], "smart", iu_item[k])
    elseif k == 5 then
        set b = IssueTargetOrder(iu_unit[k], "attack", iu_item[k])
    elseif k == 6 then
        set b = IssueTargetOrder(iu_unit[k], "attack", iu_foe)
    elseif k == 7 then
        set b = IssueTargetOrder(iu_unit[k], "attackonce", iu_prey)
    elseif k == 8 then
        call SetWidgetLife(iu_item[k], 0.0)
        set b = UnitDamageTarget(iu_unit[k], iu_item[k], 10.0, true, false, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    else
        call SetWidgetLife(iu_item[k], 0.0)
        call UnitAddItem(iu_unit[k], iu_item[k])
        call UnitRemoveItem(iu_unit[k], iu_item[k])
        set b = UnitHasItem(iu_unit[k], iu_item[k])
    endif
    call Preload("PROBE order " + I2S(k) + " " + Iu_B(b) + " " + I2S(GetUnitCurrentOrder(iu_unit[k])))
endfunction

function Iu_Tick takes nothing returns nothing
    local integer k = 1
    local string s
    set iu_ms = iu_ms + 50
    loop
        exitwhen k > IU_KINDS
        if iu_ms == 1000 then
            call Iu_Do(k)
        endif
        if iu_ms >= 1000 then
            set s = I2S(GetUnitCurrentOrder(iu_unit[k])) + " " + I2S(R2I(GetWidgetLife(iu_item[k]) * 100.0 + 0.5)) + " t" + Iu_B(GetItemTypeId(iu_item[k]) != 0) + " v" + Iu_B(IsItemVisible(iu_item[k]))
            if k == 7 then
                set s = s + " " + I2S(R2I(GetWidgetLife(iu_prey)))
            endif
            if s != iu_last[k] then
                set iu_last[k] = s
                call Preload("PROBE at " + I2S(k) + " " + I2S(iu_ms - 1000) + " " + s)
            endif
        endif
        set k = k + 1
    endloop
    if iu_ms == 7000 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("item-use-death.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Iu_Place takes integer k, integer unitid, integer itemid, real x, real y returns nothing
    set iu_unit[k] = CreateUnit(Player(0), unitid, x, y, 90.0)
    if itemid != 0 then
        set iu_item[k] = CreateItem(itemid, x, y + 300.0)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local trigger o = CreateTrigger()
    local trigger d = CreateTrigger()
    local unit u
    local integer k = 1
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
    call Iu_Place(1, 'Hpal', 'tstr', -1250.0, -300.0)
    call Iu_Place(2, 'Hpal', 'rhe1', -1000.0, -300.0)
    call Iu_Place(3, 'Hpal', 'gold', -750.0, -300.0)
    call Iu_Place(4, 'Hpal', 'ratf', -500.0, -300.0)
    call Iu_Place(5, 'hgtw', 'ratf', -192.0, -320.0)
    call Iu_Place(6, 'hgtw', 0, 128.0, -320.0)
    set iu_foe = CreateUnit(Player(1), 'hfoo', 128.0, 580.0, 270.0)
    call PauseUnit(iu_foe, true)
    call Iu_Place(7, 'hfoo', 0, 450.0, -300.0)
    set iu_prey = CreateUnit(Player(0), 'hfoo', 450.0, 0.0, 270.0)
    call PauseUnit(iu_prey, true)
    call Iu_Place(8, 'hfoo', 'ratf', 700.0, -300.0)
    call Iu_Place(9, 'Hpal', 'ratf', 950.0, -300.0)
    loop
        exitwhen k > IU_KINDS
        if iu_item[k] != null then
            call TriggerRegisterDeathEvent(d, iu_item[k])
        endif
        set iu_last[k] = ""
        set k = k + 1
    endloop
    call TriggerAddAction(d, function Iu_Death)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DROP_ITEM, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_PICKUP_ITEM, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_USE_ITEM, null)
    call TriggerAddAction(t, function Iu_Event)
    call TriggerRegisterPlayerUnitEvent(o, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(o, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(o, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(o, function Iu_Order)
    call TimerStart(CreateTimer(), 0.05, true, function Iu_Tick)
endfunction

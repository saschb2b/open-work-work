// #2988, what follows an item's death and which calls raise its death event. Lost Temple, items of user 0 at y -100 and
// 100, one per kind of Id_Do, each done at 1 s. "PROBE death|drop|use|pick <kind> <ms>" for the events and
// "PROBE <kind> <ms> <what> <life x100> t<type set> v<visible> h<a Paladin has it> e<EnumItemsInRect finds it>" when a
// state changes, until 60 s after. "PROBE unit <what> <life x100>": SetWidgetLife and SetUnitState past a Footman's
// hit points.
// globals
//     item array id_item
//     string array id_last
//     boolean array id_found
//     unit id_pal = null
//     unit id_far = null
//     unit id_bag = null
//     integer id_ms = 0
//     constant integer ID_KINDS = 16
// endglobals

function Id_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Id_Index takes widget w returns integer
    local integer k = 1
    loop
        exitwhen k > ID_KINDS
        if id_item[k] == w then
            return k
        endif
        set k = k + 1
    endloop
    return 0
endfunction

function Id_Found takes nothing returns nothing
    set id_found[Id_Index(GetEnumItem())] = true
endfunction

function Id_State takes integer k returns string
    local boolean has = UnitHasItem(id_pal, id_item[k]) or UnitHasItem(id_far, id_item[k]) or UnitHasItem(id_bag, id_item[k])
    return I2S(R2I(GetWidgetLife(id_item[k]) * 100.0 + 0.5)) + " t" + Id_B(GetItemTypeId(id_item[k]) != 0) + " v" + Id_B(IsItemVisible(id_item[k])) + " h" + Id_B(has) + " e" + Id_B(id_found[k])
endfunction

function Id_Say takes string what returns nothing
    call Preload("PROBE " + what + " " + I2S(id_ms))
endfunction

function Id_Death takes nothing returns nothing
    local integer k = Id_Index(GetTriggerWidget())
    call Id_Say("death " + I2S(k) + " t" + Id_B(GetItemTypeId(id_item[k]) != 0) + " " + I2S(R2I(GetWidgetLife(id_item[k]) * 100.0 + 0.5)))
endfunction

function Id_Event takes nothing returns nothing
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_DROP_ITEM then
        call Id_Say("drop " + I2S(Id_Index(GetManipulatedItem())))
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_USE_ITEM then
        call Id_Say("use " + I2S(Id_Index(GetManipulatedItem())))
    else
        call Id_Say("pick " + I2S(Id_Index(GetManipulatedItem())))
    endif
endfunction

function Id_Do takes integer k returns nothing
    if k == 1 or k == 2 then
        call SetWidgetLife(id_item[k], 0.0) // 1: left alone, 2: killed again and revived twice (Id_Later)
    elseif k == 3 then
        call UnitAddItem(id_bag, id_item[k]) // 3: RemoveItem on a carried one
        call RemoveItem(id_item[k])
    elseif k == 4 then
        call UnitAddItem(id_bag, id_item[k]) // 4: the last charge of a potion
        call SetUnitState(id_bag, UNIT_STATE_LIFE, 100.0)
        call UnitUseItem(id_bag, id_item[k])
    elseif k == 5 then
        call UnitAddItem(id_bag, id_item[k]) // 5: a tome
    elseif k == 6 then
        call SetWidgetLife(id_item[k], 0.0) // 6: dead, ordered to be picked up
        call IssueTargetOrder(id_pal, "smart", id_item[k])
    elseif k == 7 then
        call UnitAddItem(id_far, id_item[k]) // 7: its carrier is removed
        call RemoveUnit(id_far)
    elseif k == 8 then
        call SetWidgetLife(id_item[k], 0.5) // 8 to 10: about the life a unit dies at
    elseif k == 9 then
        call SetWidgetLife(id_item[k], 0.41)
    elseif k == 10 then
        call SetWidgetLife(id_item[k], 0.4)
    elseif k == 11 then
        call SetItemVisible(id_item[k], false) // 11: dead while hidden
        call SetWidgetLife(id_item[k], 0.0)
    elseif k == 12 then
        call SetWidgetLife(id_item[k], 0.0) // 12: dead, then RemoveItem
        call RemoveItem(id_item[k])
    elseif k == 13 then
        call SetWidgetLife(id_item[k], 0.0) // 13: dead, then moved
        call SetItemPosition(id_item[k], 750.0, 400.0)
    elseif k == 14 then
        call UnitDamageTarget(id_bag, id_item[k], 74.7, true, false, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS) // 14: 0.3 left
    elseif k == 15 then
        call UnitDamageTarget(id_bag, id_item[k], 74.5, true, false, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS) // 15: 0.5 left
    elseif k == 16 then
        call UnitDamageTarget(id_bag, id_item[k], 0.4, true, false, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS) // 16: a small hit
    endif
endfunction

function Id_Later takes nothing returns nothing
    if id_ms == 3000 then
        call SetWidgetLife(id_item[2], 0.0)
        call Id_Say("again")
    elseif id_ms == 4000 then
        call SetWidgetLife(id_item[2], 50.0)
        call Id_Say("revived")
    elseif id_ms == 5000 then
        call SetWidgetLife(id_item[2], 0.0)
        call Id_Say("killed")
    endif
endfunction

function Id_Row takes integer k returns nothing
    set id_last[k] = Id_State(k)
    call Preload("PROBE " + I2S(k) + " " + I2S(id_ms) + " " + id_last[k])
endfunction

function Id_Tick takes nothing returns nothing
    local integer k = 1
    local rect r = Rect(-2000.0, -800.0, 2000.0, 800.0)
    set id_ms = id_ms + 50
    call Id_Later()
    loop
        exitwhen k > ID_KINDS
        set id_found[k] = false
        set k = k + 1
    endloop
    call EnumItemsInRect(r, null, function Id_Found)
    call RemoveRect(r)
    set k = 1
    loop
        exitwhen k > ID_KINDS
        if id_ms == 1000 then
            call Id_Do(k)
            call Id_Row(k)
        elseif Id_State(k) != id_last[k] then
            call Id_Row(k)
        endif
        set k = k + 1
    endloop
    if id_ms == 61000 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("item-death.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Id_Unit takes nothing returns nothing
    local unit u = CreateUnit(Player(0), 'hfoo', -1250.0, -600.0, 0.0)
    call SetWidgetLife(u, 900.0)
    call Preload("PROBE unit widget " + I2S(R2I(GetWidgetLife(u) * 100.0 + 0.5)))
    call SetWidgetLife(u, 100.0)
    call SetUnitState(u, UNIT_STATE_LIFE, 900.0)
    call Preload("PROBE unit state " + I2S(R2I(GetWidgetLife(u) * 100.0 + 0.5)))
    call RemoveUnit(u)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local trigger e = CreateTrigger()
    local unit u
    local integer k = 1
    local integer id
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
    call Id_Unit()
    set id_pal = CreateUnit(Player(0), 'Hpal', -250.0, -500.0, 90.0)
    set id_bag = CreateUnit(Player(0), 'Hpal', 750.0, -600.0, 270.0)
    set id_far = CreateUnit(Player(0), 'Hpal', 750.0, -400.0, 270.0)
    loop
        exitwhen k > ID_KINDS
        set id = 'ratf'
        if k == 4 then
            set id = 'phea'
        elseif k == 5 then
            set id = 'tstr'
        endif
        if k <= 8 then
            set id_item[k] = CreateItem(id, -1450.0 + 200.0 * I2R(k), -100.0)
        else
            set id_item[k] = CreateItem(id, -1450.0 + 200.0 * I2R(k - 8), 100.0)
        endif
        call TriggerRegisterDeathEvent(t, id_item[k])
        set id_last[k] = ""
        set k = k + 1
    endloop
    call TriggerAddAction(t, function Id_Death)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_DROP_ITEM, null)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_PICKUP_ITEM, null)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_USE_ITEM, null)
    call TriggerAddAction(e, function Id_Event)
    call TimerStart(CreateTimer(), 0.05, true, function Id_Tick)
endfunction

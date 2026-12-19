// #2988: the hit points of items. Lost Temple, items of user 0 on the ground at y -100 and y 100, one per kind of Il_Do.
// "PROBE <kind> <ms> <life x100> t<0/1: GetItemTypeId is set> v<0/1: IsItemVisible> h<0/1: the Paladin has it>" when
// any of it differs from the row before, every 0.05 s for 12 s; what Il_Do does happens at 1000 ms, its rows end in
// "now". "PROBE death <kind> <ms> w<0/1: GetTriggerWidget is the item>" is the item's death event, "PROBE drop <kind>
// <ms>" the Paladin's drop event and "PROBE tree <what> <life x100>" a tree for comparison.
// globals
//     item array il_item
//     string array il_last
//     unit il_pal = null
//     unit il_foot = null
//     integer il_ms = 0
//     constant integer IL_KINDS = 26
// endglobals

function Il_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Il_State takes integer k returns string
    return I2S(R2I(GetWidgetLife(il_item[k]) * 100.0 + 0.5)) + " t" + Il_B(GetItemTypeId(il_item[k]) != 0) + " v" + Il_B(IsItemVisible(il_item[k])) + " h" + Il_B(UnitHasItem(il_pal, il_item[k]))
endfunction

function Il_Row takes integer k, string what returns nothing
    set il_last[k] = Il_State(k)
    call Preload("PROBE " + I2S(k) + " " + I2S(il_ms) + " " + il_last[k] + what)
endfunction

function Il_Index takes widget w returns integer
    local integer k = 1
    loop
        exitwhen k > IL_KINDS
        if il_item[k] == w then
            return k
        endif
        set k = k + 1
    endloop
    return 0
endfunction

function Il_Death takes nothing returns nothing
    local integer k = Il_Index(GetTriggerWidget())
    call Preload("PROBE death " + I2S(k) + " " + I2S(il_ms) + " w" + Il_B(k != 0))
endfunction

function Il_Drop takes nothing returns nothing
    call Preload("PROBE drop " + I2S(Il_Index(GetManipulatedItem())) + " " + I2S(il_ms))
endfunction

function Il_Hit takes integer k, real damage, attacktype a, damagetype d returns nothing
    local boolean b = UnitDamageTarget(il_foot, il_item[k], damage, true, false, a, d, WEAPON_TYPE_WHOKNOWS)
    call Preload("PROBE hit " + I2S(k) + " " + Il_B(b))
endfunction

function Il_Do takes integer k returns nothing
    if k == 1 then
        return
    elseif k == 2 then
        call SetWidgetLife(il_item[k], 50.0)
    elseif k == 3 then
        call SetWidgetLife(il_item[k], 200.0)
    elseif k == 4 then
        call SetWidgetLife(il_item[k], 0.0)
    elseif k == 5 then
        call SetWidgetLife(il_item[k], -5.0)
    elseif k == 6 then
        call SetWidgetLife(il_item[k], 0.3)
    elseif k == 7 then
        call Il_Hit(k, 20.0, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL)
    elseif k == 8 then
        call Il_Hit(k, 20.0, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL)
    elseif k == 9 then
        call Il_Hit(k, 20.0, ATTACK_TYPE_PIERCE, DAMAGE_TYPE_NORMAL)
    elseif k == 10 then
        call Il_Hit(k, 20.0, ATTACK_TYPE_SIEGE, DAMAGE_TYPE_NORMAL)
    elseif k == 11 then
        call Il_Hit(k, 20.0, ATTACK_TYPE_MAGIC, DAMAGE_TYPE_NORMAL)
    elseif k == 12 then
        call Il_Hit(k, 20.0, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_NORMAL)
    elseif k == 13 then
        call Il_Hit(k, 20.0, ATTACK_TYPE_HERO, DAMAGE_TYPE_NORMAL)
    elseif k == 14 then
        call Il_Hit(k, 100.0, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL)
    elseif k == 15 then
        call SetItemInvulnerable(il_item[k], true)
        call Il_Hit(k, 20.0, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL)
    elseif k == 16 then
        call UnitDamagePoint(il_foot, 0.0, 60.0, GetItemX(il_item[k]), GetItemY(il_item[k]), 20.0, true, false, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    elseif k == 17 then
        call UnitAddItem(il_pal, il_item[k])
        call Il_Row(k, " add")
        call SetWidgetLife(il_item[k], 30.0)
        call Il_Row(k, " set")
        call UnitRemoveItem(il_pal, il_item[k])
    elseif k == 18 then
        call UnitAddItem(il_pal, il_item[k])
        call Il_Row(k, " add")
        call SetWidgetLife(il_item[k], 0.0)
        call Preload("PROBE slot " + Il_B(UnitItemInSlot(il_pal, 0) == il_item[k]))
    elseif k == 19 then
        call RemoveItem(il_item[k])
    elseif k == 20 then
        call SetItemVisible(il_item[k], false)
        call Il_Row(k, " hide")
        call Il_Hit(k, 20.0, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL)
    elseif k == 21 then
        call SetItemInvulnerable(il_item[k], true)
        call SetWidgetLife(il_item[k], 40.0)
        call Il_Row(k, " set")
        call SetWidgetLife(il_item[k], 0.0)
    elseif k == 22 then
        call UnitAddItem(il_pal, il_item[k])
        call Il_Row(k, " add")
        call Il_Hit(k, 20.0, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL)
        call Il_Row(k, " hit")
        call Il_Hit(k, 100.0, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL)
    elseif k == 23 then
        call SetWidgetLife(il_item[k], 0.0)
        call Il_Row(k, " dead")
        call SetWidgetLife(il_item[k], 50.0)
    elseif k == 24 then
        call SetWidgetLife(il_item[k], 0.0)
        call Il_Row(k, " dead")
        call UnitAddItem(il_pal, il_item[k])
    elseif k == 25 then
        call Il_Hit(k, 20.0, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_FIRE)
    elseif k == 26 then
        call Il_Hit(k, 20.0, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_UNIVERSAL)
    endif
endfunction

function Il_Tick takes nothing returns nothing
    local integer k = 1
    set il_ms = il_ms + 50
    loop
        exitwhen k > IL_KINDS
        if il_ms == 1000 then
            call Il_Do(k)
            call Il_Row(k, " now")
        elseif Il_State(k) != il_last[k] then
            call Il_Row(k, "")
        endif
        set k = k + 1
    endloop
    if il_ms == 13000 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("item-life.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Il_Tree takes nothing returns nothing
    local destructable d = CreateDestructable('LTlt', -1250.0, 500.0, 0.0, 1.0, 0)
    call Preload("PROBE tree fresh " + I2S(R2I(GetWidgetLife(d) * 100.0 + 0.5)))
    call SetWidgetLife(d, 20.0)
    call Preload("PROBE tree set " + I2S(R2I(GetWidgetLife(d) * 100.0 + 0.5)))
    call SetWidgetLife(d, 900.0)
    call Preload("PROBE tree over " + I2S(R2I(GetWidgetLife(d) * 100.0 + 0.5)))
    call KillDestructable(d)
    call Preload("PROBE tree dead " + I2S(R2I(GetWidgetLife(d) * 100.0 + 0.5)))
    call RemoveDestructable(d)
    call Preload("PROBE tree gone " + I2S(R2I(GetWidgetLife(d) * 100.0 + 0.5)))
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local trigger dr = CreateTrigger()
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
    set il_pal = CreateUnit(Player(0), 'Hpal', -250.0, -600.0, 270.0)
    set il_foot = CreateUnit(Player(0), 'hfoo', 750.0, -600.0, 270.0)
    loop
        exitwhen k > IL_KINDS
        if k <= 13 then
            set il_item[k] = CreateItem('ratf', -1450.0 + 200.0 * I2R(k), -100.0)
        else
            set il_item[k] = CreateItem('ratf', -1450.0 + 200.0 * I2R(k - 13), 100.0)
        endif
        call TriggerRegisterDeathEvent(t, il_item[k])
        call Il_Row(k, " fresh")
        set k = k + 1
    endloop
    call TriggerAddAction(t, function Il_Death)
    call TriggerRegisterPlayerUnitEvent(dr, Player(0), EVENT_PLAYER_UNIT_DROP_ITEM, null)
    call TriggerAddAction(dr, function Il_Drop)
    call Il_Tree()
    call TimerStart(CreateTimer(), 0.05, true, function Il_Tick)
endfunction

//===========================================================================
// PROBE: when the trigger of TriggerRegisterDeathEvent runs, and what it reads. One call after another in one function,
// each on a widget of its own. A row says how often the trigger had run when the call returned, then for its last run
// the event id, the life, whether GetTriggerWidget, GetTriggerUnit, GetDyingUnit and GetTriggerDestructable name the
// widget, and whether GetKillingUnit names the unit that dealt the damage. "order" rows have the triggers of all death
// events of one unit. The last row has the counts 1 s later.
//
// globals
//     integer array ran
//     string array read
//     widget array of
//     integer rows = 0
//     unit hitter = null
//     string order = ""
//     destructable again = null
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function B takes boolean b returns string
    if b then
        return "T"
    endif
    return "F"
endfunction

function OnDeath takes nothing returns nothing
    local integer i = 1
    local widget w = GetTriggerWidget()
    local string s
    loop
        exitwhen i > rows
        if of[i] == w then
            set ran[i] = ran[i] + 1
            set s = "id " + I2S(GetHandleId(GetTriggerEventId()))
            set s = s + " life " + I2S(R2I(GetWidgetLife(w)))
            set s = s + " unit " + B(GetTriggerUnit() != null)
            set s = s + " dying " + B(GetDyingUnit() != null)
            set s = s + " tree " + B(GetTriggerDestructable() != null)
            set s = s + " killer " + B(GetKillingUnit() != null) + B(GetKillingUnit() == hitter)
            set read[i] = s
        endif
        set i = i + 1
    endloop
endfunction

function Watch takes widget w returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterDeathEvent(t, w)
    call TriggerAddAction(t, function OnDeath)
    set rows = rows + 1
    set of[rows] = w
    set ran[rows] = 0
    set read[rows] = "nothing"
endfunction

function Row takes string name returns nothing
    call P(name + " ran " + I2S(ran[rows]) + " read " + read[rows])
endfunction

function U takes nothing returns unit
    local unit u = CreateUnit(Player(15), 'hpea', 200.0 * rows - 1500.0, 0.0, 0.0)
    call Watch(u)
    return u
endfunction

function D takes nothing returns destructable
    local destructable d = CreateDestructable('LTlt', 100.0 * rows - 1500.0, 400.0, 0.0, 1.0, 0)
    call Watch(d)
    return d
endfunction

function DLife takes destructable d returns string
    return " life after " + I2S(R2I(GetDestructableLife(d) * 100.0))
endfunction

function LogUnit takes nothing returns nothing
    set order = order + "U" + I2S(GetHandleId(GetTriggerEventId())) + B(GetKillingUnit() == hitter) + " "
endfunction

function LogPlayer takes nothing returns nothing
    set order = order + "P" + I2S(GetHandleId(GetTriggerEventId())) + B(GetKillingUnit() == hitter) + " "
endfunction

function LogWidget takes nothing returns nothing
    set order = order + "W" + I2S(GetHandleId(GetTriggerEventId())) + B(GetKillingUnit() == hitter) + " "
endfunction

function Ordered takes integer way returns unit
    local unit u = CreateUnit(Player(15), 'hpea', 200.0 * way - 1500.0, -800.0, 0.0)
    local trigger w = CreateTrigger()
    local trigger e = CreateTrigger()
    local trigger p = CreateTrigger()
    if way / 2 * 2 == way then
        call TriggerRegisterDeathEvent(w, u)
        call TriggerRegisterUnitEvent(e, u, EVENT_UNIT_DEATH)
        call TriggerRegisterPlayerUnitEvent(p, Player(15), EVENT_PLAYER_UNIT_DEATH, null)
    else
        call TriggerRegisterPlayerUnitEvent(p, Player(15), EVENT_PLAYER_UNIT_DEATH, null)
        call TriggerRegisterUnitEvent(e, u, EVENT_UNIT_DEATH)
        call TriggerRegisterDeathEvent(w, u)
    endif
    call TriggerAddAction(w, function LogWidget)
    call TriggerAddAction(e, function LogUnit)
    call TriggerAddAction(p, function LogPlayer)
    set order = ""
    if way < 2 then
        call KillUnit(u)
    elseif way < 4 then
        call SetWidgetLife(u, 0.0)
    elseif way < 6 then
        call UnitDamageTarget(hitter, u, 9999.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    endif
    call P("order " + I2S(way) + " " + order)
    call DestroyTrigger(w)
    call DestroyTrigger(e)
    call DestroyTrigger(p)
    return u
endfunction

function OnRemove takes nothing returns nothing
    set order = order + "in " + I2S(R2I(GetDestructableLife(again)))
    call RemoveDestructable(again)
    set order = order + " out " + I2S(R2I(GetDestructableLife(again))) + " "
endfunction

function OnRevive takes nothing returns nothing
    set order = order + "in " + I2S(R2I(GetDestructableLife(again)))
    call DestructableRestoreLife(again, 50.0, false)
    set order = order + " out " + I2S(R2I(GetDestructableLife(again))) + " "
endfunction

function Inside takes string name, code action, boolean remove returns nothing
    local trigger t = CreateTrigger()
    set again = CreateDestructable('LTlt', 100.0 * rows - 1500.0, 800.0, 0.0, 1.0, 0)
    call TriggerRegisterDeathEvent(t, again)
    call TriggerAddAction(t, action)
    set order = ""
    if remove then
        call RemoveDestructable(again)
    else
        call KillDestructable(again)
    endif
    call P(name + " " + order + "life after " + I2S(R2I(GetDestructableLife(again))))
    call DestroyTrigger(t)
endfunction

function Units takes nothing returns nothing
    call KillUnit(U())
    call Row("KillUnit")
    call SetWidgetLife(U(), 0.0)
    call Row("SetWidgetLife of a unit")
    call UnitDamageTarget(hitter, U(), 9999.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    call Row("UnitDamageTarget on a unit")
    call Ordered(0)
    call Ordered(1)
    call Ordered(2)
    call Ordered(3)
    call Ordered(4)
    call Ordered(5)
endfunction

function Trees takes nothing returns nothing
    local destructable d = D()
    call KillDestructable(d)
    call Row("KillDestructable" + DLife(d))
    call KillDestructable(d)
    call Row("KillDestructable again" + DLife(d))
    call SetDestructableLife(d, 0.0)
    call Row("SetDestructableLife of the dead" + DLife(d))
    call RemoveDestructable(d)
    call Row("RemoveDestructable of the dead" + DLife(d))
    set d = D()
    call SetWidgetLife(d, 0.0)
    call Row("SetWidgetLife" + DLife(d))
    set d = D()
    call SetDestructableLife(d, 0.0)
    call Row("SetDestructableLife" + DLife(d))
    set d = D()
    call SetDestructableLife(d, 0.3)
    call Row("SetDestructableLife 0.3" + DLife(d))
    set d = D()
    call SetDestructableLife(d, 0.5)
    call Row("SetDestructableLife 0.5" + DLife(d))
    set d = D()
    call SetWidgetLife(d, 0.3)
    call Row("SetWidgetLife 0.3" + DLife(d))
    set d = D()
    call SetDestructableMaxLife(d, 0.0)
    call Row("SetDestructableMaxLife 0" + DLife(d))
    set d = D()
    call UnitDamageTarget(hitter, d, 9999.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    call Row("UnitDamageTarget" + DLife(d))
    set d = D()
    call SetDestructableInvulnerable(d, true)
    call KillDestructable(d)
    call Row("KillDestructable of an invulnerable one" + DLife(d))
    set d = D()
    call RemoveDestructable(d)
    call Row("RemoveDestructable" + DLife(d))
    call RemoveDestructable(d)
    call Row("RemoveDestructable again" + DLife(d))
    set d = D()
    call SetDestructableLife(d, 20.0)
    call RemoveDestructable(d)
    call Row("RemoveDestructable of a hurt one" + DLife(d))
    set d = D()
    call KillDestructable(d)
    call DestructableRestoreLife(d, 50.0, false)
    call KillDestructable(d)
    call Row("KillDestructable of a restored one" + DLife(d))
    set d = CreateDeadDestructable('LTlt', 100.0 * rows - 1500.0, 400.0, 0.0, 1.0, 0)
    call Watch(d)
    call KillDestructable(d)
    call Row("KillDestructable of one made dead" + DLife(d))
    call DestructableRestoreLife(d, 50.0, false)
    call RemoveDestructable(d)
    call Row("RemoveDestructable of one made dead and restored" + DLife(d))
endfunction

function Items takes nothing returns nothing
    local item it = CreateItem('ratf', 200.0 * rows - 1500.0, 1200.0)
    call Watch(it)
    call SetWidgetLife(it, 0.0)
    call Row("SetWidgetLife of an item")
    set it = CreateItem('ratf', 0.0, 1200.0)
    call Watch(it)
    call UnitDamageTarget(hitter, it, 9999.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    call Row("UnitDamageTarget on an item")
    set it = CreateItem('ratf', 200.0, 1200.0)
    call Watch(it)
    call RemoveItem(it)
    call Row("RemoveItem")
endfunction

function Report takes nothing returns nothing
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > rows
        set s = s + " " + I2S(ran[i])
        set i = i + 1
    endloop
    call P("1 s later" + s)
    call Preload("PROBE done S end")
    call PreloadGenEnd("widget-death-event.txt")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set hitter = CreateUnit(Player(15), 'hfoo', 0.0, -400.0, 0.0)
    call ExecuteFunc("Units")
    call ExecuteFunc("Trees")
    call ExecuteFunc("Items")
    call TimerStart(CreateTimer(), 1.00, false, function Report)
endfunction

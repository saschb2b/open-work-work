//===========================================================================
// PROBE: the death events of units, trees and items that the game itself kills, in their order. Each has a trigger for
// its widget event (89), and units one for their player's (20) and their own (53) event as well. An event has the id,
// whether GetKillingUnit names the killer, and whether GetWidgetLife reads 0.
//
// globals
//     string array seen
//     widget array of
//     string array name
//     unit array killer
//     integer rows = 0
//     trigger units = null
//     trigger widgets = null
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

function Log takes widget w returns nothing
    local integer i = 1
    loop
        exitwhen i > rows
        if of[i] == w then
            set seen[i] = seen[i] + " " + I2S(GetHandleId(GetTriggerEventId())) + B(killer[i] != null and GetKillingUnit() == killer[i]) + B(GetWidgetLife(w) <= 0.0)
        endif
        set i = i + 1
    endloop
endfunction

function OnUnit takes nothing returns nothing
    call Log(GetTriggerUnit())
endfunction

function OnWidget takes nothing returns nothing
    call Log(GetTriggerWidget())
endfunction

function Watch takes string s, widget w, unit by returns nothing
    set rows = rows + 1
    set of[rows] = w
    set name[rows] = s
    set killer[rows] = by
    set seen[rows] = ""
    call TriggerRegisterDeathEvent(widgets, w)
endfunction

function WatchUnit takes string s, unit u, unit by returns nothing
    call Watch(s, u, by)
    call TriggerRegisterUnitEvent(units, u, EVENT_UNIT_DEATH)
endfunction

function Report takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > rows
        call P(name[i] + seen[i])
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("death-ways.txt")
endfunction

function Probe_Start takes nothing returns nothing
    local unit a
    local unit b
    local destructable d
    local item it
    call PreloadGenClear()
    call PreloadGenStart()
    set units = CreateTrigger()
    set widgets = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(units, Player(15), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(units, function OnUnit)
    call TriggerAddAction(widgets, function OnWidget)

    set a = CreateUnit(Player(15), 'hpea', -1200.0, 0.0, 0.0)
    call SetWidgetLife(a, 5.0)
    set b = CreateUnit(Player(0), 'hkni', -1050.0, 0.0, 180.0)
    call WatchUnit("a blow", a, b)
    call IssueTargetOrder(b, "attack", a)

    set a = CreateUnit(Player(15), 'hpea', -600.0, 0.0, 0.0)
    call SetWidgetLife(a, 5.0)
    set b = CreateUnit(Player(0), 'nskm', -300.0, 0.0, 180.0)
    call WatchUnit("a missile", a, b)
    call IssueTargetOrder(b, "attack", a)

    set a = CreateUnit(Player(15), 'hpea', 200.0, 0.0, 0.0)
    call SetWidgetLife(a, 5.0)
    set b = CreateUnit(Player(0), 'Hmkg', 400.0, 0.0, 180.0)
    call WatchUnit("Storm Bolt", a, b)
    call SelectHeroSkill(b, 'AHtb')
    call IssueTargetOrder(b, "thunderbolt", a)

    set a = CreateUnit(Player(15), 'hpea', 800.0, 0.0, 0.0)
    call WatchUnit("timed life", a, null)
    call UnitApplyTimedLife(a, 'BTLF', 0.50)

    set a = CreateUnit(Player(15), 'hpea', 1200.0, 0.0, 0.0)
    call WatchUnit("KillUnit", a, null)
    call KillUnit(a)

    set d = CreateDestructable('LTlt', -1200.0, 600.0, 0.0, 1.0, 0)
    call SetDestructableLife(d, 5.0)
    set b = CreateUnit(Player(0), 'hpea', -1300.0, 600.0, 0.0)
    call Watch("a harvested tree", d, b)
    call IssueTargetOrder(b, "harvest", d)

    set d = CreateDestructable('LTlt', -600.0, 600.0, 0.0, 1.0, 0)
    call SetDestructableLife(d, 5.0)
    set b = CreateUnit(Player(0), 'hmtm', -900.0, 600.0, 0.0)
    call Watch("a tree a mortar shot", d, b)
    call IssueTargetOrder(b, "attack", d)

    set d = CreateDestructable('LTlt', 200.0, 600.0, 0.0, 1.0, 0)
    set b = CreateUnit(Player(0), 'Ekee', 500.0, 600.0, 180.0)
    call Watch("Force of Nature", d, b)
    call SelectHeroSkill(b, 'AEfn')
    call IssuePointOrder(b, "forceofnature", 200.0, 600.0)

    set it = CreateItem('ratf', 800.0, 600.0)
    call SetWidgetLife(it, 5.0)
    set b = CreateUnit(Player(0), 'hfoo', 900.0, 600.0, 180.0)
    call Watch("an item a Footman hit", it, b)
    call IssueTargetOrder(b, "attack", it)

    set a = CreateUnit(Player(15), 'hhou', -1200.0, -600.0, 0.0)
    call SetWidgetLife(a, 5.0)
    set b = CreateUnit(Player(0), 'hkni', -1000.0, -600.0, 180.0)
    call WatchUnit("a building", a, b)
    call IssueTargetOrder(b, "attack", a)

    set a = CreateUnit(Player(15), 'Hpal', -600.0, -600.0, 0.0)
    call SetWidgetLife(a, 5.0)
    set b = CreateUnit(Player(0), 'hkni', -450.0, -600.0, 180.0)
    call WatchUnit("a Hero", a, b)
    call IssueTargetOrder(b, "attack", a)

    call TimerStart(CreateTimer(), 12.00, false, function Report)
endfunction

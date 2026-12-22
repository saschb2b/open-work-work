//===========================================================================
// PROBE: the life at which a unit, a tree and an item die, to a ten thousandth: SetWidgetLife and SetDestructableLife
// with lives around the 0.405 of a unit, and hits that leave as little. A row is the life after the call, in ten
// thousandths, and how often the widget's death ran. "Limit" halves the way between a life that kills and one that does
// not twenty times and prints both.
//
// globals
//     integer ran = 0
//     widget w = null
//     unit foe = null
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function OnDeath takes nothing returns nothing
    set ran = ran + 1
endfunction

function New takes integer kind returns nothing
    local trigger t = CreateTrigger()
    if kind == 0 then
        set w = CreateUnit(Player(15), 'hfoo', 300.0, 300.0, 0.0)
    elseif kind == 1 then
        set w = CreateDestructable('LTlt', 500.0, 500.0, 0.0, 1.0, 0)
    else
        set w = CreateItem('ratf', 300.0, 500.0)
    endif
    call TriggerRegisterDeathEvent(t, w)
    call TriggerAddAction(t, function OnDeath)
    set ran = 0
endfunction

function Row takes string s returns nothing
    call P(s + ": " + I2S(R2I(GetWidgetLife(w) * 10000.0 + 0.5)) + " ran " + I2S(ran))
endfunction

function Name takes integer kind returns string
    if kind == 0 then
        return "unit"
    elseif kind == 1 then
        return "tree"
    endif
    return "item"
endfunction

function Try takes real life, string s returns nothing
    local integer kind = 0
    loop
        exitwhen kind > 2
        call New(kind)
        call SetWidgetLife(w, life)
        call Row(Name(kind) + " SetWidgetLife " + s)
        set kind = kind + 1
    endloop
endfunction

function Tree takes real life, string s returns nothing
    local trigger t = CreateTrigger()
    local destructable d = CreateDestructable('LTlt', 500.0, 500.0, 0.0, 1.0, 0)
    set w = d
    call TriggerRegisterDeathEvent(t, w)
    call TriggerAddAction(t, function OnDeath)
    set ran = 0
    call SetDestructableLife(d, life)
    call Row("tree SetDestructableLife " + s)
endfunction

function Hit takes real life, real damage, string s returns nothing
    local integer kind = 0
    loop
        exitwhen kind > 2
        call New(kind)
        call SetWidgetLife(w, life)
        call UnitDamageTarget(foe, w, damage, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, null)
        call Row(Name(kind) + " " + s)
        set kind = kind + 1
    endloop
endfunction

function Limit takes integer kind returns nothing
    local real low = 0.39
    local real high = 0.41
    local real middle
    local integer i = 0
    loop
        exitwhen i >= 20
        set middle = (low + high) * 0.5
        call New(kind)
        call SetWidgetLife(w, middle)
        if ran == 0 then
            set high = middle
        else
            set low = middle
        endif
        set i = i + 1
    endloop
    call P(Name(kind) + " limit: dies at " + R2SW(low, 1, 8) + ", lives with " + R2SW(high, 1, 8))
endfunction

function Late takes nothing returns nothing
    set foe = CreateUnit(Player(0), 'hfoo', 200.0, 300.0, 0.0)
    call Try(0.4, "0.4")
    call Try(0.404, "0.404")
    call Try(0.4049, "0.4049")
    call Try(0.40499, "0.40499")
    call Try(0.405, "0.405")
    call Try(0.40501, "0.40501")
    call Try(0.4051, "0.4051")
    call Try(0.41, "0.41")
    call Tree(0.4, "0.4")
    call Tree(0.4049, "0.4049")
    call Tree(0.405, "0.405")
    call Tree(0.4051, "0.4051")
    call Hit(1.0, 0.6, "1.0 hit for 0.6")
    call Hit(1.0, 0.59, "1.0 hit for 0.59")
    call Hit(10.0, 9.6, "10.0 hit for 9.6")
    call Hit(10.0, 9.59, "10.0 hit for 9.59")
    call Limit(0)
    call Limit(1)
    call Limit(2)
    call Preload("PROBE done S end")
    call PreloadGenEnd("widget-death-limit.txt")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.50, false, function Late)
endfunction

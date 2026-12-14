// #1546: whom a Wand of Lightning Shield's shield hurts. The caster Paladin of Player 0 at (0, 0) uses the wand
// (wlsd, AIls: Area1 160, DataA1 20 a second) on a Player 0 Footman at (256, -128) at 0.5 s. Three more Paladins of
// Player 0 stand at (256, 0), 128 from the Footman, (-256, 0), 528 away, and (406, -128), 150 away. No other item is
// used. Every damage any of them, or any other unit within 800, takes is logged with its source; at 0, 2 and 4 s each
// unit's life and place.
// globals
//     unit array probe_u
//     string array probe_name
//     integer probe_n = 0
//     timer probe_clock = null
// endglobals

function Probe_Unit takes string name, integer id, real x, real y returns unit
    set probe_u[probe_n] = CreateUnit(Player(0), id, x, y, 270.0)
    set probe_name[probe_n] = name
    set probe_n = probe_n + 1
    return probe_u[probe_n - 1]
endfunction

function Probe_Name takes unit u returns string
    local integer n = 0
    loop
        exitwhen n >= probe_n
        if probe_u[n] == u then
            return probe_name[n]
        endif
        set n = n + 1
    endloop
    return GetUnitName(u)
endfunction

function Probe_Damaged takes nothing returns nothing
    call Preload("PROBE dmg t=" + R2SW(TimerGetElapsed(probe_clock), 1, 1) + " " + Probe_Name(GetTriggerUnit()) + " by " + Probe_Name(GetEventDamageSource()) + " amt=" + I2S(R2I(GetEventDamage() + 0.5)))
endfunction

function Probe_State takes string when returns nothing
    local integer n = 0
    loop
        exitwhen n >= probe_n
        call Preload("PROBE " + when + " " + probe_name[n] + " life=" + I2S(R2I(GetWidgetLife(probe_u[n]))) + " x=" + I2S(R2I(GetUnitX(probe_u[n]))) + " y=" + I2S(R2I(GetUnitY(probe_u[n]))))
        set n = n + 1
    endloop
endfunction

function Probe_Two takes nothing returns nothing
    call Probe_State("at2")
endfunction

function Probe_Four takes nothing returns nothing
    call Probe_State("at4")
    call Preload("PROBE done S end")
    call PreloadGenEnd("lightning-shield-area.txt")
endfunction

function Probe_Use takes nothing returns nothing
    local item it = UnitAddItemById(probe_u[0], 'wlsd')
    if UnitUseItemTarget(probe_u[0], it, probe_u[1]) then
        call Preload("PROBE use ret=true")
    else
        call Preload("PROBE use ret=false")
    endif
    call TimerStart(CreateTimer(), 1.5, false, function Probe_Two)
    call TimerStart(CreateTimer(), 3.5, false, function Probe_Four)
endfunction

// Every other unit within 800 of the Footman joins the logged ones, named by its type and number.
function Probe_Near takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRange(g, 256.0, -128.0, 800.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if Probe_Name(u) == GetUnitName(u) then
            set probe_u[probe_n] = u
            set probe_name[probe_n] = GetUnitName(u) + "-" + I2S(probe_n) + "-p" + I2S(GetPlayerId(GetOwningPlayer(u)))
            set probe_n = probe_n + 1
        endif
    endloop
    call DestroyGroup(g)
    call Probe_State("at0")
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer n = 0
    call PreloadGenClear()
    call PreloadGenStart()
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call Probe_Unit("caster-286", 'Hpal', 0.0, 0.0)
    call Probe_Unit("footman", 'hfoo', 256.0, -128.0)
    call Probe_Unit("pal-128", 'Hpal', 256.0, 0.0)
    call Probe_Unit("pal-528", 'Hpal', -256.0, 0.0)
    call Probe_Unit("pal-150", 'Hpal', 406.0, -128.0)
    call Probe_Near()
    loop
        exitwhen n >= probe_n
        call TriggerRegisterUnitEvent(t, probe_u[n], EVENT_UNIT_DAMAGED)
        set n = n + 1
    endloop
    call TriggerAddAction(t, function Probe_Damaged)
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Use)
endfunction

// #1546: whether a Wand of Lightning Shield's shield (AIls: Area1 160, DataA1 20 a second) hurts a sleeping creep, and
// where its reach ends for a Paladin (collision 32). On Lost Temple at the start (night: no melee init sets the clock)
// a Player 0 Footman stands at (221, -44), 100 from the centre camp's sleeping Gnoll Assassin at (121, -44); Player 0
// Paladins at 188 and 196 from it; a Player 0 Paladin uses the wand on the Footman at 0.5 s. Every damage any listed
// unit takes is logged with its source and time; at 2 s and 4 s each unit's life and place.
// globals
//     unit array probe_u
//     string array probe_name
//     integer probe_n = 0
//     timer probe_clock = null
//     real probe_cx = 0.0
//     real probe_cy = 0.0
// endglobals

function Probe_Unit takes string name, player p, integer id, real dist, real deg returns unit
    set probe_u[probe_n] = CreateUnit(p, id, probe_cx + dist * Cos(deg * bj_DEGTORAD), probe_cy + dist * Sin(deg * bj_DEGTORAD), 270.0)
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
    call Preload("PROBE dmg t=" + R2SW(TimerGetElapsed(probe_clock), 1, 2) + " " + Probe_Name(GetTriggerUnit()) + " by " + Probe_Name(GetEventDamageSource()) + " amt=" + I2S(R2I(GetEventDamage() + 0.5)))
endfunction

function Probe_State takes string when returns nothing
    local integer n = 0
    loop
        exitwhen n >= probe_n
        call Preload("PROBE " + when + " " + probe_name[n] + " life=" + I2S(R2I(GetWidgetLife(probe_u[n]))) + " dx=" + I2S(R2I(GetUnitX(probe_u[n]) - probe_cx)) + " dy=" + I2S(R2I(GetUnitY(probe_u[n]) - probe_cy)))
        set n = n + 1
    endloop
endfunction

function Probe_Two takes nothing returns nothing
    call Probe_State("at2")
endfunction

function Probe_Four takes nothing returns nothing
    call Probe_State("at4")
    call Preload("PROBE done S end")
    call PreloadGenEnd("lightning-shield-sleep.txt")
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

// Every other unit within 600 of the Footman, listed once at the start.
function Probe_Near takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRange(g, probe_cx, probe_cy, 600.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if Probe_Name(u) == GetUnitName(u) then
            call Preload("PROBE near " + GetUnitName(u) + " p" + I2S(GetPlayerId(GetOwningPlayer(u))) + " dx=" + I2S(R2I(GetUnitX(u) - probe_cx)) + " dy=" + I2S(R2I(GetUnitY(u) - probe_cy)))
        endif
    endloop
    call DestroyGroup(g)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer n = 0
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    set probe_cx = 221.0
    set probe_cy = -44.0
    call Probe_Unit("caster-420", Player(0), 'Hpal', 420.0, 60.0)
    call Probe_Unit("footman", Player(0), 'hfoo', 0.0, 0.0)
    call Probe_Unit("pal-188", Player(0), 'Hpal', 188.0, 0.0)
    call Probe_Unit("pal-196", Player(0), 'Hpal', 196.0, 300.0)
    call GroupEnumUnitsInRange(g, 121.0, -44.0, 40.0, null)
    set u = FirstOfGroup(g)
    if u != null then
        set probe_u[probe_n] = u
        set probe_name[probe_n] = "sleeper-" + GetUnitName(u) + "-" + I2S(IntegerTertiaryOp(UnitIsSleeping(u), 1, 0))
        set probe_n = probe_n + 1
    endif
    call DestroyGroup(g)
    call Probe_Near()
    call Probe_State("at0")
    loop
        exitwhen n >= probe_n
        call TriggerRegisterUnitEvent(t, probe_u[n], EVENT_UNIT_DAMAGED)
        set n = n + 1
    endloop
    call TriggerAddAction(t, function Probe_Damaged)
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Use)
endfunction

// #1546: where a Wand of Lightning Shield's shield (AIls: Area1 160, DataA1 20 a second) stops, and whom it hurts. At
// Player 0's start, south of it by 700, a Player 0 Paladin uses the wand on a Player 0 Footman at 0.5 s. Around the
// Footman stand Player 0 Paladins at 150, 155, 158, 162 and 170 (centre to centre), and a Neutral Hostile Gnoll
// Assassin made by the script at 150. Every damage any listed unit takes is logged with its source and time; at 2 s
// and 4 s each unit's life and place; every unit within 600 at the start.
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
    call PreloadGenEnd("lightning-shield-reach.txt")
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
    call PreloadGenClear()
    call PreloadGenStart()
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    set probe_cx = GetStartLocationX(0)
    set probe_cy = GetStartLocationY(0) - 700.0
    call Probe_Unit("caster-400", Player(0), 'Hpal', 400.0, 180.0)
    call Probe_Unit("footman", Player(0), 'hfoo', 0.0, 0.0)
    call Probe_Unit("pal-150", Player(0), 'Hpal', 150.0, 0.0)
    call Probe_Unit("pal-155", Player(0), 'Hpal', 155.0, 72.0)
    call Probe_Unit("pal-158", Player(0), 'Hpal', 158.0, 144.0)
    call Probe_Unit("pal-162", Player(0), 'Hpal', 162.0, 216.0)
    call Probe_Unit("pal-170", Player(0), 'Hpal', 170.0, 288.0)
    call Probe_Unit("gnoll-150", Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngna', 150.0, 252.0)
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

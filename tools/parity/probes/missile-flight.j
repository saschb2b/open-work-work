// PROBE (issue #1538): how long a ranged attack's missile flies. Four ranged units of player 0, each facing east at a
// paused Neutral Hostile Footman created straight ahead at the order (so nothing acquired it before), 150 away in one
// row and 450 in the next, ordered to attack it at once:
// Dark Ranger (Missilespeed 900, launch 0,0,60, dmgpt1 0.7), Firelord (1200, launch -12,100,130, dmgpt1 0.5),
// Priestess of the Moon (900, launch 0,0,100, dmgpt1 0.3) and Archer (900).
// Logged per row: "NAME@D swing T" (EVENT_PLAYER_UNIT_ATTACKED, the swing's start) and "NAME@D hit T"
// (EVENT_UNIT_DAMAGED), T in hundredths of a second since the order, for 5 s. Swing to hit, less the damage point,
// is the flight; the two rows of a unit differ by the flight over 300 more units.
// Run: tools/oww.py parity tools/parity/probes/missile-flight.j --record
// globals
//     unit array mf_shooter
//     unit array mf_foe
//     string array mf_name
//     real array mf_distance
//     timer mf_clock = null
//     trigger mf_hit = null
// endglobals

function Mf_Time takes nothing returns string
    return I2S(R2I(TimerGetElapsed(mf_clock) * 100.0 + 0.5))
endfunction

function Mf_OnSwing takes nothing returns nothing
    local unit u = GetTriggerUnit()
    if GetUnitTypeId(u) == 'hfoo' then
        call Preload("PROBE " + mf_name[GetUnitUserData(u)] + " swing " + Mf_Time())
    endif
    set u = null
endfunction

function Mf_OnHit takes nothing returns nothing
    call Preload("PROBE " + mf_name[GetUnitUserData(GetTriggerUnit())] + " hit " + Mf_Time())
endfunction

function Mf_End takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 7
        call RemoveUnit(mf_shooter[i])
        call RemoveUnit(mf_foe[i])
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("missile-flight.txt")
endfunction

function Mf_Go takes nothing returns nothing
    local integer i = 0
    local trigger t = CreateTrigger()
    set mf_hit = CreateTrigger()
    call TriggerAddAction(mf_hit, function Mf_OnHit)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function Mf_OnSwing)
    call TimerStart(mf_clock, 1000.0, false, null)
    loop
        exitwhen i > 7
        set mf_foe[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', GetUnitX(mf_shooter[i]) + mf_distance[i], GetUnitY(mf_shooter[i]), 180.0)
        call SetUnitUserData(mf_foe[i], i)
        call PauseUnit(mf_foe[i], true)
        call TriggerRegisterUnitEvent(mf_hit, mf_foe[i], EVENT_UNIT_DAMAGED)
        call IssueTargetOrder(mf_shooter[i], "attack", mf_foe[i])
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 5.0, false, function Mf_End)
endfunction

function Mf_Row takes integer i, integer id, string name, real distance returns nothing
    local real y = -3480.0 + 200.0 * i
    set mf_shooter[i] = CreateUnit(Player(0), id, -3700.0, y, 0.0)
    set mf_distance[i] = distance
    set mf_name[i] = name + "@" + I2S(R2I(distance))
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set mf_clock = CreateTimer()
    call Mf_Row(0, 'Nbrn', "ranger", 150.0)
    call Mf_Row(1, 'Nbrn', "ranger", 450.0)
    call Mf_Row(2, 'Nfir', "firelord", 150.0)
    call Mf_Row(3, 'Nfir', "firelord", 450.0)
    call Mf_Row(4, 'Emoo', "priestess", 150.0)
    call Mf_Row(5, 'Emoo', "priestess", 450.0)
    call Mf_Row(6, 'earc', "archer", 150.0)
    call Mf_Row(7, 'earc', "archer", 450.0)
    call TimerStart(CreateTimer(), 1.0, false, function Mf_Go)
endfunction

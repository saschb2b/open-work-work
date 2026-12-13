//===========================================================================
// PROBE (issue #811): the period floor and the order of expiries within 1.29.2's game step. Over 1 s it counts the
// expiries of periodic timers of 0.00005, 0.0001, 0.0005 and 0.001 s, and logs the first twelve expiries of a 0.05 s
// and a 0.03 s periodic timer (started in that order) with a long reference timer's TimerGetElapsed. Result
// timer-subframe2.txt, lines "PR ...". docs/games/warcraft-3/jass-timers.md#periods-shorter-than-a-frame has the
// commands.
//===========================================================================
globals
    timer ref = null
    integer array c
    string order = ""
    integer orders = 0
endglobals

function Tn takes integer i returns nothing
    set c[i] = c[i] + 1
endfunction
function T1 takes nothing returns nothing
    call Tn(1)
endfunction
function T2 takes nothing returns nothing
    call Tn(2)
endfunction
function T3 takes nothing returns nothing
    call Tn(3)
endfunction
function T4 takes nothing returns nothing
    call Tn(4)
endfunction
function TA takes nothing returns nothing
    if orders < 12 then
        set order = order + "a" + R2SW(TimerGetElapsed(ref), 1, 4) + " "
        set orders = orders + 1
    endif
endfunction
function TB takes nothing returns nothing
    if orders < 12 then
        set order = order + "b" + R2SW(TimerGetElapsed(ref), 1, 4) + " "
        set orders = orders + 1
    endif
endfunction

function Report takes nothing returns nothing
    call Preload("PR p00005=" + I2S(c[1]) + " p0001=" + I2S(c[2]) + " p0005=" + I2S(c[3]) + " p001=" + I2S(c[4]) + " t=" + R2S(TimerGetElapsed(ref)))
    call Preload("PR order " + order)
    call PreloadGenEnd("timer-subframe2.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    set c[1] = 0
    set c[2] = 0
    set c[3] = 0
    set c[4] = 0
    set ref = CreateTimer()
    call TimerStart(ref, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.00005, true, function T1)
    call TimerStart(CreateTimer(), 0.0001, true, function T2)
    call TimerStart(CreateTimer(), 0.0005, true, function T3)
    call TimerStart(CreateTimer(), 0.001, true, function T4)
    call TimerStart(CreateTimer(), 0.05, true, function TB)
    call TimerStart(CreateTimer(), 0.03, true, function TA)
    call TimerStart(CreateTimer(), 1.0, false, function Report)
endfunction
function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction

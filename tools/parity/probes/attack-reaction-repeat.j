//===========================================================================
// PROBE (issue #1511): is the wait before an Attack order's swing a grid or a draw? 6 Footmen face a paused Neutral
// Passive Peasant 80 east. Footman i is ordered to attack it at 1 + 0.27 i + 1.613 r s, 13 times, and told to stop
// at each swing. Line: "PROBE <absolute t> swing <i> <t since order>", to swingphase.txt at 21.5 s. With "smart" for
// "attack" and the Peasants Neutral Aggressive it measures a right-click (keep the first swing after each order:
// the stopped Footmen acquire the Peasants again). Pack it as it is into a flat map maptool -newmap made; the
// results are in docs/games/warcraft-3/attack-reaction-delay.md.
//===========================================================================
globals
    unit array atk
    unit array tgt
    real array t0
    timer clock = null
    integer n = 0
endglobals

function Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Swing takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        if GetAttacker() == atk[i] then
            call Log(R2S(TimerGetElapsed(clock)) + " swing " + I2S(i) + " " + R2S(TimerGetElapsed(clock) - t0[i]))
            call IssueImmediateOrder(atk[i], "stop")
        endif
        set i = i + 1
    endloop
endfunction

function Order takes integer i returns nothing
    set t0[i] = TimerGetElapsed(clock)
    call IssueTargetOrder(atk[i], "attack", tgt[i])
endfunction
function G0 takes nothing returns nothing
    call Order(0)
endfunction
function G1 takes nothing returns nothing
    call Order(1)
endfunction
function G2 takes nothing returns nothing
    call Order(2)
endfunction
function G3 takes nothing returns nothing
    call Order(3)
endfunction
function G4 takes nothing returns nothing
    call Order(4)
endfunction
function G5 takes nothing returns nothing
    call Order(5)
endfunction
function S0 takes nothing returns nothing
    call TimerStart(CreateTimer(), 1.613, true, function G0)
    call G0()
endfunction
function S1 takes nothing returns nothing
    call TimerStart(CreateTimer(), 1.613, true, function G1)
    call G1()
endfunction
function S2 takes nothing returns nothing
    call TimerStart(CreateTimer(), 1.613, true, function G2)
    call G2()
endfunction
function S3 takes nothing returns nothing
    call TimerStart(CreateTimer(), 1.613, true, function G3)
    call G3()
endfunction
function S4 takes nothing returns nothing
    call TimerStart(CreateTimer(), 1.613, true, function G4)
    call G4()
endfunction
function S5 takes nothing returns nothing
    call TimerStart(CreateTimer(), 1.613, true, function G5)
    call G5()
endfunction

function Done takes nothing returns nothing
    call PreloadGenEnd("swingphase.txt")
endfunction

function Add takes nothing returns nothing
    set atk[n] = CreateUnit(Player(0), 'hfoo', -1500. + 500. * n, 0., 0)
    set tgt[n] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'hpea', -1420. + 500. * n, 0., 0)
    call PauseUnit(tgt[n], true)
    set n = n + 1
endfunction

function main takes nothing returns nothing
    local trigger t = CreateTrigger()
    call InitBlizzard()
    set clock = CreateTimer()
    call TimerStart(clock, 100.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call Add()
    call Add()
    call Add()
    call Add()
    call Add()
    call Add()
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_PASSIVE), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function Swing)
    call TimerStart(CreateTimer(), 1.0, false, function S0)
    call TimerStart(CreateTimer(), 1.27, false, function S1)
    call TimerStart(CreateTimer(), 1.54, false, function S2)
    call TimerStart(CreateTimer(), 1.81, false, function S3)
    call TimerStart(CreateTimer(), 2.08, false, function S4)
    call TimerStart(CreateTimer(), 2.35, false, function S5)
    call TimerStart(CreateTimer(), 21.5, false, function Done)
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

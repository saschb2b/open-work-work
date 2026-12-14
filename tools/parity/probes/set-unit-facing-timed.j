//===========================================================================
// PROBE (issue #1568): how far SetUnitFacingTimed turns. 63 Footmen facing east (0) get SetUnitFacingTimed to 90, 180
// or 270 over 0.25 to 3.0 s, in three groups called at 1.00, 1.01 and 1.02 s (three phases of the 0.03 s update).
// GetUnitFacing is logged 1.5 s after each turn's duration: "PROBE <group> <angle> <duration> <facing>", to
// setfacingtimed.txt at 7 s. Pack it as it is into a flat map maptool -newmap made; the results are in
// docs/games/warcraft-3/unit-facing.md.
//===========================================================================
globals
    unit array u
    real array ang
    real array dur
    integer array grp
    real array due
    boolean array done
    integer n = 0
    timer clock = null
endglobals

function Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Turn takes integer g returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        if grp[i] == g then
            call SetUnitFacingTimed(u[i], ang[i], dur[i])
            set due[i] = TimerGetElapsed(clock) + dur[i] + 1.5
        endif
        set i = i + 1
    endloop
endfunction
function G0 takes nothing returns nothing
    call Turn(0)
endfunction
function G1 takes nothing returns nothing
    call Turn(1)
endfunction
function G2 takes nothing returns nothing
    call Turn(2)
endfunction

function Sample takes nothing returns nothing
    local integer i = 0
    local real t = TimerGetElapsed(clock)
    loop
        exitwhen i >= n
        if not done[i] and due[i] > 0. and t >= due[i] then
            set done[i] = true
            call Log(I2S(grp[i]) + " " + R2S(ang[i]) + " " + R2S(dur[i]) + " " + R2S(GetUnitFacing(u[i])))
        endif
        set i = i + 1
    endloop
endfunction

function Done takes nothing returns nothing
    call PreloadGenEnd("setfacingtimed.txt")
endfunction

function Add takes integer g, real a, real d returns nothing
    set u[n] = CreateUnit(Player(0), 'hfoo', -3200. + 400. * ModuloInteger(n, 16), -2400. + 400. * (n / 16), 0)
    set grp[n] = g
    set ang[n] = a
    set dur[n] = d
    set due[n] = -1.
    set done[n] = false
    set n = n + 1
endfunction

function AddGroup takes integer g returns nothing
    local integer a = 0
    loop
        exitwhen a >= 3
        call Add(g, 90. * (a + 1), 0.25)
        call Add(g, 90. * (a + 1), 0.5)
        call Add(g, 90. * (a + 1), 0.75)
        call Add(g, 90. * (a + 1), 1.0)
        call Add(g, 90. * (a + 1), 1.5)
        call Add(g, 90. * (a + 1), 2.0)
        call Add(g, 90. * (a + 1), 3.0)
        set a = a + 1
    endloop
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    set clock = CreateTimer()
    call TimerStart(clock, 100.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call AddGroup(0)
    call AddGroup(1)
    call AddGroup(2)
    call TimerStart(CreateTimer(), 1.0, false, function G0)
    call TimerStart(CreateTimer(), 1.01, false, function G1)
    call TimerStart(CreateTimer(), 1.02, false, function G2)
    call TimerStart(CreateTimer(), 0.01, true, function Sample)
    call TimerStart(CreateTimer(), 7.0, false, function Done)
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

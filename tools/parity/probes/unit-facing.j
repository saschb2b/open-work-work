//===========================================================================
// PROBE (issue #1493): how fast does GetUnitFacing follow a turn? 15 units of different turnRate and orientInterp
// (Peasant, Meat Wagon, Sorceress, Shade, Sentry, Grunt, Ghoul, Mortar Team, Gyrocopter, Knight, Dryad, Gryphon
// Rider, Faerie Dragon; a Peasant and a Grunt at -90) stand facing east and are ordered at 1.00 s to a point 1000
// away at 180 degrees. A 0.01 s timer writes "PROBE <t since order> 0 <i> <x> <y> <facing>" for 1.3 s, to
// turnrate.txt at 3 s. Pack it as it is into a flat map maptool -newmap made; the results and the curve they fit are
// in docs/games/warcraft-3/unit-facing.md.
//===========================================================================
globals
    unit array who
    real array ang
    integer array kind
    timer clock = null
    integer phase = 0
    integer ticks = 0
    real t0 = 0.
endglobals

function Log takes string s returns nothing
    call Preload("PROBE " + R2S(TimerGetElapsed(clock) - t0) + " " + s)
endfunction

function Sample takes nothing returns nothing
    local integer i = 0
    local integer u
    loop
        exitwhen i > 14
        set u = phase * 15 + i
        call Log(I2S(phase) + " " + I2S(i) + " " + R2S(GetUnitX(who[u])) + " " + R2S(GetUnitY(who[u])) + " " + R2S(GetUnitFacing(who[u])))
        set i = i + 1
    endloop
    set ticks = ticks + 1
    if ticks > 130 then
        call PauseTimer(GetExpiredTimer())
        call DestroyTimer(GetExpiredTimer())
    endif
endfunction

function Go takes nothing returns nothing
    local integer i = 0
    local integer u
    set t0 = TimerGetElapsed(clock)
    set ticks = 0
    loop
        exitwhen i > 14
        set u = phase * 15 + i
        call IssuePointOrder(who[u], "move", GetUnitX(who[u]) + 1000.0 * Cos(ang[i] * bj_DEGTORAD), GetUnitY(who[u]) + 1000.0 * Sin(ang[i] * bj_DEGTORAD))
        set i = i + 1
    endloop
    call Sample()
    call TimerStart(CreateTimer(), 0.01, true, function Sample)
endfunction

function Go0 takes nothing returns nothing
    set phase = 0
    call Go()
endfunction

function Go1 takes nothing returns nothing
    set phase = 1
    call Go()
endfunction

function Go2 takes nothing returns nothing
    set phase = 2
    call Go()
endfunction

function Done takes nothing returns nothing
    call PreloadGenEnd("turnrate.txt")
endfunction

function Mover takes integer i, integer id, real a returns nothing
    set kind[i] = id
    set ang[i] = a
endfunction

function main takes nothing returns nothing
    local integer p = 0
    local integer i
    local integer u
    call InitBlizzard()
    set clock = CreateTimer()
    call TimerStart(clock, 100.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call Mover(0, 'hpea', 180.)
    call Mover(1, 'umtw', 180.)
    call Mover(2, 'hsor', 180.)
    call Mover(3, 'ushd', 180.)
    call Mover(4, 'esen', 180.)
    call Mover(5, 'ogru', 180.)
    call Mover(6, 'ugho', 180.)
    call Mover(7, 'hmtm', 180.)
    call Mover(8, 'hgyr', 180.)
    call Mover(9, 'hkni', 180.)
    call Mover(10, 'edry', 180.)
    call Mover(11, 'hgry', 180.)
    call Mover(12, 'efdr', 180.)
    call Mover(13, 'hpea', -90.)
    call Mover(14, 'ogru', -90.)
    loop
        exitwhen p > 0
        set i = 0
        loop
            exitwhen i > 14
            set u = p * 13 + i
            set who[u] = CreateUnit(Player(0), kind[i], -1500. + 600. * ModuloInteger(u, 6), 1200. - 700. * (u / 6), 0)
            set i = i + 1
        endloop
        set p = p + 1
    endloop
    call TimerStart(CreateTimer(), 1.00, false, function Go0)
            call TimerStart(CreateTimer(), 3.0, false, function Done)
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

//===========================================================================
// PROBE (issue #1491): when does a lone unit standing still start walking after a move order? 16 Peasants stand facing
// east, 450 apart in rows of 7 from (-1350,1250). Peasant k is ordered alone at 1 + 0.605 k s, which steps the order
// time through the 0.03 s movement update in 0.005 s steps, to a point 1000 away at 0, -61, -90 or 180 degrees
// (k mod 4). A 0.01 s timer writes "PROBE <t since order> <k> 0 <x> <y> <facing>" for 0.55 s, to lonestart.txt at
// 11.5 s. Pack it as it is into a flat map maptool -newmap made; the results are in
// docs/games/warcraft-3/move-start.md.
//===========================================================================
globals
    unit array who
    real array ang
    timer clock = null
    integer phase = 0
    integer cur = 0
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
        exitwhen i > 0
        set u = cur
        call Log(I2S(cur) + " " + I2S(i) + " " + R2S(GetUnitX(who[u])) + " " + R2S(GetUnitY(who[u])) + " " + R2S(GetUnitFacing(who[u])))
        set i = i + 1
    endloop
    set ticks = ticks + 1
    if ticks > 54 then
        call PauseTimer(GetExpiredTimer())
        call DestroyTimer(GetExpiredTimer())
    endif
endfunction

function Go takes nothing returns nothing
    local integer i = 0
    local integer u
    set t0 = TimerGetElapsed(clock)
    set cur = phase
    set ticks = 0
    loop
        exitwhen i > 0
        set u = phase
        call IssuePointOrder(who[u], "move", GetUnitX(who[u]) + 1000.0 * Cos(ang[ModuloInteger(u, 4)] * bj_DEGTORAD), GetUnitY(who[u]) + 1000.0 * Sin(ang[ModuloInteger(u, 4)] * bj_DEGTORAD))
        set i = i + 1
    endloop
    call Sample()
    call TimerStart(CreateTimer(), 0.01, true, function Sample)
endfunction

function GoNext takes nothing returns nothing
    call Go()
    set phase = phase + 1
endfunction

function Done takes nothing returns nothing
    call PreloadGenEnd("lonestart.txt")
endfunction

function Mover takes integer i, real a returns nothing
    set ang[i] = a
endfunction

function main takes nothing returns nothing
    local integer p = 0
    call InitBlizzard()
    set clock = CreateTimer()
    call TimerStart(clock, 100.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call Mover(0, 0.)
    call Mover(1, -61.)
    call Mover(2, -90.)
    call Mover(3, 180.)
    loop
        exitwhen p > 15
        set who[p] = CreateUnit(Player(0), 'hpea', -1350. + 450. * ModuloInteger(p, 7), 1250. - 500. * (p / 7), 0)
        call TimerStart(CreateTimer(), 1.0 + 0.605 * p, false, function GoNext)
        set p = p + 1
    endloop
    call TimerStart(CreateTimer(), 11.5, false, function Done)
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

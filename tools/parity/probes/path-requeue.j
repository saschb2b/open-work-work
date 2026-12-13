//===========================================================================
// PROBE (issue #1228): does a walker that meets a blocker ask for a new path through the shared path budget? A
// Footman walks 2000 north from (-2000,-2400). At 1.0 s a paused Neutral Passive Footman appears 100 in front of it.
// With flood = true, from 0.9 s to 4.0 s every 0.03 s the next per Shades of 400 far to the east get a fresh move
// order up to reach away. burn random draws come first, to show the scene does not depend on the random state.
// Every 0.03 s from 0.9 s to 6 s "RQ t=.. x=.. y=.." gives the walker's place, then "RQ done", to requeue.txt.
// Measured: alone the walker stands 0.09 s before its detour; the floods delay it, but strictly newest first they
// would hold it until 4 s (unit-placement-cells.md, "Path requests").
//===========================================================================
// globals
//     boolean flood = true
//     integer traffic = 400
//     integer per = 20
//     real reach = 600.0
//     integer burn = 0
//     unit rq_walker = null
//     unit array rq_shades
//     integer rq_next = 0
//     real rq_time = 0.0
// endglobals

function RQ_Tick takes nothing returns nothing
    local integer i = 0
    local unit u
    set rq_time = rq_time + 0.03
    if rq_time > 0.985 and rq_time < 1.015 then
        set u = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'hfoo', GetUnitX(rq_walker), GetUnitY(rq_walker) + 100.0, 270.0)
        call PauseUnit(u, true)
    endif
    if flood and rq_time > 0.885 and rq_time < 4.0 then
        loop
            exitwhen i >= per
            set u = rq_shades[rq_next]
            call IssuePointOrder(u, "move", GetUnitX(u) + GetRandomReal(-reach, reach), GetUnitY(u) + GetRandomReal(-reach, reach))
            set rq_next = ModuloInteger(rq_next + 1, traffic)
            set i = i + 1
        endloop
    endif
    if rq_time > 0.885 then
        call Preload("RQ t=" + R2SW(rq_time, 1, 2) + " x=" + R2SW(GetUnitX(rq_walker), 1, 1) + " y=" + R2SW(GetUnitY(rq_walker), 1, 1))
    endif
    if rq_time > 6.0 then
        call PauseTimer(GetExpiredTimer())
        call Preload("RQ done")
        call PreloadGenEnd("requeue.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i >= burn
        call GetRandomInt(0, 1)
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i >= traffic
        set rq_shades[i] = CreateUnit(Player(0), 'ushd', 400.0 + ModuloInteger(i, 20) * 150.0, -3000.0 + (i / 20) * 150.0, 90.0)
        set i = i + 1
    endloop
    set rq_walker = CreateUnit(Player(0), 'hfoo', -2000.0, -2400.0, 90.0)
    call IssuePointOrder(rq_walker, "move", -2000.0, -400.0)
    call TimerStart(CreateTimer(), 0.03, true, function RQ_Tick)
endfunction

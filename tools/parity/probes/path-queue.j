//===========================================================================
// PROBE (issue #969): how long does a walker wait for its first step when many orders are issued at once?
// Splice into the flat map with the Shade's collision 0 (maptool -obj ushd.ucol=0 -obj ushd.uabi=), as for
// zero-collision-crowd.j. n Shades stand 128 apart, 20 to a row from (-2560,-3000), facing north, speed 200, and get
// "move" to dist north of themselves in one loop, in creation order. They never meet. A 0.01 s timer writes
// "PQ i t=.." when Shade i first leaves its spot, then "PQ done" after all moved or 12 s, to pathqueue.txt.
//===========================================================================
// globals
//     integer n = 100
//     real dist = 1200.0
//     unit array pq_units
//     real array pq_x
//     real array pq_y
//     boolean array pq_moved
//     integer pq_left = 0
//     real pq_time = 0.0
// endglobals

function PQ_Tick takes nothing returns nothing
    local integer i = 0
    set pq_time = pq_time + 0.01
    loop
        exitwhen i >= n
        if not pq_moved[i] and (GetUnitX(pq_units[i]) != pq_x[i] or GetUnitY(pq_units[i]) != pq_y[i]) then
            set pq_moved[i] = true
            set pq_left = pq_left - 1
            call Preload("PQ " + I2S(i) + " t=" + R2SW(pq_time, 1, 2))
        endif
        set i = i + 1
    endloop
    if pq_left == 0 or pq_time > 12.0 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PQ done left=" + I2S(pq_left))
        call PreloadGenEnd("pathqueue.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 0
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i >= n
        set u = CreateUnit(Player(0), 'ushd', -2560.0 + ModuloInteger(i, 20) * 128.0, -3000.0 + (i / 20) * 128.0, 90.0)
        call SetUnitMoveSpeed(u, 200.0)
        set pq_units[i] = u
        set pq_x[i] = GetUnitX(u)
        set pq_y[i] = GetUnitY(u)
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i >= n
        call IssuePointOrder(pq_units[i], "move", pq_x[i], pq_y[i] + dist)
        set i = i + 1
    endloop
    set pq_left = n
    call TimerStart(CreateTimer(), 0.01, true, function PQ_Tick)
endfunction

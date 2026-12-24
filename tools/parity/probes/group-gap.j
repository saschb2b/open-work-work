// Group gap: how fast a group that walks by one order gets through a gap in a wall. A computer's army of 21 took 70 s
// between two of its own buildings, and one of 24 Footmen never got through (#3397). Six lanes on an empty map, 1000
// apart and walled off from each other, each with a wall 400 thick whose gap is in the middle. The Footmen stand six
// abreast and 80 apart, 500 before the wall, and every twelve of them get one order to a point 2200 behind it, 1 s in:
//   0  24, gap 128, AImove (a computer's captain gives it)    1  12, gap 96, move       2  12, gap 128, move
//   3  24, gap 128, move                                      4  24, gap 192, move      5  12, gap 128, attack
// Lines: "PROBE <lane> <n> <t>" for the n-th that is through, at t seconds, and after 60 s "PROBE <lane> of <n>".
// Make the map (docs/retail-measurement.md, "A probe map") under build/, then
// `python3 tools/oww.py parity group-gap --stock <its full path> --record`. See docs/games/warcraft-3/formation-movement.md.
// globals
// unit array gap_men
// integer array gap_lane
// integer array gap_through
// integer gap_count = 0
// integer gap_tick = 0
// endglobals

function Gap_Close takes real x0, real y0, real x1, real y1 returns nothing
    local real x = x0 + 16.0
    local real y
    loop
        exitwhen x > x1
        set y = y0 + 16.0
        loop
            exitwhen y > y1
            call SetTerrainPathable(x, y, PATHING_TYPE_WALKABILITY, false)
            set y = y + 32.0
        endloop
        set x = x + 32.0
    endloop
endfunction

// The middle of a lane.
function Gap_Y takes integer lane returns real
    return -2976.0 + 992.0 * lane
endfunction

function Gap_Lane takes integer lane, integer men, real half, integer order returns nothing
    local real y = Gap_Y(lane)
    local integer i = 0
    local group g = CreateGroup()
    call Gap_Close(0.0, y - 480.0, 384.0, y - half)
    call Gap_Close(0.0, y + half, 384.0, y + 480.0)
    call Gap_Close(-1408.0, y + 480.0, 3200.0, y + 512.0)
    loop
        exitwhen i == men
        set gap_men[gap_count] = CreateUnit(Player(0), 'hfoo', -500.0 - 80.0 * (i / 6), y - 200.0 + 80.0 * (i - i / 6 * 6), 0.0)
        set gap_lane[gap_count] = lane
        call GroupAddUnit(g, gap_men[gap_count])
        set gap_count = gap_count + 1
        set i = i + 1
        if i / 12 * 12 == i then
            call GroupPointOrderById(g, order, 2600.0, y)
            call GroupClear(g)
        endif
    endloop
    call DestroyGroup(g)
    set g = null
endfunction

function Gap_Look takes nothing returns nothing
    local integer i = 0
    set gap_tick = gap_tick + 1
    loop
        exitwhen i == gap_count
        if gap_men[i] != null and GetUnitX(gap_men[i]) > 450.0 then
            set gap_through[gap_lane[i]] = gap_through[gap_lane[i]] + 1
            call Preload("PROBE " + I2S(gap_lane[i]) + " " + I2S(gap_through[gap_lane[i]]) + " " + I2S(gap_tick / 10) + "." + I2S(gap_tick - gap_tick / 10 * 10))
            set gap_men[i] = null
        endif
        set i = i + 1
    endloop
    if gap_tick == 600 then
        set i = 0
        loop
            exitwhen i == 6
            call Preload("PROBE " + I2S(i) + " of " + I2S(gap_through[i]))
            set i = i + 1
        endloop
        call Preload("PROBE done S end")
        call PreloadGenEnd("group-gap.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Gap_Go takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call Gap_Close(0.0, -3584.0, 384.0, -3456.0)
    call Gap_Lane(0, 24, 64.0, 851988)
    call Gap_Lane(1, 12, 48.0, 851986)
    call Gap_Lane(2, 12, 64.0, 851986)
    call Gap_Lane(3, 24, 64.0, 851986)
    call Gap_Lane(4, 24, 96.0, 851986)
    call Gap_Lane(5, 12, 64.0, 851983)
    call TimerStart(CreateTimer(), 0.1, true, function Gap_Look)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 1.0, false, function Gap_Go)
endfunction

// #969. Zero-collision Shades stripped of abilities. See unit-placement-cells.md.
// 0..17: nine equal-speed pairs spaced 32..64. 18..41: columns of six along the line of travel at
// 32, 48, 64 or 80 apart. 42..55: an idle unit at x 0 and a walker ordered to x 0, 8, 16, 24 or 32,
// then the first two targets again with Ghost and Locust. COL gives index, decisecond, x, y and order.
// traffic > 0 adds that many Shades 128 apart west of x -1300, after the others; trafficWalks orders each 1200 north
// in the same loop. They never meet the columns, so a change in the columns comes from shared path work.
// globals
// integer traffic = 0
// boolean trafficWalks = true
// unit array walkers
// integer tick = 0
// integer count = 0
// endglobals
function Walker takes real x, real y, real speed, real goal, integer ability returns nothing
    local unit u = CreateUnit(Player(0),'ushd',x,y,0.)
    if ability != 0 then
        call UnitAddAbility(u,ability)
    endif
    call SetUnitMoveSpeed(u,speed)
    if goal != x then
        call IssuePointOrder(u,"move",goal,y)
    endif
    set walkers[count] = u
    set count = count+1
endfunction
function ColumnSample takes nothing returns nothing
    local integer i = 0
    local unit u
    loop
        exitwhen i == count
        set u = walkers[i]
        call Preload("COL " + I2S(i) + " " + I2S(tick) + " " + R2S(GetUnitX(u)) + " " + R2S(GetUnitY(u)) + " " + I2S(GetUnitCurrentOrder(u)))
        set i = i+1
    endloop
    set tick = tick+1
    if tick > 140 then
        call PauseTimer(GetExpiredTimer())
        call PreloadGenEnd("columns.txt")
    endif
endfunction
function Probe_Start takes nothing returns nothing
    local integer i = 0
    local real y
    local integer j
    local integer ability = 0
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i == 9
        set y = 256.*i-2800.
        call Walker(-1024.+32.+4.*i,y,200.,1008.,0)
        call Walker(-1024.,y,200.,1008.,0)
        set i = i+1
    endloop
    set i = 0
    loop
        exitwhen i == 4
        set j = 0
        loop
            exitwhen j == 6
            call Walker(-1024.+(5-j)*(32.+i*16.),-496.+i*384.,200.,1008.,0)
            set j = j+1
        endloop
        set i = i+1
    endloop
    set i = 0
    loop
        exitwhen i == 7
        set y = 1040.+i*256.
        if i == 5 then
            set ability = 'Agho'
        elseif i == 6 then
            set ability = 'Aloc'
        endif
        call Walker(0.,y,200.,0.,ability)
        call Walker(-1024.,y,200.,ModuloInteger(i,5)*8.,ability)
        set i = i+1
    endloop
    set i = 0
    loop
        exitwhen i >= traffic
        set u = CreateUnit(Player(0),'ushd',-3100.+ModuloInteger(i,15)*128.,-2900.+(i/15)*128.,90.)
        call SetUnitMoveSpeed(u,200.)
        if trafficWalks then
            call IssuePointOrder(u,"move",GetUnitX(u),GetUnitY(u)+1200.)
        endif
        set i = i+1
    endloop
    call ColumnSample()
    call TimerStart(CreateTimer(),0.1,true,function ColumnSample)
endfunction

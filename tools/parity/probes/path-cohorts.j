// #1228 and #1608. Flat map, ushd.ucol=0 and ushd.uabi=, route_probe.splice.
// OBS scene decisecond index dx dy. Even scenes have separate goals, odd share (0,0).
// 0-3 log every pile position. 4-7 log the first displacement over one unit.
// Start at scene 4 to run the row alone. Stagger 2/3 by two samples and 6/7 by one.
// globals
// integer scene = 0
// integer tick = 0
// unit array movers
// real array sx
// real array sy
// boolean array moved
// integer count = 10
// endglobals

function Orders takes integer lo, integer hi returns nothing
    loop
        exitwhen lo >= hi
        if ModuloInteger(scene,2) == 1 then
            call IssuePointOrder(movers[lo],"move",0.,0.)
        elseif count == 10 then
            call IssuePointOrder(movers[lo],"move",128.*lo,0.)
        else
            call IssuePointOrder(movers[lo],"move",sx[lo]+1200.,sy[lo]+768.)
        endif
        set lo = lo + 1
    endloop
endfunction

function Setup takes nothing returns nothing
    local integer i = 0
    set tick = 0
    if scene >= 4 then
        set count = 100
    endif
    loop
        exitwhen i >= count
        if count == 10 then
            set movers[i] = CreateUnit(Player(0),'ushd',-2560.,0.,90.)
        else
            set movers[i] = CreateUnit(Player(0),'ushd',-1200.,-3184.+64.*i,0.)
        endif
        call SetUnitMoveSpeed(movers[i],200.)
        set sx[i] = GetUnitX(movers[i])
        set sy[i] = GetUnitY(movers[i])
        set moved[i] = false
        set i = i+1
    endloop
    if scene == 2 or scene == 3 then
        call Orders(0,5)
    elseif scene >= 6 then
        call Orders(0,80)
    else
        call Orders(0,count)
    endif
endfunction

function Sample takes nothing returns nothing
    local integer i = 0
    local real x
    local real y
    set tick = tick+1
    loop
        exitwhen i >= count
        set x = GetUnitX(movers[i])-sx[i]
        set y = GetUnitY(movers[i])-sy[i]
        if count == 10 or (not moved[i] and x*x+y*y > 1.) then
            call Preload("OBS "+I2S(scene)+" "+I2S(tick)+" "+I2S(i)+" "+I2S(R2I(x))+" "+I2S(R2I(y)))
            set moved[i] = true
        endif
        set i = i+1
    endloop
    if tick == 2 and (scene == 2 or scene == 3) then
        call Orders(5,count)
    elseif tick == 1 and scene >= 6 then
        call Orders(80,count)
    endif
    if tick == 12 then
        loop
            exitwhen i == 0
            set i = i-1
            call RemoveUnit(movers[i])
        endloop
        set scene = scene+1
        if scene == 8 then
            call PauseTimer(GetExpiredTimer())
            call PreloadGenEnd("matched.txt")
        else
            call ExecuteFunc("Setup")
        endif
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Setup()
    call TimerStart(CreateTimer(),0.1,true,function Sample)
endfunction

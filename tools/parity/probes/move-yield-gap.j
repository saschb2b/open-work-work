// #969. Flat map, Shade with zero collision and abilities cleared. Each row gives the pair index,
// decisecond, lead and rear x, then both y offsets from the row's south edge. Pairs 0..4 and 5..9
// vary the gap at speeds 150/350 and 150/200, 10..14 walk head on, 15..19 match speeds, 20 walks
// head on at 350. See docs/games/warcraft-3/unit-placement-cells.md.
// globals
// unit array lead
// unit array rear
// integer tick = 0
// endglobals
function YieldSample takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= 21
        call Preload("PROBE " + I2S(i) + " " + I2S(tick) + " " + I2S(R2I(GetUnitX(lead[i]))) + " " + I2S(R2I(GetUnitX(rear[i]))) + " " + I2S(R2I(GetUnitY(lead[i])-i*256.+2560.)) + " " + I2S(R2I(GetUnitY(rear[i])-i*256.+2560.)))
        set i = i+1
    endloop
    set tick = tick+1
    if tick > 65 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("gap.txt")
    endif
endfunction
function Pair takes integer i, real gap, real off, real slow, real fast, boolean opposing returns nothing
    local real y = i*256.-2544.
    local real endX = 2032.
    local real facing = 0.
    if opposing then
        set endX = -2048.
        set facing = 180.
    endif
    set lead[i] = CreateUnit(Player(0),'ushd',gap-1024.,y,facing)
    set rear[i] = CreateUnit(Player(0),'ushd',-1024.,y+off,0.)
    call SetUnitMoveSpeed(lead[i],slow)
    call SetUnitMoveSpeed(rear[i],fast)
    call IssuePointOrder(lead[i],"move",endX,y)
    call IssuePointOrder(rear[i],"move",2032.,y+off)
endfunction
function Probe_Start takes nothing returns nothing
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i >= 5
        call Pair(i,256.+i*8.,0.,150.,350.,false)
        call Pair(i+5,128.+i*8.,0.,150.,200.,false)
        call Pair(i+10,1024.+i*8.,0.,200.,200.,true)
        call Pair(i+15,32.+i*16.,0.,200.,200.,false)
        set i = i+1
    endloop
    call Pair(20,1024.,0.,350.,350.,true)
    call YieldSample()
    call TimerStart(CreateTimer(),0.1,true,function YieldSample)
endfunction

// #2008. Approach the southeast corner directly, then click progressively farther northwest.
// The final click is the requested detector position. Rows give case, half-second ticks, x, y and order.
// globals
// integer dc_i = 0
// integer dc_t = 0
// unit dc_u = null
// real array dc_x
// real array dc_y
// endglobals
function Dc_Tick takes nothing returns nothing
    set dc_t = dc_t + 1
    if dc_t == 1 then
        set dc_u = CreateUnit(Player(0),'hpea',2704.,-1808.,180.)
        call SetUnitMoveSpeed(dc_u,400.)
        call IssuePointOrder(dc_u,"move",dc_x[dc_i],dc_y[dc_i])
    elseif GetUnitCurrentOrder(dc_u) == 0 or dc_t >= 32 then
        call Preload("PROBE " + I2S(dc_i) + " " + I2S(dc_t) + " " + I2S(R2I(GetUnitX(dc_u))) + " " + I2S(R2I(GetUnitY(dc_u))) + " " + I2S(GetUnitCurrentOrder(dc_u)))
        call RemoveUnit(dc_u)
        set dc_t = 0
        set dc_i = dc_i + 1
        if dc_i == 7 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("stand-click.txt")
            call PauseTimer(GetExpiredTimer())
        endif
    endif
endfunction
function Dc_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction
function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g,Player(PLAYER_NEUTRAL_AGGRESSIVE),null)
    call ForGroup(g,function Dc_Remove)
    set dc_x[0] = 2352.
    set dc_y[0] = -1680.
    set dc_x[1] = 2320.
    set dc_y[1] = -1648.
    set dc_x[2] = 2224.
    set dc_y[2] = -1552.
    set dc_x[3] = 2160.
    set dc_y[3] = -1488.
    set dc_x[4] = 2128.
    set dc_y[4] = -1456.
    set dc_x[5] = 2096.
    set dc_y[5] = -1424.
    set dc_x[6] = 2000.
    set dc_y[6] = -1500.
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(),0.5,true,function Dc_Tick)
endfunction

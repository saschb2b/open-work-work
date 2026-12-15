// #2008. The four route-sides.j orders separately, starting with the eastern unit.
// Rows give case, half-second tick, position and order after one second and at rest.
// globals
// integer ra_i = 0
// integer ra_t = 0
// unit ra_u = null
// real array ra_x
// real array ra_y
// endglobals
function Ra_Tick takes nothing returns nothing
    set ra_t = ra_t + 1
    if ra_t == 1 then
        set ra_u = CreateUnit(Player(0),'hpea',ra_x[ra_i],ra_y[ra_i],0.)
        call SetUnitMoveSpeed(ra_u,350.)
        call IssuePointOrder(ra_u,"move",2096.,-1424.)
    endif
    if ra_t == 3 or GetUnitCurrentOrder(ra_u) == 0 or ra_t == 35 then
        call Preload("PROBE " + I2S(ra_i) + " " + I2S(ra_t) + " " + I2S(R2I(GetUnitX(ra_u))) + " " + I2S(R2I(GetUnitY(ra_u))) + " " + I2S(GetUnitCurrentOrder(ra_u)))
    endif
    if GetUnitCurrentOrder(ra_u) == 0 or ra_t == 35 then
        call RemoveUnit(ra_u)
        set ra_i = ra_i+1
        set ra_t = 0
        if ra_i == 4 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("route-alone.txt")
            call PauseTimer(GetExpiredTimer())
        endif
    endif
endfunction
function Ra_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction
function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g,Player(PLAYER_NEUTRAL_AGGRESSIVE),null)
    call ForGroup(g,function Ra_Remove)
    set ra_x[0] = 2704.
    set ra_y[0] = -1808.
    set ra_x[1] = 500.
    set ra_y[1] = -1500.
    set ra_x[2] = 1360.
    set ra_y[2] = -1808.
    set ra_x[3] = 1808.
    set ra_y[3] = -2608.
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(),0.5,true,function Ra_Tick)
endfunction

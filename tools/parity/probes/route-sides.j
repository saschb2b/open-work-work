// #2008. On Lost Temple check placement at both candidate endpoints and at the
// disconnected goal (indices 4..6), then approach from four directions (0..3).
// Rows give half-second tick, index, x, y and current order. See move-unreachable-goal.md.
// globals
//     integer rs_t = 0
//     unit array rs_u
// endglobals
function Rs_Log takes integer i returns nothing
    call Preload("PROBE " + I2S(rs_t) + " " + I2S(i) + " " + I2S(R2I(GetUnitX(rs_u[i]))) + " " + I2S(R2I(GetUnitY(rs_u[i]))) + " " + I2S(GetUnitCurrentOrder(rs_u[i])))
endfunction
function Rs_Place takes integer i, real x, real y returns nothing
    set rs_u[i] = CreateUnit(Player(0),'hpea',x,y,0.)
    call Rs_Log(i)
    call RemoveUnit(rs_u[i])
endfunction
function Rs_Tick takes nothing returns nothing
    local integer i = 0
    set rs_t = rs_t + 1
    loop
        exitwhen i == 4
        call Rs_Log(i)
        set i = i+1
    endloop
    if rs_t == 30 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("route-sides.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction
function Rs_Start takes integer i, real x, real y returns nothing
    set rs_u[i] = CreateUnit(Player(0),'hpea',x,y,0.)
    call SetUnitMoveSpeed(rs_u[i],350.)
    call IssuePointOrder(rs_u[i],"move",2096.,-1424.)
    call Rs_Log(i)
endfunction
function Rs_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction
function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g,Player(PLAYER_NEUTRAL_AGGRESSIVE),null)
    call ForGroup(g,function Rs_Remove)
    call PreloadGenClear()
    call PreloadGenStart()
    call Rs_Place(4,2352.,-1680.)
    call Rs_Place(5,1712.,-1424.)
    call Rs_Place(6,2096.,-1424.)
    call Rs_Start(0,500.,-1500.)
    call Rs_Start(1,2704.,-1808.)
    call Rs_Start(2,1360.,-1808.)
    call Rs_Start(3,1808.,-2608.)
    call TimerStart(CreateTimer(),0.5,true,function Rs_Tick)
endfunction

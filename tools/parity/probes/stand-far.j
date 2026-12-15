// #2008. A 2 by 2 island, a west face 10..16 cells away and a southeast corner
// eight cells along each axis for a Peasant's footprint. Each row gives the west
// distance in cells, final x and y relative to the click, and ticks at 0.1 s.
// For the southwest control replace i >= 7 with i <= -8. See move-unreachable-goal.md.
// globals
//     integer sc_n = 10
//     integer sc_t = 0
//     unit sc_u = null
//     real sc_x = -2480.
//     real sc_y = -2864.
// endglobals
function Sc_Set takes nothing returns nothing
    local integer i = -26
    local integer j
    loop
        exitwhen i > 18
        set j = -18
        loop
            exitwhen j > 18
            call SetTerrainPathable(sc_x + i * 32., sc_y + j * 32., PATHING_TYPE_WALKABILITY, i <= -sc_n or (i >= 7 and j <= -8) or (i >= -1 and i <= 0 and j >= -1 and j <= 0))
            set j = j+1
        endloop
        set i = i+1
    endloop
    set sc_u = CreateUnit(Player(0),'hpea',sc_x-768.,sc_y,0.)
    call SetUnitMoveSpeed(sc_u,400.)
    call IssuePointOrder(sc_u,"move",sc_x,sc_y)
endfunction
function Sc_Tick takes nothing returns nothing
    set sc_t = sc_t+1
    if sc_t == 1 then
        call Sc_Set()
    elseif GetUnitCurrentOrder(sc_u) == 0 or sc_t > 100 then
        call Preload("PROBE " + I2S(sc_n) + " " + R2S(GetUnitX(sc_u)-sc_x) + " " + R2S(GetUnitY(sc_u)-sc_y) + " " + I2S(sc_t))
        call RemoveUnit(sc_u)
        set sc_t = 0
        set sc_n = sc_n+1
        if sc_n == 17 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("stand-far.txt")
            call PauseTimer(GetExpiredTimer())
        endif
    endif
endfunction
function Sc_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction
function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g,Player(PLAYER_NEUTRAL_AGGRESSIVE),null)
    call ForGroup(g,function Sc_Remove)
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(),0.1,true,function Sc_Tick)
endfunction

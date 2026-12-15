// #2008. Approach a disconnected island from west then east. In each group put an open
// corner northeast, northwest, southeast and southwest. Report relative x, y and deciseconds.
// globals
// integer sm_i = 0
// integer sm_t = 0
// real sm_x = -2480.
// real sm_y = -2864.
// unit sm_u = null
// endglobals
function Sm_Start takes nothing returns nothing
    local integer i = -26
    local integer j
    local integer sx = 1
    local integer sy = 1
    local integer side = 1
    local boolean corner
    if ModuloInteger(sm_i,2)==1 then
        set sx = -1
    endif
    if ModuloInteger(sm_i/2,2)==1 then
        set sy = -1
    endif
    if sm_i >= 4 then
        set side = -1
    endif
    loop
        exitwhen i > 26
        set j = -26
        loop
            exitwhen j > 26
            set corner = (2*i+1)*sx >= 15 and (2*j+1)*sy >= 15
            call SetTerrainPathable(sm_x + i * 32., sm_y + j * 32., PATHING_TYPE_WALKABILITY, i*side <= -14 or (i+1)*side >= 24 or j <= -23 or j >= 22 or corner or (i >= -1 and i <= 0 and j >= -1 and j <= 0))
            set j = j+1
        endloop
        set i = i+1
    endloop
    set sm_u = CreateUnit(Player(0),'hpea',sm_x-side*672.,sm_y,0.)
    call SetUnitMoveSpeed(sm_u,400.)
    call IssuePointOrder(sm_u,"move",sm_x,sm_y)
endfunction
function Sm_Tick takes nothing returns nothing
    set sm_t = sm_t+1
    if sm_t == 1 then
        call Sm_Start()
    elseif GetUnitCurrentOrder(sm_u) == 0 or sm_t > 100 then
        call Preload("PROBE " + I2S(sm_i) + " " + R2S(GetUnitX(sm_u)-sm_x) + " " + R2S(GetUnitY(sm_u)-sm_y) + " " + I2S(sm_t))
        call RemoveUnit(sm_u)
        set sm_t = 0
        set sm_i = sm_i+1
        if sm_i == 8 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("stand-mirror.txt")
            call PauseTimer(GetExpiredTimer())
        endif
    endif
endfunction
function Sm_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction
function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g,Player(PLAYER_NEUTRAL_AGGRESSIVE),null)
    call ForGroup(g,function Sm_Remove)
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(),0.1,true,function Sm_Tick)
endfunction

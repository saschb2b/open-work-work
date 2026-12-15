// globals
// integer sr_i = 0
// integer sr_t = 0
// unit sr_u = null
// endglobals
function Sr_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction
function Sr_Tick takes nothing returns nothing
    local integer k = ModuloInteger(sr_i,4)
    if sr_t == 0 then
        if sr_i < 4 then
            set sr_u = CreateUnit(Player(0),'hpea',500.,-1500.,0.)
            call IssuePointOrder(sr_u,"move",2096.+32.*k,-1424.)
        else
            set sr_u = CreateUnit(Player(0),'hpea',-1500.,1232.,180.)
            call IssuePointOrder(sr_u,"move",-2384.+32.*k,1232.)
        endif
        call SetUnitMoveSpeed(sr_u,400.)
    endif
    set sr_t = sr_t+1
    if sr_t == 3 or GetUnitCurrentOrder(sr_u)==0 or sr_t==32 then
        call Preload("PROBE "+I2S(sr_i)+" "+I2S(sr_t)+" "+I2S(R2I(GetUnitX(sr_u)))+" "+I2S(R2I(GetUnitY(sr_u))))
    endif
    if GetUnitCurrentOrder(sr_u)==0 or sr_t==32 then
        call RemoveUnit(sr_u)
        set sr_t=0
        set sr_i=sr_i+1
        if sr_i==8 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("stand-rim.txt")
            call PauseTimer(GetExpiredTimer())
        endif
    endif
endfunction
function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g,Player(PLAYER_NEUTRAL_AGGRESSIVE),null)
    call ForGroup(g,function Sr_Remove)
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(),0.5,true,function Sr_Tick)
endfunction

// globals
//     timer sc_clock = null
//     unit sc_shop = null
//     unit array sc_u
// endglobals
function SC_Read takes unit u, string phase returns nothing
    local integer k = 0
    loop
        exitwhen k == 4 or sc_u[k] == u
        set k = k + 1
    endloop
    call Preload("PROBE " + I2S(k) + " " + phase + " t=" + R2S(TimerGetElapsed(sc_clock)) + " order=" + I2S(GetUnitCurrentOrder(u)) + " facing=" + R2S(GetUnitFacing(u)))
endfunction
function SC_Sale takes nothing returns nothing
    call SC_Read(GetTriggerUnit(),"pawn")
endfunction
function SC_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("shop-cardinal.txt")
endfunction
function SC_Run takes nothing returns nothing
    local integer k = 0
    loop
        exitwhen k == 4
        call SC_Read(sc_u[k],"before")
        call UnitDropItemTarget(sc_u[k],UnitItemInSlot(sc_u[k],0),sc_shop)
        call SC_Read(sc_u[k],"return")
        set k = k + 1
    endloop
    call TimerStart(CreateTimer(),1.,false,function SC_End)
endfunction
function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local group g = CreateGroup()
    local unit u
    local integer k = 0
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsOfPlayer(g,Player(PLAYER_NEUTRAL_AGGRESSIVE),null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g,u)
        call RemoveUnit(u)
    endloop
    call GroupEnumUnitsOfPlayer(g,Player(PLAYER_NEUTRAL_PASSIVE),null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g,u)
        if GetUnitTypeId(u) == 'ngme' and GetUnitX(u) > 0. then
            set sc_shop = u
        endif
    endloop
    call FogMaskEnable(false)
    call FogEnable(false)
    set sc_u[0] = CreateUnit(Player(0),'Hpal',5358.,3456.,0.)
    set sc_u[1] = CreateUnit(Player(0),'Hpal',5778.,3456.,0.)
    set sc_u[2] = CreateUnit(Player(0),'Hpal',5568.,3246.,0.)
    set sc_u[3] = CreateUnit(Player(0),'Hpal',5568.,3666.,315.)
    loop
        exitwhen k == 4
        call UnitAddItemById(sc_u[k],'cnob')
        set k = k + 1
    endloop
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_PAWN_ITEM,null)
    call TriggerAddAction(t,function SC_Sale)
    set sc_clock = CreateTimer()
    call TimerStart(sc_clock,100.,false,null)
    call TimerStart(CreateTimer(),1.,false,function SC_Run)
endfunction

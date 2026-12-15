// Swap two paused targets after the first shot. Record acquisitions separately from swings.
// Set sw_wind to true to move A during the first windup instead and read its remaining life.
// globals
//     boolean sw_wind = false
//     unit array sw_u
//     unit array sw_a
//     unit array sw_b
//     string array sw_pick
//     string array sw_hit
//     real array sw_x
//     trigger sw_t = null
//     trigger sw_s = null
// endglobals
function SW_Pick takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if GetEventTargetUnit() == sw_a[i] then
        set sw_pick[i] = sw_pick[i]+"A"
    else
        set sw_pick[i] = sw_pick[i]+"B"
    endif
endfunction
function SW_Swing takes nothing returns nothing
    local integer i = GetUnitUserData(GetAttacker())
    if sw_wind and sw_hit[i] == "" then
        call SetUnitX(sw_a[i],sw_x[i]+450+150*ModuloInteger(i,4))
    endif
    if GetTriggerUnit() == sw_a[i] then
        set sw_hit[i] = sw_hit[i]+"A"
    else
        set sw_hit[i] = sw_hit[i]+"B"
    endif
endfunction
function SW_Put takes integer p, integer id, real x, real y returns unit
    local unit u = CreateUnit(Player(p),id,x,y,0)
    call SetUnitPathing(u,false)
    call SetUnitX(u,x)
    call SetUnitY(u,y)
    return u
endfunction
function SW_Test takes integer i, integer id, integer target returns nothing
    local real x = -3400+ModuloInteger(i,4)*1900
    local real y = -3000+(i/4)*1800
    set sw_x[i] = x
    set sw_a[i] = SW_Put(1,target,x+200,y)
    set sw_b[i] = SW_Put(1,target,x+700,y)
    call PauseUnit(sw_a[i],true)
    call PauseUnit(sw_b[i],true)
    set sw_pick[i] = ""
    set sw_hit[i] = ""
    set sw_u[i] = SW_Put(0,id,x,y)
    call SetUnitUserData(sw_u[i],i)
    call TriggerRegisterUnitEvent(sw_t,sw_u[i],EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerRegisterUnitEvent(sw_s,sw_a[i],EVENT_UNIT_ATTACKED)
    call TriggerRegisterUnitEvent(sw_s,sw_b[i],EVENT_UNIT_ATTACKED)
endfunction
function SW_Move takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= 16
        call SetUnitX(sw_a[i],sw_x[i]+450+150*ModuloInteger(i,4))
        call SetUnitX(sw_b[i],sw_x[i]+200)
        set i = i+1
    endloop
endfunction
function SW_End takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= 16
        if sw_wind then
            call Preload("PROBE "+I2S(i)+" pick="+sw_pick[i]+" swing="+sw_hit[i]+" hp="+I2S(R2I(GetWidgetLife(sw_a[i]))))
        else
            call Preload("PROBE "+I2S(i)+" pick="+sw_pick[i]+" swing="+sw_hit[i]+" x="+I2S(R2I(GetUnitX(sw_u[i])-sw_x[i])))
        endif
        set i = i+1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("acquire-swap.txt")
endfunction
function SW_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction
function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 0
    call GroupEnumUnitsOfPlayer(g,Player(PLAYER_NEUTRAL_AGGRESSIVE),null)
    call ForGroup(g,function SW_Clear)
    call DestroyGroup(g)
    call FogEnable(false)
    call FogMaskEnable(false)
    call PreloadGenClear()
    call PreloadGenStart()
    set sw_t = CreateTrigger()
    set sw_s = CreateTrigger()
    call TriggerAddAction(sw_t,function SW_Pick)
    call TriggerAddAction(sw_s,function SW_Swing)
    loop
        exitwhen i >= 4
        call SW_Test(i,'odoc','hfoo')
        call SW_Test(i+4,'hwat','hfoo')
        call SW_Test(i+8,'nftb','hhou')
        call SW_Test(i+12,'odoc','hfoo')
        call IssueTargetOrder(sw_u[i+12],"attack",sw_a[i+12])
        set i = i+1
    endloop
    if sw_wind then
        call TimerStart(CreateTimer(),2.3,false,function SW_End)
    else
        call TimerStart(CreateTimer(),1.5,false,function SW_Move)
        call TimerStart(CreateTimer(),6,false,function SW_End)
    endif
endfunction

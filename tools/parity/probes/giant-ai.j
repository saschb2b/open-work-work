// #2345. Lost Temple without a melee AI script. Even Giants lack Aatk, odd Giants keep it.
// 0/1 take one hit at 2 s, 2/3 get an attack order aimed at them from a disarmed Footman,
// 4/5 have a paused enemy nearby, 6/7 stand alone. Log only War Club and Taunt.
// globals
//     timer ga_clock = CreateTimer()
//     unit array ga_u
//     unit array ga_f
//     trigger ga_t = CreateTrigger()
// endglobals
function GA_Order takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if GetIssuedOrderId() == 852511 or GetIssuedOrderId() == 852520 then
        call Preload("PROBE "+I2S(i)+" order="+I2S(GetIssuedOrderId())+" t="+R2SW(TimerGetElapsed(ga_clock),1,2))
    endif
endfunction
function GA_Hit takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 8
        if i < 2 then
            call UnitDamageTarget(ga_f[i],ga_u[i],10,true,false,ATTACK_TYPE_NORMAL,DAMAGE_TYPE_NORMAL,WEAPON_TYPE_WHOKNOWS)
        elseif i < 4 then
            call IssueTargetOrder(ga_f[i],"attack",ga_u[i])
        endif
        set i = i+1
    endloop
endfunction
function GA_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("gia-test.txt")
endfunction
function GA_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction
function Probe_Start takes nothing returns nothing
    local integer i = 0
    local real x
    local real y
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g,Player(PLAYER_NEUTRAL_AGGRESSIVE),null)
    call ForGroup(g,function GA_Remove)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerAddAction(ga_t,function GA_Order)
    loop
        exitwhen i == 8
        set x = -3000 + ModuloInteger(i,4)*2000
        set y = -2400 + (i/4)*4200
        set ga_u[i] = CreateUnit(Player(1),'emtg',x,y,0)
        call SetUnitUserData(ga_u[i],i)
        if ModuloInteger(i,2) == 0 then
            call UnitRemoveAbility(ga_u[i],'Aatk')
        endif
        call CreateDestructable('LTlt',x-300,y,0,1,0)
        if i < 6 then
            set ga_f[i] = CreateUnit(Player(0),'hfoo',x+130,y,180)
            if i < 2 or i >= 4 then
                call PauseUnit(ga_f[i],true)
            else
                call UnitRemoveAbility(ga_f[i],'Aatk')
            endif
        endif
        call TriggerRegisterUnitEvent(ga_t,ga_u[i],EVENT_UNIT_ISSUED_ORDER)
        call TriggerRegisterUnitEvent(ga_t,ga_u[i],EVENT_UNIT_ISSUED_TARGET_ORDER)
        call TriggerRegisterUnitEvent(ga_t,ga_u[i],EVENT_UNIT_ISSUED_POINT_ORDER)
        set i = i+1
    endloop
    call Preload("PROBE begin")
    call TimerStart(ga_clock,9,false,function GA_End)
    call TimerStart(CreateTimer(),2,false,function GA_Hit)
endfunction

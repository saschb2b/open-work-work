// globals
//     timer cr_clock
//     unit array cr_c
//     unit array cr_u
//     integer array cr_hits
//     integer cr_tick = 0
//     integer array cr_back
// endglobals
function CR_Log takes string tag, integer k returns nothing
    call Preload("PROBE "+tag+" "+I2S(k)+" "+R2SW(TimerGetElapsed(cr_clock),1,3)+" x="+I2S(R2I(GetUnitX(cr_u[k])-GetUnitX(cr_c[k/2])))+" b="+I2S(GetUnitAbilityLevel(cr_u[k],'BUdd')))
endfunction
function CR_Hit takes nothing returns nothing
    local integer k = GetUnitUserData(GetTriggerUnit())
    if GetEventDamageSource() == cr_c[k/2] then
        call CR_Log("hit",k)
        set cr_hits[k] = cr_hits[k]+1
    endif
endfunction
function CR_Effect takes nothing returns nothing
    call CR_Log("effect",GetUnitUserData(GetTriggerUnit()))
endfunction
function CR_Step takes nothing returns nothing
    local integer i = 0
    local integer k
    local unit c
    set cr_tick = cr_tick+1
    loop
        exitwhen i >= 4
        set c = cr_c[i]
        set k = i*2+1
        if cr_tick == 20 then
            if i < 2 then
                call IssueImmediateOrder(c,"starfall")
            else
                call IssuePointOrder(c,"deathanddecay",GetUnitX(c),GetUnitY(c))
            endif
        endif
        if (i == 1 or i == 3) and cr_hits[k] > 0 and cr_back[k] == 0 then
            call SetUnitX(cr_u[k],GetUnitX(c)+1250)
            call CR_Log("out",k)
            set cr_back[k] = cr_tick+35
        elseif cr_back[k] == cr_tick then
            call CR_Log("away",k)
            call SetUnitX(cr_u[k],GetUnitX(c)+150)
            call CR_Log("back",k)
        endif
        if cr_tick == 220 then
            call IssueImmediateOrder(c,"stop")
        endif
        set i = i+1
    endloop
    if cr_tick == 240 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("channel-return.txt")
    endif
endfunction
function Probe_Start takes nothing returns nothing
    local integer i = 0
    local integer k = 0
    local real x
    local real y
    local unit c
    local unit u
    local trigger d = CreateTrigger()
    local trigger e = CreateTrigger()
    call FogMaskEnable(false)
    call FogEnable(false)
    call SetRandomSeed(846)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterPlayerUnitEvent(e,Player(0),EVENT_PLAYER_UNIT_SPELL_EFFECT,null)
    call TriggerAddAction(e,function CR_Effect)
    call TriggerAddAction(d,function CR_Hit)
    loop
        exitwhen i >= 4
        set x = -2200+I2R(ModuloInteger(i,2))*3800
        set y = -1600+I2R(i/2)*3200
        if i < 2 then
            set c = CreateUnit(Player(0),'Emoo',x,y,0)
            call SetHeroLevel(c,10,false)
            call SelectHeroSkill(c,'AEsf')
        else
            set c = CreateUnit(Player(0),'Ulic',x,y,0)
            call SetHeroLevel(c,10,false)
            call SelectHeroSkill(c,'AUdd')
        endif
        set cr_c[i] = c
        call SetUnitUserData(c,2*i)
        call UnitRemoveAbility(c,'Aatk')
        call BlzSetUnitMaxMana(c,1000)
        call SetUnitState(c,UNIT_STATE_MANA,1000)
        loop
            exitwhen k >= i*2+2
            set u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE),'hfoo',x,y,0)
            call UnitRemoveAbility(u,'Aatk')
            call SetUnitPathing(u,false)
            call SetUnitX(u,GetUnitX(c)-150+300*ModuloInteger(k,2))
            call SetUnitY(u,GetUnitY(c))
            call BlzSetUnitMaxHP(u,2000)
            call SetWidgetLife(u,2000)
            call BlzSetUnitArmor(u,0)
            call PauseUnit(u,true)
            set cr_u[k] = u
            call SetUnitUserData(u,k)
            call TriggerRegisterUnitEvent(d,u,EVENT_UNIT_DAMAGED)
            set k = k+1
        endloop
        set i = i+1
    endloop
    set cr_clock = CreateTimer()
    call TimerStart(cr_clock,1000,false,null)
    call TimerStart(CreateTimer(),0.05,true,function CR_Step)
endfunction

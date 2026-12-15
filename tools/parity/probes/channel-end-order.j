// #1803. Stop and KillUnit on AUdd, AEsf and AHbz. Cases 6-8 also check
// a nested Move, a lethal hit with a second KillUnit, and an external Move.
// globals
//     unit array ce_u
//     boolean ce_cut = false
// endglobals
function CE_Row takes unit u, string tag returns nothing
    local integer alive = IntegerTertiaryOp(GetWidgetLife(u)>0.405,1,0)
    call Preload("PROBE "+I2S(GetUnitUserData(u))+" "+tag+" "+I2S(GetUnitCurrentOrder(u))+" "+I2S(GetUnitAbilityLevel(u,'BUdd'))+" "+I2S(alive))
endfunction
function CE_Event takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local eventid ev = GetTriggerEventId()
    local integer k = GetUnitUserData(u)
    if not ce_cut then
        return
    endif
    if ev == EVENT_PLAYER_UNIT_SPELL_ENDCAST then
        call CE_Row(u,"playerEnd")
        if k == 6 then
            call IssuePointOrder(u,"move",GetUnitX(u)+300,GetUnitY(u))
            call CE_Row(u,"moved")
        elseif k == 7 then
            call KillUnit(u)
        endif
    elseif ev == EVENT_UNIT_SPELL_ENDCAST then
        call CE_Row(u,"unitEnd")
    elseif ev == EVENT_PLAYER_UNIT_DEATH then
        call CE_Row(u,"death")
    elseif ev == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER or ev == EVENT_PLAYER_UNIT_ISSUED_ORDER then
        call CE_Row(u,"order"+I2S(GetIssuedOrderId()))
    endif
endfunction
function CE_End takes nothing returns nothing
    local integer i = 0
    local unit u
    set ce_cut = true
    loop
        exitwhen i == 9
        set u = ce_u[i]
        call CE_Row(u,"before")
        if i == 1 or i == 3 or i == 5 then
            call KillUnit(u)
        elseif i == 7 then
            call UnitDamageTarget(u,u,3000,false,false,ATTACK_TYPE_CHAOS,DAMAGE_TYPE_UNIVERSAL,WEAPON_TYPE_WHOKNOWS)
        elseif i == 8 then
            call IssuePointOrder(u,"move",GetUnitX(u)+300,GetUnitY(u))
        else
            call IssueImmediateOrder(u,"stop")
        endif
        call CE_Row(u,"after")
        set i = i+1
    endloop
endfunction
function CE_Done takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 9
        call CE_Row(ce_u[i],"later")
        set i = i+1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("channel-end-order.txt")
endfunction
function CE_Cast takes nothing returns nothing
    local integer i = 0
    local unit c
    loop
        exitwhen i == 9
        set c = ce_u[i]
        if i == 2 or i == 3 then
            call IssueImmediateOrder(c,"starfall")
        elseif i == 4 or i == 5 then
            call IssuePointOrder(c,"blizzard",GetUnitX(c)+250,GetUnitY(c))
        else
            call IssuePointOrder(c,"deathanddecay",GetUnitX(c),GetUnitY(c))
        endif
        set i = i+1
    endloop
endfunction
function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
    local unit u
    local integer caster
    local integer abil
    call PreloadGenClear()
    call PreloadGenStart()
    call SetRandomSeed(846)
    call FogMaskEnable(false)
    call FogEnable(false)
    call TriggerAddAction(t,function CE_Event)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    loop
        exitwhen i == 9
        set caster = 'Ulic'
        set abil = 'AUdd'
        if i == 2 or i == 3 then
            set caster = 'Emoo'
            set abil = 'AEsf'
        elseif i == 4 or i == 5 then
            set caster = 'Hamg'
            set abil = 'AHbz'
        endif
        set u = CreateUnit(Player(0),caster, -2200+ModuloInteger(i,3)*2100, -1600+(i/3)*1800,0)
        set ce_u[i] = u
        call SetUnitUserData(u,i)
        call SetHeroLevel(u,10,false)
        call SelectHeroSkill(u,abil)
        call UnitRemoveAbility(u,'Aatk')
        call SetUnitState(u,UNIT_STATE_MANA,1000)
        call TriggerRegisterUnitEvent(t,u,EVENT_UNIT_SPELL_ENDCAST)
        set i = i+1
    endloop
    call TimerStart(CreateTimer(),1,false,function CE_Cast)
    call TimerStart(CreateTimer(),2.45,false,function CE_End)
    call TimerStart(CreateTimer(),3.00,false,function CE_Done)
endfunction

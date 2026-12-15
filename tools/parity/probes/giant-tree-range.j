// #2345. One tree at a fixed site. Start in fog, then test clear sight with and without Attack.
// Each fresh Giant takes one hit from a paused enemy. Log the actual order and target.
// globals
//     trigger gt_orders = CreateTrigger()
//     unit gt_foe
//     unit gt_giant
//     destructable gt_tree
//     integer gt_step = -2
//     integer array gt_distance
// endglobals
function GT_Order takes nothing returns nothing
    if GetIssuedOrderId() == 852511 and GetOrderTargetDestructable() == gt_tree then
        call Preload("PROBE grab "+I2S(gt_step))
    endif
endfunction
function GT_Clear takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction
function GT_Step takes nothing returns nothing
    local integer r = 400
    if gt_step > -2 then
        call RemoveUnit(gt_giant)
    endif
    if gt_step == 14 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("giant-range.txt")
        return
    endif
    if gt_step >= 0 then
        set r = gt_distance[ModuloInteger(gt_step,7)]
    endif
    set gt_giant = CreateUnit(Player(1),'emtg',2048,2048,180)
    call SetUnitPathing(gt_giant,false)
    call SetUnitX(gt_giant,GetDestructableX(gt_tree)+r)
    call SetUnitY(gt_giant,GetDestructableY(gt_tree))
    if gt_step >= 7 then
        call UnitRemoveAbility(gt_giant,'Aatk')
    endif
    call TriggerRegisterUnitEvent(gt_orders,gt_giant,EVENT_UNIT_ISSUED_TARGET_ORDER)
    if gt_step == -2 then
        call SetFogStateRadius(Player(1),FOG_OF_WAR_MASKED,1448,2048,200,false)
    elseif gt_step == -1 then
        call SetFogStateRadius(Player(1),FOG_OF_WAR_FOGGED,1448,2048,200,false)
    endif
    if IsVisibleToPlayer(GetDestructableX(gt_tree),GetDestructableY(gt_tree),Player(1)) then
        call Preload("PROBE visible "+I2S(gt_step))
    endif
    call Preload("PROBE step "+I2S(gt_step)+" distance "+I2S(r)+" attack "+I2S(GetUnitAbilityLevel(gt_giant,'Aatk')))
    call UnitDamageTarget(gt_foe,gt_giant,10,true,false,ATTACK_TYPE_NORMAL,DAMAGE_TYPE_NORMAL,WEAPON_TYPE_WHOKNOWS)
    if gt_step == -1 then
        call FogEnable(false)
        call FogMaskEnable(false)
    endif
    set gt_step = gt_step+1
endfunction
function Probe_Start takes nothing returns nothing
    call EnumDestructablesInRect(GetWorldBounds(),null,function GT_Clear)
    set gt_distance[0] = 550
    set gt_distance[1] = 799
    set gt_distance[2] = 800
    set gt_distance[3] = 801
    set gt_distance[4] = 825
    set gt_distance[5] = 849
    set gt_distance[6] = 1000
    set gt_tree = CreateDestructable('LTlt',1448,2048,0,1,0)
    set gt_foe = CreateUnit(Player(0),'hfoo',2148,2048,180)
    call PauseUnit(gt_foe,true)
    call TriggerAddAction(gt_orders,function GT_Order)
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(),0.25,true,function GT_Step)
endfunction

// #2188. Reverse the owners at the same spot on Lost Temple. A Footman attacks a Crypt Lord without Aatk.
// Each row gives the defender's slot, event, current order, y and (for point orders) issued order and goal y.
// Run python3 tools/oww.py parity tools/parity/probes/unarmed-owner.j --record
// globals
// unit owner_target = null
// unit owner_foot = null
// trigger owner_hit = null
// trigger owner_point = null
// endglobals

function Owner_Log takes string kind returns nothing
    local unit u = GetTriggerUnit()
    call Preload("PROBE " + I2S(GetPlayerId(GetOwningPlayer(u))) + " " + kind + " " + I2S(GetUnitCurrentOrder(u)) + " " + I2S(R2I(GetUnitY(u))))
endfunction

function Owner_Hit takes nothing returns nothing
    call Owner_Log("hit")
endfunction

function Owner_Point takes nothing returns nothing
    call Owner_Log("point")
    call Preload("PROBE goal " + I2S(GetIssuedOrderId()) + " " + I2S(R2I(GetOrderPointY())))
endfunction

function Owner_Pair takes integer slot returns nothing
    local player p = Player(slot)
    if GetPlayerController(p) == MAP_CONTROL_COMPUTER then
        call Preload("PROBE computer " + I2S(slot))
    else
        call Preload("PROBE other " + I2S(slot))
    endif
    set owner_target = CreateUnit(p, 'Ucrl', -2000., -2880., 270.)
    set owner_foot = CreateUnit(Player(1-slot), 'hfoo', -2000., -2970., 90.)
    call UnitRemoveAbility(owner_target, 'Aatk')
    call TriggerRegisterUnitEvent(owner_hit, owner_target, EVENT_UNIT_DAMAGED)
    call TriggerRegisterUnitEvent(owner_point, owner_target, EVENT_UNIT_ISSUED_POINT_ORDER)
    call IssueTargetOrder(owner_foot, "attack", owner_target)
endfunction

function Owner_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("unarmed-owner.txt")
endfunction

function Owner_Swap takes nothing returns nothing
    call RemoveUnit(owner_foot)
    call RemoveUnit(owner_target)
    call Owner_Pair(1)
    call TimerStart(CreateTimer(), 1., false, function Owner_End)
endfunction

function Owner_Go takes nothing returns nothing
    call Owner_Pair(0)
    call TimerStart(CreateTimer(), 1., false, function Owner_Swap)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.)
    call SuspendTimeOfDay(true)
    set owner_hit = CreateTrigger()
    set owner_point = CreateTrigger()
    call TriggerAddAction(owner_hit, function Owner_Hit)
    call TriggerAddAction(owner_point, function Owner_Point)
    call TimerStart(CreateTimer(), 1., false, function Owner_Go)
endfunction

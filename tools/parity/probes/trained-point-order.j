// #2471: the train-finish callback registers each listener before the first point order.
// globals
//     unit rg_a
//     unit rg_b
// endglobals
function RG_Order takes nothing returns nothing
    call Preload("PROBE order " + GetUnitName(GetTriggerUnit()) + " " + I2S(GetIssuedOrderId()))
endfunction
function RG_Finish takes nothing returns nothing
    local trigger t = CreateTrigger()
    local unit u = GetTrainedUnit()
    call Preload("PROBE trained " + GetUnitName(u))
    call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_ISSUED_POINT_ORDER)
    call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_ISSUED_TARGET_ORDER)
    call TriggerAddAction(t, function RG_Order)
endfunction
function RG_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("rally-ground.txt")
endfunction
function RG_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 2000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 80)
    set rg_a = CreateUnit(Player(0), 'htow', 896, -6832, 270)
    set rg_b = CreateUnit(Player(0), 'hbar', -896, -6832, 270)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_TRAIN_FINISH, null)
    call TriggerAddAction(t, function RG_Finish)
    call Preload("PROBE hall " + I2S(IntegerTertiaryOp(IssuePointOrder(rg_a, "setrally", 1536, -6832),1,0)))
    call Preload("PROBE barracks " + I2S(IntegerTertiaryOp(IssuePointOrder(rg_b, "setrally", -1536, -6832),1,0)))
    call IssueImmediateOrderById(rg_a, 'hpea')
    call IssueImmediateOrderById(rg_b, 'hfoo')
    call TimerStart(CreateTimer(), 27, false, function RG_End)
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 1, false, function RG_Start)
endfunction

// #2020 on Lost Temple. The last accepted order replaces the previous drop before the first tick.
// globals
// unit hero
// item claw
// integer orders = 0
// integer drops = 0
// endglobals
function Probe_Event takes nothing returns nothing
    if GetTriggerEventId() == EVENT_UNIT_DROP_ITEM or GetTriggerEventId() == EVENT_PLAYER_UNIT_DROP_ITEM then
        if GetTriggerEventId() == EVENT_UNIT_DROP_ITEM then
            call Preload("PROBE unit order=" + I2S(GetUnitCurrentOrder(hero)))
        else
            call Preload("PROBE player order=" + I2S(GetUnitCurrentOrder(hero)))
        endif
        set drops = drops + 1
    else
        set orders = orders + 1
        call Preload("PROBE order=" + I2S(GetIssuedOrderId()) + " x=" + R2S(GetOrderPointX()))
    endif
endfunction
function Probe_Row takes string label, boolean ok returns nothing
    local integer result = 0
    local integer held = 0
    if ok then
        set result = 1
    endif
    if UnitHasItem(hero,claw) then
        set held = 1
    endif
    call Preload("PROBE " + label + " ok=" + I2S(result) + " current=" + I2S(GetUnitCurrentOrder(hero)) + " orders=" + I2S(orders) + " drops=" + I2S(drops) + " held=" + I2S(held))
endfunction
function Probe_Finish takes nothing returns nothing
    call Probe_Row("later",true)
    call Preload("PROBE done S end")
    call PreloadGenEnd("instantdrop.txt")
endfunction
function Probe_Test takes nothing returns nothing
    local real x = GetUnitX(hero) + 32.0
    local real y = GetUnitY(hero)
    call TimerStart(CreateTimer(),1.0,false,function Probe_Finish)
    call Probe_Row("ordinary",IssuePointOrderById(hero,852001,x,y))
    call Probe_Row("move",IssueInstantPointOrder(hero,"move",x,y,claw))
    call Probe_Row("null",IssueInstantPointOrderById(hero,852001,x,y,null))
    call Probe_Row("unit",IssueInstantPointOrderById(hero,852001,x,y,hero))
    call Probe_Row("ground",IssueInstantPointOrderById(hero,852001,x,y,CreateItem('rat6',x,y)))
    call SetItemDroppable(claw,false)
    call Probe_Row("locked",IssueInstantPointOrderById(hero,852001,x,y,claw))
    call SetItemDroppable(claw,true)
    call Probe_Row("name",IssueInstantPointOrder(hero,"dropitem",x,y,claw))
    set claw = UnitAddItemById(hero,'rat6')
    call Probe_Row("id",IssueInstantPointOrderById(hero,852001,x,y,claw))
endfunction
function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set hero = CreateUnit(Player(0),'Hpal',0.0,-3000.0,0.0)
    set claw = UnitAddItemById(hero,'rat6')
    call TriggerRegisterUnitEvent(t,hero,EVENT_UNIT_ISSUED_POINT_ORDER)
    call TriggerRegisterUnitEvent(t,hero,EVENT_UNIT_ISSUED_TARGET_ORDER)
    call TriggerRegisterUnitEvent(t,hero,EVENT_UNIT_ISSUED_ORDER)
    call TriggerRegisterUnitEvent(t,hero,EVENT_UNIT_DROP_ITEM)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_DROP_ITEM,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_ISSUED_ORDER,null)
    call TriggerAddAction(t,function Probe_Event)
    call TimerStart(CreateTimer(),0.5,false,function Probe_Test)
endfunction

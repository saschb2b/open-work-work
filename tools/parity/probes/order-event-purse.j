// PROBE (#3360, #3267): what an order that costs something does when the trigger of its issued-order event changes things. A
// script orders a building or a worker; its order event comes before the payment, and in it the case's change is made:
//   foot   a Barracks trains a Footman, nothing is changed          footpoor  the trigger takes all the gold
//   footagain  the trigger orders the same Footman again            footgone  the trigger removes the Barracks
//   keep   a Town Hall becomes a Keep, nothing is changed           keeppoor  the trigger takes all the gold
//   keeppeasant  the trigger orders a Peasant from the Town Hall    keepcancel  the trigger orders the Town Hall to cancel
//   sword  a Blacksmith's research, nothing is changed              swordpoor the trigger takes all the gold
//   farm   a Peasant builds a Farm, nothing is changed              farmpoor  the trigger takes all the gold
//   farmstop   the trigger tells the Peasant to stop                farmmove  the trigger sends the Peasant elsewhere
//   farmdead   the trigger kills the Peasant                        farmten   the player has 10 gold when he orders
// Rows: each order event and start with the unit's order, the purse and the food; what the order's call answers; and the
// same 1 s and 3 s later.
// Run: tools/oww.py parity order-event-purse --ensure --timeout 300
//
// globals
//     string array oep_name
//     integer oep_count = 0
//     integer oep_i = 0
//     integer oep_step = 0
//     unit oep_u = null
//     boolean oep_busy = false
//     timer oep_t = null
// endglobals

function OEP_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function OEP_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function OEP_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("order-event-purse.txt")
endfunction

function OEP_Order takes integer id returns string
    local string s = OrderId2String(id)
    if id == 0 then
        return "none"
    elseif s == null or s == "" then
        return I2S(id)
    endif
    return s
endfunction

function OEP_State takes unit u returns string
    return "now " + OEP_Order(GetUnitCurrentOrder(u)) + " purse " + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)) + "/" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER)) + " food " + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED))
endfunction

function OEP_Row takes string s returns nothing
    call Preload("PROBE " + oep_name[oep_i] + " " + s)
endfunction

function OEP_Act takes nothing returns nothing
    local string c = oep_name[oep_i]
    if c == "footpoor" or c == "keeppoor" or c == "swordpoor" or c == "farmpoor" then
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 0)
    elseif c == "footagain" then
        call OEP_Row("inner " + OEP_B(IssueImmediateOrderById(oep_u, 'hfoo')))
    elseif c == "footgone" then
        call RemoveUnit(oep_u)
    elseif c == "keeppeasant" then
        call OEP_Row("inner " + OEP_B(IssueImmediateOrderById(oep_u, 'hpea')))
    elseif c == "keepcancel" then
        call OEP_Row("inner " + OEP_B(IssueImmediateOrderById(oep_u, 851976)))
    elseif c == "farmstop" then
        call OEP_Row("inner " + OEP_B(IssueImmediateOrder(oep_u, "stop")))
    elseif c == "farmmove" then
        call OEP_Row("inner " + OEP_B(IssuePointOrder(oep_u, "move", GetUnitX(oep_u) - 600.0, GetUnitY(oep_u))))
    elseif c == "farmdead" then
        call KillUnit(oep_u)
    endif
endfunction

function OEP_Ordered takes nothing returns nothing
    if GetTriggerUnit() != oep_u then
        return
    endif
    call OEP_Row("event " + OEP_Order(GetIssuedOrderId()) + " " + OEP_State(oep_u))
    if not oep_busy then
        set oep_busy = true
        call OEP_Act()
        call OEP_Row("acted " + OEP_State(oep_u))
    endif
endfunction

function OEP_Started takes nothing returns nothing
    call OEP_Row("started " + I2S(GetHandleId(GetTriggerEventId())) + " " + OEP_State(GetTriggerUnit()))
endfunction

function OEP_Give takes nothing returns nothing
    local string c = SubString(oep_name[oep_i], 0, 4)
    local real x = 2250.0
    local real y = 3000.0
    local boolean said
    set oep_busy = false
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    if oep_name[oep_i] == "farmten" then
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 10)
    endif
    if c == "foot" then
        set oep_u = CreateUnit(Player(0), 'hbar', x, y, 270.0)
        set said = IssueImmediateOrderById(oep_u, 'hfoo')
    elseif c == "keep" then
        set oep_u = CreateUnit(Player(0), 'htow', x, y, 270.0)
        set said = IssueImmediateOrderById(oep_u, 'hkee')
    elseif c == "swor" then
        set oep_u = CreateUnit(Player(0), 'hbla', x, y, 270.0)
        set said = IssueImmediateOrderById(oep_u, 'Rhme')
    else
        set oep_u = CreateUnit(Player(0), 'hpea', x, y, 270.0)
        set said = IssueBuildOrderById(oep_u, 'hhou', x + 400.0, y)
    endif
    call OEP_Row("said " + OEP_B(said) + " " + OEP_State(oep_u))
endfunction

function OEP_Gone takes nothing returns nothing
    if GetOwningPlayer(GetEnumUnit()) == Player(0) then
        call RemoveUnit(GetEnumUnit())
    endif
endfunction

function OEP_Tidy takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function OEP_Gone)
    call DestroyGroup(g)
    set g = null
endfunction

function OEP_Beat takes nothing returns nothing
    if oep_step == 0 then
        if oep_i == oep_count then
            call PauseTimer(oep_t)
            call OEP_End()
            return
        endif
        call OEP_Give()
    elseif oep_step == 2 then
        call OEP_Row("1 s " + OEP_State(oep_u))
    elseif oep_step == 6 then
        call OEP_Row("3 s " + OEP_State(oep_u) + " " + UnitId2String(GetUnitTypeId(oep_u)))
        call OEP_Tidy()
    elseif oep_step == 7 then
        set oep_i = oep_i + 1
        set oep_step = -1
    endif
    set oep_step = oep_step + 1
endfunction

function OEP_Add takes string s returns nothing
    set oep_name[oep_count] = s
    set oep_count = oep_count + 1
endfunction

function OEP_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call OEP_Tidy()
    call SetPlayerTechResearched(Player(0), 'Rhde', 1)
    call SetPlayerState(Player(0), PLAYER_STATE_FOOD_CAP_CEILING, 300)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 300)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function OEP_Ordered)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_TRAIN_START, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_TRAIN_CANCEL, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_UPGRADE_START, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_UPGRADE_CANCEL, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_RESEARCH_START, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
    call TriggerAddAction(t, function OEP_Started)
    call OEP_Add("foot")
    call OEP_Add("footpoor")
    call OEP_Add("footagain")
    call OEP_Add("footgone")
    call OEP_Add("keep")
    call OEP_Add("keeppoor")
    call OEP_Add("keeppeasant")
    call OEP_Add("keepcancel")
    call OEP_Add("sword")
    call OEP_Add("swordpoor")
    call OEP_Add("farm")
    call OEP_Add("farmpoor")
    call OEP_Add("farmstop")
    call OEP_Add("farmmove")
    call OEP_Add("farmdead")
    call OEP_Add("farmten")
    set oep_t = CreateTimer()
    call TimerStart(oep_t, 0.5, true, function OEP_Beat)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function OEP_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function OEP_Run)
endfunction

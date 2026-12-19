//===========================================================================
// PROBE (#3097): what IssueNeutral*Order does with units that are no shop in 1.29.2, always for Player(0). Every row has a
// fresh unit: its owner and type, the form and order, the answer, the issued events inside the native (kind i, p or t,
// the order id, GetTriggerPlayer), the current order in the call and 1.5 s later with the way the unit came.
// Run: tools/oww.py parity neutral-orders --ensure --timeout 160
//
// globals
//     integer array nor_owner
//     integer array nor_type
//     string array nor_form
//     string array nor_order
//     integer nor_n = 0
//     integer nor_at = -1
//     unit nor_unit = null
//     unit nor_aim = null
//     string nor_log = ""
//     string nor_row = ""
//     real nor_x = 0.0
//     real nor_y = 0.0
//     timer nor_timer = null
// endglobals
//===========================================================================
function Nor_Add takes integer owner, integer id, string form, string order returns nothing
    set nor_owner[nor_n] = owner
    set nor_type[nor_n] = id
    set nor_form[nor_n] = form
    set nor_order[nor_n] = order
    set nor_n = nor_n + 1
endfunction

function Nor_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = " i"
    if GetTriggerUnit() != nor_unit then
        return
    endif
    if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = " p"
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = " t"
    endif
    set nor_log = nor_log + s + I2S(GetIssuedOrderId()) + "/" + I2S(GetPlayerId(GetTriggerPlayer()))
endfunction

function Nor_Give takes string form, string order returns boolean
    local integer id = OrderId(order)
    if order == "train" then
        set id = 'hfoo'
    elseif order == "research" then
        set id = 'Rhde'
    elseif order == "build" then
        set id = 'hhou'
    endif
    if form == "i" then
        return IssueNeutralImmediateOrder(Player(0), nor_unit, order)
    elseif form == "iid" then
        return IssueNeutralImmediateOrderById(Player(0), nor_unit, id)
    elseif form == "p" then
        return IssueNeutralPointOrder(Player(0), nor_unit, order, 300.0, 0.0)
    elseif form == "pid" then
        return IssueNeutralPointOrderById(Player(0), nor_unit, id, 320.0, 0.0)
    elseif form == "far" then
        return IssueNeutralPointOrderById(Player(0), nor_unit, id, nor_x, nor_y)
    elseif form == "t" then
        return IssueNeutralTargetOrder(Player(0), nor_unit, order, nor_aim)
    endif
    return IssueNeutralTargetOrderById(Player(0), nor_unit, id, nor_aim)
endfunction

function Nor_After takes nothing returns nothing
    if nor_at >= 0 then
        call Preload(nor_row + " later=" + I2S(GetUnitCurrentOrder(nor_unit)) + " at " + R2SW(GetUnitX(nor_unit), 1, 0) + " aim=" + R2SW(GetWidgetLife(nor_aim), 1, 0))
        call RemoveUnit(nor_unit)
        call RemoveUnit(nor_aim)
    endif
    set nor_at = nor_at + 1
endfunction

function Nor_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Nor_Next takes nothing returns nothing
    local boolean b
    local integer aim = 1
    call Nor_After()
    if nor_at >= nor_n then
        call PauseTimer(nor_timer)
        call Preload("PROBE done S end")
        call PreloadGenEnd("neutralorders.txt")
        return
    endif
    if nor_owner[nor_at] == 1 or nor_owner[nor_at] == 100 then
        set aim = 0
    endif
    set nor_unit = null
    set nor_log = ""
    set nor_aim = CreateUnit(Player(aim), 'hfoo', 300.0, 0.0, 180.0)
    call PauseUnit(nor_aim, true)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_SHARED_CONTROL, nor_owner[nor_at] == 100)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_SHARED_ADVANCED_CONTROL, nor_owner[nor_at] == 100)
    if nor_order[nor_at] == "build" and nor_form[nor_at] != "pid" then
        // Where a Farm has room; the Peasant starts beside it.
        set nor_unit = CreateUnit(Player(0), 'hhou', -1000.0, 0.0, 270.0)
        set nor_x = GetUnitX(nor_unit)
        set nor_y = GetUnitY(nor_unit)
        call RemoveUnit(nor_unit)
    endif
    set nor_unit = CreateUnit(Player(ModuloInteger(nor_owner[nor_at], 99)), nor_type[nor_at], 0.0, 0.0, 0.0)
    if IsUnitType(nor_unit, UNIT_TYPE_HERO) then
        call SetHeroLevel(nor_unit, 3, false)
        call SelectHeroSkill(nor_unit, 'AHtb')
        call SelectHeroSkill(nor_unit, 'AHtc')
        call SelectHeroSkill(nor_unit, 'AHfs')
    endif
    call SetUnitState(nor_unit, UNIT_STATE_MANA, 500.0)
    if nor_order[nor_at] == "build" and nor_form[nor_at] != "pid" then
        call SetUnitPosition(nor_unit, nor_x - 200.0, nor_y)
    endif
    set nor_log = ""
    set b = Nor_Give(nor_form[nor_at], nor_order[nor_at])
    set nor_row = "PROBE " + I2S(nor_at) + " " + I2S(nor_owner[nor_at]) + " " + UnitId2String(nor_type[nor_at]) + " " + nor_form[nor_at] + " " + nor_order[nor_at]
    if b then
        set nor_row = nor_row + " true"
    else
        set nor_row = nor_row + " false"
    endif
    set nor_row = nor_row + nor_log + " now=" + I2S(GetUnitCurrentOrder(nor_unit))
    set nor_log = ""
endfunction

function Nor_Forms takes integer owner returns nothing
    call Nor_Add(owner, 'hfoo', "i", "holdposition")
    call Nor_Add(owner, 'hfoo', "i", "stop")
    call Nor_Add(owner, 'hfoo', "p", "move")
    call Nor_Add(owner, 'hfoo', "t", "attack")
    call Nor_Add(owner, 'hfoo', "t", "smart")
    call Nor_Add(owner, 'hfoo', "iid", "holdposition")
    call Nor_Add(owner, 'hfoo', "pid", "move")
    call Nor_Add(owner, 'hfoo', "tid", "attack")
    call Nor_Add(owner, 'hbar', "iid", "train")
    call Nor_Add(owner, 'hbar', "iid", "research")
    call Nor_Add(owner, 'hbar', "p", "setrally")
    call Nor_Add(owner, 'hpea', "pid", "build")
    call Nor_Add(owner, 'hpea', "i", "patrol")
endfunction

// Orders beyond the four a stranger's unit takes. Owner 100 is Player(1) sharing the control of his units with Player(0).
function Nor_More takes integer owner returns nothing
    call Nor_Add(owner, 'Hmkg', "t", "thunderbolt")
    call Nor_Add(owner, 'Hmkg', "i", "thunderclap")
    call Nor_Add(owner, 'Hblm', "p", "flamestrike")
    call Nor_Add(owner, 'Hblm', "t", "flamestrike")
    call Nor_Add(owner, 'hfoo', "p", "attack")
    call Nor_Add(owner, 'hfoo', "p", "smart")
    call Nor_Add(owner, 'hfoo', "p", "patrol")
    call Nor_Add(owner, 'hfoo', "t", "move")
    call Nor_Add(owner, 'hfoo', "t", "patrol")
    call Nor_Add(owner, 'hfoo', "t", "attackonce")
    call Nor_Add(owner, 'hfoo', "i", "move")
    call Nor_Add(owner, 'hfoo', "i", "attack")
    call Nor_Add(owner, 'hfoo', "t", "AImove")
    call Nor_Add(owner, 'hfoo', "i", "holdposition")
    call Nor_Add(owner, 'hbar', "iid", "train")
    call Nor_Add(owner, 'hpea', "far", "build")
    call Nor_Add(owner, 'hmpr', "i", "healoff")
    call Nor_Add(owner, 'hmpr', "i", "heal")
    call Nor_Add(owner, 'hpea', "i", "autoharvestlumber")
    call Nor_Add(owner, 'hpea', "i", "repairon")
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local group g = CreateGroup()
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Nor_Remove)
    call DestroyGroup(g)
    loop
        exitwhen i >= bj_MAX_PLAYER_SLOTS
        call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_GOLD, 5000)
        call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_LUMBER, 5000)
        call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_FOOD_CAP, 90)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
        set i = i + 1
    endloop
    call TriggerAddAction(t, function Nor_Event)
    call Nor_Forms(0)
    call Nor_Forms(1)
    call Nor_Forms(PLAYER_NEUTRAL_PASSIVE)
    call Nor_Forms(PLAYER_NEUTRAL_AGGRESSIVE)
    call Nor_More(0)
    call Nor_More(1)
    call Nor_More(PLAYER_NEUTRAL_PASSIVE)
    call Nor_More(100)
    call Nor_Add(PLAYER_NEUTRAL_PASSIVE, 'ngme', "i", "stop")
    call Nor_Add(PLAYER_NEUTRAL_PASSIVE, 'ngme', "t", "smart")
    call Nor_Add(PLAYER_NEUTRAL_PASSIVE, 'ngme', "p", "move")
    set nor_timer = CreateTimer()
    call TimerStart(nor_timer, 1.5, true, function Nor_Next)
    set t = null
    set g = null
endfunction

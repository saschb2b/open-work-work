// SCENE for input-probe.py (#3286): what a click on a passenger's icon in the info panel orders. Chat line sN, the
// holder selected; the script clicks the first icon.
// Rows: ev names an order event, the unit that got it, the unit it names and that unit's current order; aboard names
// the units in the hold and now gives the holder's order, whenever one of them changes; swing is an attack it begins.
//   s1  an Orc Burrow with two Peons
//   s2  the same, attacking a paused Footman 400 west of it
//   s3  a Goblin Zeppelin with two Footmen, on its way to a point 1500 east
//   s4  the same standing; the script clicks the first icon twice, 0.1 s apart
//   s5  an Entangled Gold Mine with two Wisps
// globals
//     unit cs_a = null
//     unit array cs_u
//     unit cs_foe = null
//     string cs_state = ""
//     integer cs_swings = 0
//     real cs_x = 0.0
//     real cs_y = 0.0
// endglobals

function CS_Which takes unit u returns string
    if u == null then
        return "none"
    endif
    return IP_Name(u)
endfunction

function CS_Event takes nothing returns nothing
    local string s = "order "
    if ip_keep then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "point order "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "target order "
    endif
    call IP_Row("ev " + CS_Which(GetTriggerUnit()) + " " + s + I2S(GetIssuedOrderId()) + " at " + CS_Which(GetOrderTargetUnit()) + " now " + I2S(GetUnitCurrentOrder(GetTriggerUnit())))
endfunction

function CS_Swing takes nothing returns nothing
    if GetTriggerUnit() != cs_foe or GetAttacker() != cs_a then
        return
    endif
    call SetWidgetLife(cs_foe, 420.0)
    if not ip_keep and cs_swings < 6 then
        set cs_swings = cs_swings + 1
        call IP_Row("swing")
    endif
endfunction

function CS_Look takes nothing returns nothing
    local string s = "aboard"
    if cs_a == null or ip_keep then
        return
    endif
    if IsUnitInTransport(cs_u[0], cs_a) then
        set s = s + " u0"
    endif
    if IsUnitInTransport(cs_u[1], cs_a) then
        set s = s + " u1"
    endif
    set s = s + " now " + I2S(GetUnitCurrentOrder(cs_a))
    if s != cs_state then
        set cs_state = s
        call IP_Row(s)
    endif
endfunction

function CS_On takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

function CS_Unit takes integer id, real dx, real dy, string name returns unit
    local unit u = IP_Tag(CreateUnit(Player(0), id, cs_x + dx, cs_y + dy, 0.0), name)
    set ip_made[ip_mades] = u
    set ip_mades = ip_mades + 1
    return u
endfunction

function CS_FindMine takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) == 'egol' then
        set cs_a = IP_Tag(GetEnumUnit(), "holder")
        set ip_made[ip_mades] = cs_a
        set ip_mades = ip_mades + 1
    endif
endfunction

function CS_Mine takes nothing returns nothing
    local unit m = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', cs_x, cs_y, 270.0)
    local group g = CreateGroup()
    call SetResourceAmount(m, 5000)
    call IssueTargetOrder(CS_Unit('etol', 0.0, 640.0, "tree"), "entangleinstant", m)
    set cs_u[0] = CS_Unit('ewsp', 400.0, 0.0, "u0")
    set cs_u[1] = CS_Unit('ewsp', 400.0, 100.0, "u1")
    call TriggerSleepAction(6.0)
    call GroupEnumUnitsInRange(g, cs_x, cs_y, 1000.0, null)
    call ForGroup(g, function CS_FindMine)
    call DestroyGroup(g)
    call IssueTargetOrder(cs_u[0], "harvest", cs_a)
    call TriggerSleepAction(3.0)
    call IssueTargetOrder(cs_u[1], "harvest", cs_a)
    call TriggerSleepAction(3.0)
    set g = null
    set m = null
endfunction

function CS_Ready takes nothing returns nothing
    set cs_state = ""
    set cs_swings = 0
    set ip_keep = false
    call SelectUnit(cs_a, true)
    call IP_Row("ready")
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    set ip_keep = true
    set cs_foe = null
    call IP_Clean()
    call RemoveUnit(cs_u[0])
    call RemoveUnit(cs_u[1])
    if n <= 2 then
        set cs_a = CS_Unit('otrb', 0.0, 0.0, "holder")
        set cs_u[0] = CS_Unit('opeo', 220.0, 0.0, "u0")
        set cs_u[1] = CS_Unit('opeo', 0.0, 220.0, "u1")
        call IssueTargetOrder(cs_u[0], "smart", cs_a)
        call TriggerSleepAction(2.0)
        call IssueTargetOrder(cs_u[1], "smart", cs_a)
        call TriggerSleepAction(2.0)
    elseif n <= 4 then
        set cs_a = CS_Unit('nzep', 0.0, 0.0, "holder")
        set cs_u[0] = CS_Unit('hfoo', 100.0, 0.0, "u0")
        set cs_u[1] = CS_Unit('hfoo', 0.0, 100.0, "u1")
        call IssueTargetOrder(cs_a, "load", cs_u[0])
        call TriggerSleepAction(1.0)
        call IssueTargetOrder(cs_a, "load", cs_u[1])
        call TriggerSleepAction(1.0)
    else
        call CS_Mine()
    endif
    if n == 2 then
        set cs_foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', cs_x - 400.0, cs_y, 0.0)
        set ip_made[ip_mades] = cs_foe
        set ip_mades = ip_mades + 1
        call PauseUnit(cs_foe, true)
        call IssueTargetOrder(cs_a, "attack", cs_foe)
    elseif n == 3 then
        call IssuePointOrder(cs_a, "move", cs_x + 1500.0, cs_y)
    endif
    call CS_Ready()
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set cs_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set cs_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call CS_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, function CS_Event)
    call CS_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function CS_Event)
    call CS_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function CS_Event)
    call CS_On(Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ATTACKED, function CS_Swing)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(cs_x, cs_y)
    call TimerStart(CreateTimer(), 0.05, true, function CS_Look)
    call IP_Begin(75.0)
endfunction

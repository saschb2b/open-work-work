//===========================================================================
// PROBE (#3097): what IssuePointOrderById answers for a building beside IssueBuildOrderById, at a free and a blocked site
// (ownbad, plainbad), for a building the Peasant has not (other, bownother) and for a Footman. The string forms name the
// building as UnitUI.slk does (name, nname; nameoth one the Peasant has not). Rows as in
// neutral-orders.j: the form, the answer, the issued events, the current order in the call and 1.5 s later.
// One run with both natives at the free site ended 1.29.2 in an access violation, so IssueBuildOrderById is left out there.
// Run: tools/oww.py parity point-build-answer --ensure --timeout 160
//
// globals
//     integer array pba_owner
//     integer array pba_type
//     string array pba_form
//     string array pba_order
//     integer pba_n = 0
//     integer pba_at = -1
//     unit pba_unit = null
//     unit pba_aim = null
//     string pba_log = ""
//     string pba_row = ""
//     real pba_x = 0.0
//     real pba_y = 0.0
//     timer pba_timer = null
// endglobals
//===========================================================================
function Pba_Add takes integer owner, integer id, string form, string order returns nothing
    set pba_owner[pba_n] = owner
    set pba_type[pba_n] = id
    set pba_form[pba_n] = form
    set pba_order[pba_n] = order
    set pba_n = pba_n + 1
endfunction

function Pba_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = " i"
    if GetTriggerUnit() != pba_unit then
        return
    endif
    if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = " p"
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = " t"
    endif
    set pba_log = pba_log + s + I2S(GetIssuedOrderId()) + "/" + I2S(GetPlayerId(GetTriggerPlayer()))
endfunction

function Pba_Give takes string form, string order returns boolean
    local integer id = OrderId(order)
    if order == "train" then
        set id = 'hfoo'
    elseif order == "research" then
        set id = 'Rhde'
    elseif order == "build" or order == "bad" then
        set id = 'hhou'
    endif
    if form == "i" then
        return IssueNeutralImmediateOrder(Player(0), pba_unit, order)
    elseif form == "iid" then
        return IssueNeutralImmediateOrderById(Player(0), pba_unit, id)
    elseif form == "p" then
        return IssueNeutralPointOrder(Player(0), pba_unit, order, 300.0, 0.0)
    elseif form == "pid" then
        return IssueNeutralPointOrderById(Player(0), pba_unit, id, 320.0, 0.0)
    elseif form == "far" then
        return IssueNeutralPointOrderById(Player(0), pba_unit, id, pba_x, pba_y)
    elseif form == "plain" then
        return IssuePointOrderById(pba_unit, id, pba_x, pba_y)
    elseif form == "ownbad" then
        return IssueBuildOrderById(pba_unit, id, 320.0, 0.0)
    elseif form == "plainbad" then
        return IssuePointOrderById(pba_unit, id, 320.0, 0.0)
    elseif form == "name" then
        return IssuePointOrder(pba_unit, "farm", pba_x, pba_y)
    elseif form == "nname" then
        return IssueNeutralPointOrder(Player(0), pba_unit, "farm", pba_x, pba_y)
    elseif form == "nameoth" then
        return IssuePointOrder(pba_unit, "orcbarracks", pba_x, pba_y)
    elseif form == "other" then
        return IssuePointOrderById(pba_unit, 'obar', pba_x, pba_y)
    elseif form == "bownother" then
        return IssueBuildOrderById(pba_unit, 'obar', pba_x, pba_y)
    elseif form == "own" then
        return IssueBuildOrderById(pba_unit, id, pba_x, pba_y)
    elseif form == "t" then
        return IssueNeutralTargetOrder(Player(0), pba_unit, order, pba_aim)
    endif
    return IssueNeutralTargetOrderById(Player(0), pba_unit, id, pba_aim)
endfunction

function Pba_After takes nothing returns nothing
    if pba_at >= 0 then
        call Preload(pba_row + " later=" + I2S(GetUnitCurrentOrder(pba_unit)) + " at " + R2SW(GetUnitX(pba_unit), 1, 0) + " aim=" + R2SW(GetWidgetLife(pba_aim), 1, 0))
        call RemoveUnit(pba_unit)
        call RemoveUnit(pba_aim)
    endif
    set pba_at = pba_at + 1
endfunction

function Pba_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Pba_Next takes nothing returns nothing
    local boolean b
    local integer aim = 1
    call Pba_After()
    if pba_at >= pba_n then
        call PauseTimer(pba_timer)
        call Preload("PROBE done S end")
        call PreloadGenEnd("point-build-answer.txt")
        return
    endif
    if pba_owner[pba_at] == 1 or pba_owner[pba_at] == 100 then
        set aim = 0
    endif
    set pba_unit = null
    set pba_log = ""
    set pba_aim = CreateUnit(Player(aim), 'hfoo', 300.0, 0.0, 180.0)
    call PauseUnit(pba_aim, true)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_SHARED_CONTROL, pba_owner[pba_at] == 100)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_SHARED_ADVANCED_CONTROL, pba_owner[pba_at] == 100)
    if pba_order[pba_at] == "build" and pba_form[pba_at] != "pid" then
        // Where a Farm has room; the Peasant starts beside it.
        set pba_unit = CreateUnit(Player(0), 'hhou', -1000.0, 0.0, 270.0)
        set pba_x = GetUnitX(pba_unit)
        set pba_y = GetUnitY(pba_unit)
        call RemoveUnit(pba_unit)
    endif
    set pba_unit = CreateUnit(Player(ModuloInteger(pba_owner[pba_at], 99)), pba_type[pba_at], 0.0, 0.0, 0.0)
    if IsUnitType(pba_unit, UNIT_TYPE_HERO) then
        call SetHeroLevel(pba_unit, 3, false)
        call SelectHeroSkill(pba_unit, 'AHtb')
        call SelectHeroSkill(pba_unit, 'AHtc')
        call SelectHeroSkill(pba_unit, 'AHfs')
    endif
    call SetUnitState(pba_unit, UNIT_STATE_MANA, 500.0)
    if pba_order[pba_at] == "build" and pba_form[pba_at] != "pid" then
        call SetUnitPosition(pba_unit, pba_x - 200.0, pba_y)
    endif
    set pba_log = ""
    set b = Pba_Give(pba_form[pba_at], pba_order[pba_at])
    set pba_row = "PROBE " + I2S(pba_at) + " " + I2S(pba_owner[pba_at]) + " " + UnitId2String(pba_type[pba_at]) + " " + pba_form[pba_at] + " " + pba_order[pba_at]
    if b then
        set pba_row = pba_row + " true"
    else
        set pba_row = pba_row + " false"
    endif
    set pba_row = pba_row + pba_log + " now=" + I2S(GetUnitCurrentOrder(pba_unit))
    set pba_log = ""
endfunction

// Orders beyond the four a stranger's unit takes. Owner 100 is Player(1) sharing the control of his units with Player(0).
function Pba_More takes integer owner returns nothing
    call Pba_Add(owner, 'hpea', "ownbad", "bad")
    call Pba_Add(owner, 'hpea', "plainbad", "bad")
    call Pba_Add(owner, 'hpea', "other", "build")
    call Pba_Add(owner, 'hpea', "bownother", "build")
    call Pba_Add(owner, 'hfoo', "plain", "build")
    call Pba_Add(owner, 'hfoo', "own", "build")
    call Pba_Add(owner, 'hpea', "plain", "build")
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
    call ForGroup(g, function Pba_Remove)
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
    call TriggerAddAction(t, function Pba_Event)
    call Pba_More(0)
    call Pba_Add(0, 'hpea', "name", "build")
    call Pba_Add(0, 'hpea', "nname", "build")
    call Pba_Add(0, 'hpea', "nameoth", "build")
    call Pba_Add(PLAYER_NEUTRAL_PASSIVE, 'ngme', "i", "stop")
    call Pba_Add(PLAYER_NEUTRAL_PASSIVE, 'ngme', "t", "smart")
    call Pba_Add(PLAYER_NEUTRAL_PASSIVE, 'ngme', "p", "move")
    set pba_timer = CreateTimer()
    call TimerStart(pba_timer, 1.5, true, function Pba_Next)
    set t = null
    set g = null
endfunction

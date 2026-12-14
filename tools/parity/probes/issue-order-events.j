//===========================================================================
// PROBE (issue #1274): do a script order's ISSUED_ORDER triggers run inside the Issue* native? Each case logs
// "call", gives the order, then logs "back" with the native's result; the three player-unit order triggers log
// "trig" with the event's order. Retail's IssuePointOrder ran the trigger between call and back. The cases cover
// every Issue* form and the Group* orders, a second after the map starts.
// Run: tools/oww.py parity tools/parity/probes/issue-order-events.j --record
//
// globals
//         unit ioe_foot = null
//         unit ioe_peon = null
//         unit ioe_foe = null
//         group ioe_group = null
// endglobals
//===========================================================================
function Ioe_Log takes nothing returns nothing
    call Preload("PROBE trig " + UnitId2String(GetUnitTypeId(GetTriggerUnit())) + " " + I2S(GetIssuedOrderId()))
endfunction

function Ioe_Back takes string what, boolean ok returns nothing
    call Preload("PROBE back " + what + " " + I2S(IntegerTertiaryOp(ok, 1, 0)))
endfunction

function Ioe_Cases takes nothing returns nothing
    call Preload("PROBE call immediate")
    call Ioe_Back("immediate", IssueImmediateOrder(ioe_foot, "stop"))
    call Preload("PROBE call immediate-id")
    call Ioe_Back("immediate-id", IssueImmediateOrderById(ioe_foot, 851993))
    call Preload("PROBE call point")
    call Ioe_Back("point", IssuePointOrder(ioe_foot, "move", -200.0, -200.0))
    call Preload("PROBE call point-id")
    call Ioe_Back("point-id", IssuePointOrderById(ioe_foot, 851986, -300.0, -200.0))
    call Preload("PROBE call point-loc")
    call Ioe_Back("point-loc", IssuePointOrderLoc(ioe_foot, "move", Location(-400.0, -200.0)))
    call Preload("PROBE call target")
    call Ioe_Back("target", IssueTargetOrder(ioe_foot, "attack", ioe_foe))
    call Preload("PROBE call target-id")
    call Ioe_Back("target-id", IssueTargetOrderById(ioe_foot, 851983, ioe_foe))
    call Preload("PROBE call build")
    call Ioe_Back("build", IssueBuildOrderById(ioe_peon, 'hhou', 300.0, -500.0))
    call Preload("PROBE call group-immediate")
    call Ioe_Back("group-immediate", GroupImmediateOrder(ioe_group, "stop"))
    call Preload("PROBE call group-point")
    call Ioe_Back("group-point", GroupPointOrder(ioe_group, "move", -200.0, -300.0))
    call Preload("PROBE call group-target")
    call Ioe_Back("group-target", GroupTargetOrder(ioe_group, "attack", ioe_foe))
    call Preload("PROBE done S end")
    call PreloadGenEnd("issueorder1274.txt")
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set ioe_foot = CreateUnit(Player(0), 'hfoo', -100.0, -100.0, 270.0)
    set ioe_peon = CreateUnit(Player(0), 'hpea', 100.0, -400.0, 270.0)
    set ioe_foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nfrl', -100.0, -700.0, 90.0)
    set ioe_group = CreateGroup()
    call GroupAddUnit(ioe_group, ioe_foot)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Ioe_Log)
    call TimerStart(CreateTimer(), 1.0, false, function Ioe_Cases)
endfunction

//===========================================================================
// PROBE (issue #1302): which repeated script orders fire their ISSUED_ORDER trigger again? Each case first moves the
// Footman to its own point (a fresh order), then gives the same order twice; "first" and "second" mark the calls, and
// the order triggers log "trig" with the event's order. 1.29.2 fired no trigger for a second identical attack on a
// unit (#1274's probe). Cases: stop, holdposition, move to a point, attack-move to a point, patrol, attack a unit (by
// string, then by string again), smart on a hostile unit, smart on a friendly unit (follow), move on a unit, and
// attack by string then by id. A second after the map starts, a tenth of a second apart.
// Run: tools/oww.py parity tools/parity/probes/repeat-order-events.j --record
//
// globals
//         unit roe_foot = null
//         unit roe_friend = null
//         unit roe_foe = null
//         integer roe_step = 0
//         real roe_x = -100.0
// endglobals
//===========================================================================
function Roe_Log takes nothing returns nothing
    call Preload("PROBE trig " + I2S(GetIssuedOrderId()))
endfunction

function Roe_Mark takes string what, boolean ok returns nothing
    call Preload("PROBE " + what + " " + I2S(IntegerTertiaryOp(ok, 1, 0)))
endfunction

function Roe_Fresh takes string name returns nothing
    set roe_x = roe_x - 40.0
    call Preload("PROBE case " + name)
    call IssuePointOrder(roe_foot, "move", roe_x, 0.0)
endfunction

function Roe_Step takes nothing returns nothing
    set roe_step = roe_step + 1
    if roe_step == 1 then
        call Roe_Fresh("stop")
        call Roe_Mark("first", IssueImmediateOrder(roe_foot, "stop"))
        call Roe_Mark("second", IssueImmediateOrder(roe_foot, "stop"))
    elseif roe_step == 2 then
        call Roe_Fresh("holdposition")
        call Roe_Mark("first", IssueImmediateOrder(roe_foot, "holdposition"))
        call Roe_Mark("second", IssueImmediateOrder(roe_foot, "holdposition"))
    elseif roe_step == 3 then
        call Roe_Fresh("move-point")
        call Roe_Mark("first", IssuePointOrder(roe_foot, "move", 300.0, 200.0))
        call Roe_Mark("second", IssuePointOrder(roe_foot, "move", 300.0, 200.0))
    elseif roe_step == 4 then
        call Roe_Fresh("attack-point")
        call Roe_Mark("first", IssuePointOrder(roe_foot, "attack", 300.0, 250.0))
        call Roe_Mark("second", IssuePointOrder(roe_foot, "attack", 300.0, 250.0))
    elseif roe_step == 5 then
        call Roe_Fresh("patrol")
        call Roe_Mark("first", IssuePointOrder(roe_foot, "patrol", 300.0, 300.0))
        call Roe_Mark("second", IssuePointOrder(roe_foot, "patrol", 300.0, 300.0))
    elseif roe_step == 6 then
        call Roe_Fresh("attack-unit")
        call Roe_Mark("first", IssueTargetOrder(roe_foot, "attack", roe_foe))
        call Roe_Mark("second", IssueTargetOrder(roe_foot, "attack", roe_foe))
    elseif roe_step == 7 then
        call Roe_Fresh("smart-foe")
        call Roe_Mark("first", IssueTargetOrder(roe_foot, "smart", roe_foe))
        call Roe_Mark("second", IssueTargetOrder(roe_foot, "smart", roe_foe))
    elseif roe_step == 8 then
        call Roe_Fresh("smart-friend")
        call Roe_Mark("first", IssueTargetOrder(roe_foot, "smart", roe_friend))
        call Roe_Mark("second", IssueTargetOrder(roe_foot, "smart", roe_friend))
    elseif roe_step == 9 then
        call Roe_Fresh("move-unit")
        call Roe_Mark("first", IssueTargetOrder(roe_foot, "move", roe_friend))
        call Roe_Mark("second", IssueTargetOrder(roe_foot, "move", roe_friend))
    elseif roe_step == 10 then
        call Roe_Fresh("attack-unit-id")
        call Roe_Mark("first", IssueTargetOrder(roe_foot, "attack", roe_foe))
        call Roe_Mark("second", IssueTargetOrderById(roe_foot, 851983, roe_foe))
    else
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("repeatorder1302.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set roe_foot = CreateUnit(Player(0), 'hfoo', -100.0, -100.0, 270.0)
    set roe_friend = CreateUnit(Player(0), 'hpea', 200.0, -100.0, 270.0)
    set roe_foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nfrl', -100.0, -900.0, 90.0)
    call PauseUnit(roe_foe, true)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Roe_Log)
    call TimerStart(CreateTimer(), 0.1, true, function Roe_Step)
endfunction

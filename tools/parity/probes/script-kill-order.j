//===========================================================================
// PROBE: where a computer's attackers' end of order falls among the events of a unit a script kills: its life limit
// (59), its widget's death (89), its own off order, its player's (20) and its own (53) death event. A computer's Footman
// attacks a Footman of Player 15 that KillUnit kills, 0.15 s later in each scene, so some kills fall between two
// swings. Then the same with RemoveUnit. "v" is the victim, "a" the attacker.
//
// globals
//     string seen = ""
//     unit victim = null
//     unit foe = null
//     integer scene = 0
//     trigger listener = null
//     timer clock = null
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function OnEvent takes nothing returns nothing
    local integer id = GetHandleId(GetTriggerEventId())
    set seen = seen + " " + I2S(id)
    if GetTriggerUnit() == victim then
        set seen = seen + "v"
    elseif GetTriggerUnit() == foe then
        set seen = seen + "a"
    endif
    if id >= 38 and id <= 40 then
        set seen = seen + "=" + I2S(GetIssuedOrderId())
    endif
endfunction

function Row takes string s returns nothing
    call P(s + ":" + seen)
    set seen = ""
endfunction

function New takes nothing returns nothing
    set victim = CreateUnit(Player(15), 'hfoo', 300.0, 300.0, 180.0)
    set foe = CreateUnit(Player(1), 'hfoo', 200.0, 300.0, 0.0)
    call IssueTargetOrder(foe, "attack", victim)
    call TriggerRegisterDeathEvent(listener, victim)
    call TriggerRegisterUnitEvent(listener, victim, EVENT_UNIT_DEATH)
    call TriggerRegisterUnitStateEvent(listener, victim, UNIT_STATE_LIFE, LESS_THAN, 1.0)
    set seen = ""
endfunction

function Clear takes nothing returns nothing
    call Row("  later")
    call RemoveUnit(foe)
    call RemoveUnit(victim)
endfunction

function Ends takes nothing returns nothing
    set seen = ""
    if scene > 10 then
        call RemoveUnit(victim)
        call Row("RemoveUnit " + I2S(scene - 10))
    else
        call KillUnit(victim)
        call Row("KillUnit " + I2S(scene))
    endif
    call TimerStart(clock, 1.0, false, function Clear)
endfunction

function Scene takes nothing returns nothing
    set scene = scene + 1
    if scene > 13 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("script-kill-order.txt")
        return
    endif
    call New()
    call TimerStart(clock, 1.0 + 0.15 * scene, false, function Ends)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set clock = CreateTimer()
    set listener = CreateTrigger()
    call TriggerAddAction(listener, function OnEvent)
    call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(listener, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TimerStart(CreateTimer(), 4.0, true, function Scene)
endfunction

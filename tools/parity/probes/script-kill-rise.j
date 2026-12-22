//===========================================================================
// PROBE: script-kill-order.j with a Tauren Chieftain whose Reincarnation brings it back: where its attacker's end of
// order falls among its life limit (59) and its widget's death (89), and whether the attacker goes on when it rises.
// "v" is the victim, "a" the attacker.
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
    set victim = CreateUnit(Player(15), 'Otch', 300.0, 300.0, 180.0)
    call SetHeroLevel(victim, 10, false)
    call SelectHeroSkill(victim, 'AOre')
    call PauseUnit(victim, true)
    set foe = CreateUnit(Player(1), 'hfoo', 200.0, 300.0, 0.0)
    call IssueTargetOrder(foe, "attack", victim)
    call TriggerRegisterDeathEvent(listener, victim)
    call TriggerRegisterUnitEvent(listener, victim, EVENT_UNIT_DEATH)
    call TriggerRegisterUnitStateEvent(listener, victim, UNIT_STATE_LIFE, LESS_THAN, 1.0)
    set seen = ""
endfunction

function Clear takes nothing returns nothing
    call Row("  9 s later, order " + I2S(GetUnitCurrentOrder(foe)) + ", life " + I2S(R2I(GetWidgetLife(victim))))
    call RemoveUnit(foe)
    call RemoveUnit(victim)
endfunction

function Ends takes nothing returns nothing
    set seen = ""
    call KillUnit(victim)
    call Row("KillUnit " + I2S(scene) + ", order " + I2S(GetUnitCurrentOrder(foe)))
    call TimerStart(clock, 9.0, false, function Clear)
endfunction

function Scene takes nothing returns nothing
    set scene = scene + 1
    if scene > 5 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("script-kill-rise.txt")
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
    call TimerStart(CreateTimer(), 12.0, true, function Scene)
endfunction

//===========================================================================
// PROBE (issue #923): when a unit's swings start and its hits land. Two 10 s scenes, one attacker of player 0 against
// a paused Footman of Neutral Hostile 128 east of it, both removed at the scene's end:
//     a1  a Forest Troll (nftr: missile, Cool1 1.6, dmgpt1 0.3, backSw1 0.3)
//     a2  a Grunt (ogru: normal, Cool1 1.6, dmgpt1 0.33, backSw1 0.64)
// Lines "aN swing T" (EVENT_PLAYER_UNIT_ATTACKED) and "aN hit T" (EVENT_UNIT_DAMAGED), T in hundredths of a second
// since the scene's order. Results: docs/games/warcraft-3/attack-swing-rate.md, "Whole ticks".
//
// globals
//     unit probe_unit = null
//     unit probe_target = null
//     integer probe_scene = 0
//     timer probe_clock = null
//     trigger probe_hit = null
// endglobals
//===========================================================================
function Probe_Time takes nothing returns string
    return I2S(R2I(TimerGetElapsed(probe_clock) * 100.0 + 0.5))
endfunction

function Probe_OnSwing takes nothing returns nothing
    if GetTriggerUnit() == probe_target then
        call Preload("PROBE a" + I2S(probe_scene + 1) + " swing " + Probe_Time())
    endif
endfunction

function Probe_OnHit takes nothing returns nothing
    call Preload("PROBE a" + I2S(probe_scene + 1) + " hit " + Probe_Time())
endfunction

function Probe_Next takes nothing returns nothing
    if probe_unit != null then
        call DestroyTrigger(probe_hit)
        call RemoveUnit(probe_unit)
        call RemoveUnit(probe_target)
        set probe_unit = null
        set probe_scene = probe_scene + 1
    endif
    if probe_scene >= 2 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("attack-tick-wait.txt")
        return
    endif
    if probe_scene == 0 then
        set probe_unit = CreateUnit(Player(0), 'nftr', -2900.0, -3300.0, 0.0)
    else
        set probe_unit = CreateUnit(Player(0), 'ogru', -2900.0, -3300.0, 0.0)
    endif
    set probe_target = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', -2772.0, -3300.0, 180.0)
    call PauseUnit(probe_target, true)
    set probe_hit = CreateTrigger()
    call TriggerRegisterUnitEvent(probe_hit, probe_target, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(probe_hit, function Probe_OnHit)
    call TimerStart(probe_clock, 100.0, false, null)
    call IssueTargetOrder(probe_unit, "attack", probe_target)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    set probe_clock = CreateTimer()
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function Probe_OnSwing)
    call TimerStart(CreateTimer(), 10.0, true, function Probe_Next)
    call Probe_Next()
endfunction

//===========================================================================
// PROBE (issue #1201): when 1.29.2's idle units scan for targets. Three scanners 900 apart from (-2600, -2880) on
// Lost Temple: a Forest Troll Berserker of Neutral Hostile (T) and two Footmen of player 1 (F, G). Every 1.537 s from
// 1.537 s a new Peasant of player 0 (100000 life) is created 300 east of each scanner; each scanner's
// EVENT_UNIT_ACQUIRED_TARGET is logged with the game time, the Peasant is removed and the scanner stopped. 40 rounds
// (62 s). The step is no multiple of 0.5 s, so the Peasants arrive at every point of a scanner's cycle.
// `python3 tools/oww.py parity tools/parity/probes/acquire-scan-phase.j --record` splices it into (4)LostTemple.w3m.
// The results (2026-12-14) are in docs/games/warcraft-3/neutral-creep-guard.md#acquisition-timing.
//
// globals
//     unit array probe_s
//     integer probe_k = 0
//     timer probe_clock = CreateTimer()
// endglobals
//===========================================================================
function Probe_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(probe_clock), 1, 3) + " " + s)
endfunction

function Probe_Who takes unit u returns string
    if u == probe_s[0] then
        return "T"
    elseif u == probe_s[1] then
        return "F"
    endif
    return "G"
endfunction

function Probe_Acquired takes nothing returns nothing
    local unit u = GetTriggerUnit()
    call Probe_Log("acq " + Probe_Who(u))
    call RemoveUnit(GetEventTargetUnit())
    call IssueImmediateOrder(u, "stop")
    set u = null
endfunction

function Probe_Round takes nothing returns nothing
    local integer i = 0
    local unit p
    set probe_k = probe_k + 1
    if probe_k > 40 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("acquire-scan-phase.txt")
        call PauseTimer(GetExpiredTimer())
        return
    endif
    call Probe_Log("round " + I2S(probe_k))
    loop
        exitwhen i >= 3
        set p = CreateUnit(Player(0), 'hpea', GetUnitX(probe_s[i]) + 300, GetUnitY(probe_s[i]), 180)
        call BlzSetUnitMaxHP(p, 100000)
        call SetWidgetLife(p, 100000)
        set i = i + 1
    endloop
    set p = null
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 0
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(probe_clock, 100000.0, false, null)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    loop
        exitwhen i >= 3
        if i == 0 then
            set probe_s[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nftb', -2600, -2880 + 900 * i, 0)
        else
            set probe_s[i] = CreateUnit(Player(1), 'hfoo', -2600, -2880 + 900 * i, 0)
        endif
        call TriggerRegisterUnitEvent(t, probe_s[i], EVENT_UNIT_ACQUIRED_TARGET)
        set i = i + 1
    endloop
    call TriggerAddAction(t, function Probe_Acquired)
    call TimerStart(CreateTimer(), 1.537, true, function Probe_Round)
endfunction

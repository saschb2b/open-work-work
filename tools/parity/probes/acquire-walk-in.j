//===========================================================================
// PROBE (issues #1338, #1340's Golem): how soon 1.29.2's idle units acquire an enemy that walks into their acquisition
// range. A Forest Troll Berserker of Neutral Hostile at (-2600, -2880) on Lost Temple. Every 2.137 s a new Peasant of
// player 0 (100000 life) is made 700 east of it and ordered to walk to it. A 0.01 s timer logs the first moment the
// Peasant is within the Troll's acquisition range (`in`), EVENT_UNIT_ACQUIRED_TARGET logs the acquisition and the
// distance then (`acq`); the Peasant is removed and the Troll stopped. 30 rounds (64 s). The step is no multiple of
// 0.5 s, so the Peasants enter at every point of the Troll's cycle: a 0.5 s scan gives delays spread from 0 to 0.5 s,
// a faster check or one run on range entry gives short ones. acquire-camp-walk.j does the same for a map's own camp.
// `python3 tools/oww.py parity tools/parity/probes/acquire-walk-in.j --record` splices it into (4)LostTemple.w3m.
// The results are in docs/games/warcraft-3/neutral-creep-guard.md#walking-into-range.
//
// globals
//     unit probe_s = null
//     unit probe_p = null
//     boolean probe_in = false
//     integer probe_k = 0
//     timer probe_clock = CreateTimer()
// endglobals
//===========================================================================
function Probe_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(probe_clock), 1, 3) + " " + s)
endfunction

function Probe_Dist takes nothing returns real
    local real dx = GetUnitX(probe_p) - GetUnitX(probe_s)
    local real dy = GetUnitY(probe_p) - GetUnitY(probe_s)
    return SquareRoot(dx * dx + dy * dy)
endfunction

function Probe_Acquired takes nothing returns nothing
    if probe_p != null and GetEventTargetUnit() == probe_p then
        call Probe_Log("acq T d=" + R2SW(Probe_Dist(), 1, 1))
        call RemoveUnit(probe_p)
        set probe_p = null
    endif
    call IssueImmediateOrder(probe_s, "stop")
endfunction

function Probe_Watch takes nothing returns nothing
    if probe_p != null and not probe_in and Probe_Dist() <= GetUnitAcquireRange(probe_s) then
        set probe_in = true
        call Probe_Log("in T d=" + R2SW(Probe_Dist(), 1, 1))
    endif
endfunction

function Probe_Round takes nothing returns nothing
    set probe_k = probe_k + 1
    if probe_k > 30 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("acquire-walk-in.txt")
        call PauseTimer(GetExpiredTimer())
        return
    endif
    call Probe_Log("round " + I2S(probe_k))
    if probe_p != null then
        call Probe_Log("miss T")
        call RemoveUnit(probe_p)
    endif
    set probe_p = CreateUnit(Player(0), 'hpea', GetUnitX(probe_s) + 700, GetUnitY(probe_s), 180)
    set probe_in = false
    call BlzSetUnitMaxHP(probe_p, 100000)
    call SetWidgetLife(probe_p, 100000)
    call IssuePointOrder(probe_p, "move", GetUnitX(probe_s), GetUnitY(probe_s))
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(probe_clock, 100000.0, false, null)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    set probe_s = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nftb', -2600, -2880, 0)
    call Probe_Log("scanner T acq=" + R2SW(GetUnitAcquireRange(probe_s), 1, 0))
    call TriggerRegisterUnitEvent(t, probe_s, EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(t, function Probe_Acquired)
    call TimerStart(CreateTimer(), 0.01, true, function Probe_Watch)
    call TimerStart(CreateTimer(), 2.137, true, function Probe_Round)
endfunction

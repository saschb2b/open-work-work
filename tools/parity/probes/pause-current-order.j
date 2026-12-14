//===========================================================================
// PROBE (issue #1454): a paused unit's current order. An idle Footman and one ordered to move far are paused by
// script 1 s in and unpaused 1 s later. Logged: both units' GetUnitCurrentOrder before the pause, right after
// PauseUnit(true), on each 0.05 s tick while paused, right after PauseUnit(false) and on each 0.05 s tick for 0.6 s
// after it, with the seconds since the unpause. 1.29.2 read 851973 (stunned) while paused and in the unpausing call,
// the old order 0.5 s later; the engine read the old order throughout.
// Run: tools/oww.py parity tools/parity/probes/pause-current-order.j --record
//
// globals
//         unit pco_idle = null
//         unit pco_mover = null
//         integer pco_tick = 0
//         timer pco_clock = null
// endglobals
//===========================================================================
function Pco_Log takes string what returns nothing
    call Preload("PROBE " + what + " t=" + R2SW(TimerGetElapsed(pco_clock), 1, 2) + " idle=" + I2S(GetUnitCurrentOrder(pco_idle)) + " mover=" + I2S(GetUnitCurrentOrder(pco_mover)) + " paused=" + I2S(IntegerTertiaryOp(IsUnitPaused(pco_mover), 1, 0)))
endfunction

// Ticks 0.05 s apart from the start: 20 pauses both, 40 unpauses both, 52 ends; each tick between logs.
function Pco_Tick takes nothing returns nothing
    set pco_tick = pco_tick + 1
    if pco_tick == 20 then
        call Pco_Log("before")
        call PauseUnit(pco_idle, true)
        call PauseUnit(pco_mover, true)
        call Pco_Log("paused")
    elseif pco_tick == 40 then
        call Pco_Log("still")
        call PauseUnit(pco_idle, false)
        call PauseUnit(pco_mover, false)
        call TimerStart(pco_clock, 1000.0, false, null)
        call Pco_Log("unpaused")
    elseif pco_tick == 52 then
        call PauseTimer(GetExpiredTimer())
        call Pco_Log("last")
        call Preload("PROBE done S end")
        call PreloadGenEnd("pauseorder1454.txt")
    elseif pco_tick > 20 then
        call Pco_Log("tick")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set pco_clock = CreateTimer()
    call TimerStart(pco_clock, 1000.0, false, null)
    set pco_idle = CreateUnit(Player(0), 'hfoo', -400.0, 0.0, 270.0)
    set pco_mover = CreateUnit(Player(0), 'hfoo', 400.0, -1200.0, 90.0)
    call IssuePointOrder(pco_mover, "move", 400.0, 1800.0)
    call TimerStart(CreateTimer(), 0.05, true, function Pco_Tick)
endfunction

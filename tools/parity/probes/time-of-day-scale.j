// #2346 on TFT Lost Temple. Read the setter immediately, then sample the clock after a one-second interval.
// globals
//     integer cs_step = 0
//     real cs_start
// endglobals

function CS_Log takes string label returns nothing
    local real hour = GetFloatGameState(GAME_STATE_TIME_OF_DAY)
    call Preload("PROBE " + label + " step=" + I2S(cs_step) + " rate=" + R2SW(GetTimeOfDayScale(), 1, 6) + " hour=" + R2SW(hour, 1, 6) + " delta=" + R2SW(hour - cs_start, 1, 6))
endfunction

function CS_Step takes nothing returns nothing
    call CS_Log("interval")
    set cs_step = cs_step + 1
    if cs_step == 1 then
        call SetTimeOfDayScale(0.5)
    elseif cs_step == 2 then
        call SetTimeOfDayScale(2.0)
    elseif cs_step == 3 then
        call SetTimeOfDayScale(0.0)
    elseif cs_step == 4 then
        call SetTimeOfDayScale(-1.0)
    elseif cs_step == 5 then
        call SetTimeOfDayScale(-0.5)
    elseif cs_step == 6 then
        call SuspendTimeOfDay(true)
        call SetTimeOfDayScale(2.0)
    elseif cs_step == 7 then
        call SuspendTimeOfDay(false)
    elseif cs_step == 8 then
        call SetTimeOfDayScale(-2.0)
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.05)
    else
        call Preload("PROBE done S end")
        call PreloadGenEnd("clock-scale.txt")
        call DestroyTimer(GetExpiredTimer())
        return
    endif
    set cs_start = GetFloatGameState(GAME_STATE_TIME_OF_DAY)
    call CS_Log("set")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 10.0)
    set cs_start = GetFloatGameState(GAME_STATE_TIME_OF_DAY)
    call CS_Log("default")
    call TimerStart(CreateTimer(), 1.0, true, function CS_Step)
endfunction

// Same elapsed time with different timer start orders. A centisecond is exact on both clocks.
// globals
//     effect clockArt
//     integer clockTick = 0
// endglobals

function ClockOther takes nothing returns nothing
    call Preload("PROBE other " + R2S(BlzGetLocalSpecialEffectX(clockArt)))
endfunction

function ClockSample takes nothing returns nothing
    if clockTick == 0 then
        set clockArt = AddSpecialEffect("", 101., 202.)
        call DestroyEffect(clockArt)
        call TimerStart(CreateTimer(), 5., false, function ClockOther)
    endif
    if clockTick >= 498 then
        call Preload("PROBE shared" + I2S(clockTick) + " " + R2S(BlzGetLocalSpecialEffectX(clockArt)))
    endif
    set clockTick = clockTick + 1
    if clockTick == 506 then
        call DestroyTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("effect-clock.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.01, true, function ClockSample)
endfunction

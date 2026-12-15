// Destroy one effect per tick, then report the first zero read for each age.
// globals
//     effect array expArt
//     integer expTick = 0
// endglobals

function ExpSample takes nothing returns nothing
    local integer i = 0
    if expTick < 16 then
        set expArt[expTick] = AddSpecialEffect("", 101., 202.)
        call DestroyEffect(expArt[expTick])
    endif
    loop
        exitwhen i >= 16
        if expTick >= 144 and expArt[i] != null and BlzGetLocalSpecialEffectX(expArt[i]) == 0. then
            call Preload("PROBE age" + I2S(i) + " " + I2S(expTick - i))
            set expArt[i] = null
        endif
        set i = i + 1
    endloop
    set expTick = expTick + 1
    if expTick == 192 then
        call DestroyTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("effect-expiry.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.03125, true, function ExpSample)
endfunction

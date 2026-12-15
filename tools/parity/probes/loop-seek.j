// #2017. Import a mono tones.wav with four one-second bands at 431, 661, 877 and 1111 Hz.
// globals
//     sound loopVoice = null
//     integer loopTick = 0
// endglobals

function LoopTick takes nothing returns nothing
    set loopTick = loopTick + 1
    if loopTick == 2 then
        call StartSound(loopVoice)
    elseif loopTick == 7 then
        call SetSoundPlayPosition(loopVoice, 2500)
    elseif loopTick == 10 then
        call SetSoundPlayPosition(loopVoice, 500)
    elseif loopTick == 15 then
        call StopSound(loopVoice, false, false)
        call Preload("PROBE done S end")
        call PreloadGenEnd("loop-seek.txt")
    endif
    if GetSoundIsPlaying(loopVoice) then
        call Preload("PROBE playing I " + I2S(loopTick))
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call StopMusic(false)
    call ClearMapMusic()
    call StopSoundBJ(bj_dayAmbientSound, false)
    call StopSoundBJ(bj_nightAmbientSound, false)
    set loopVoice = CreateSound("tones.wav", true, false, false, 10, 10, "")
    call SetSoundVolume(loopVoice, 127)
    call TimerStart(CreateTimer(), 1.0, true, function LoopTick)
endfunction

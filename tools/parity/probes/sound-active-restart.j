// #1963. Bits are Error, Hint, Warning, GoodJob. Each phase starts all four handles.
// Warm up, repeat at +0.5 s, repeat at +1 s, then explicitly stop before repeating at +1 s.
// Sample away from file ends. Retail varied at 2.0 s for Hint and 2.6 s for GoodJob.
// globals
//     sound array voice
//     integer tick = 0
// endglobals

function RC_State takes nothing returns string
    local integer i = 0
    local string bits = ""
    loop
        exitwhen i == 4
        if GetSoundIsPlaying(voice[i]) then
            set bits = bits + "1"
        else
            set bits = bits + "0"
        endif
        set i = i + 1
    endloop
    return bits
endfunction

function RC_Tick takes nothing returns nothing
    local integer i = 0
    local integer phase = ModuloInteger(tick, 50)
    if phase == 0 or phase == 5 or tick == 60 or phase == 15 or tick == 124 or tick == 132 or tick == 176 or tick == 182 then
        call Preload("PROBE " + I2S(tick) + " " + RC_State())
    endif
    loop
        exitwhen i == 4
        if phase == 0 or tick == 55 or tick == 110 or tick == 160 then
            if tick == 160 then
                call StopSound(voice[i], false, false)
            endif
            call StartSound(voice[i])
        endif
        set i = i + 1
    endloop
    if tick == 190 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("restart-control.txt")
    endif
    set tick = tick + 1
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call StopMusic(false)
    set voice[0] = CreateSound("Sound\\Interface\\Error.wav", false, false, false, 10, 10, "")
    set voice[1] = CreateSound("Sound\\Interface\\Hint.wav", false, false, false, 10, 10, "")
    set voice[2] = CreateSound("Sound\\Interface\\Warning.wav", false, false, false, 10, 10, "")
    set voice[3] = CreateSound("Sound\\Interface\\GoodJob.wav", false, false, false, 10, 10, "")
    call TimerStart(CreateTimer(), 0.1, true, function RC_Tick)
endfunction

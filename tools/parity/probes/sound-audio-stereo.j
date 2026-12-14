// Sound natives heard, not read back, on a stereo file: record both engines' audio with tools/parity/probes/sound-record.py
// and cut it with sound-cut.py by the EV rows' times. One event every 3.5 s, all of Hint.wav (2006 ms) unless named:
// volume, pitch, StopSound with and without a fade, copies of one file started together, a looping sound stopped after
// 2.2 s, one handle started twice. A stereo file never plays as a 3D sound in 1.29.2 (EV11 to EV18 are silent there);
// the mono probe sound-audio-mono.j is the one to read levels from.
// globals
//     timer snd_clock = null
//     timer snd_poll = null
//     real array ev_at
//     integer array ev_id
//     integer ev_n = 0
//     integer ev_done = 0
//     sound array snd_h
//     real snd_cx = 0.0
//     real snd_cy = 0.0
// endglobals

function Snd_T takes nothing returns string
    return R2SW(TimerGetElapsed(snd_clock), 1, 2)
endfunction

function Snd_Log takes string s returns nothing
    call Preload("PROBE t=" + Snd_T() + " " + s)
endfunction

function Snd_Sched takes real at, integer id returns nothing
    set ev_at[ev_n] = at
    set ev_id[ev_n] = id
    set ev_n = ev_n + 1
endfunction

function Snd_Hint takes nothing returns sound
    return CreateSound("Sound\\Interface\\Hint.wav", false, false, false, 10, 10, "")
endfunction

function Snd_Hint3D takes real dx, real dy returns sound
    local sound s = CreateSound("Sound\\Interface\\Hint.wav", false, true, false, 10, 10, "")
    call SetSoundDistances(s, 600.0, 10000.0)
    call SetSoundDistanceCutoff(s, 10000.0)
    call SetSoundPosition(s, snd_cx + dx, snd_cy + dy, 0.0)
    return s
endfunction

function Snd_Event takes integer id returns nothing
    local sound s
    local integer i
    call Snd_Log("EV " + I2S(id))
    if id == 1 then
        set s = Snd_Hint()
        call StartSound(s)
    elseif id == 2 then
        set s = Snd_Hint()
        call SetSoundVolume(s, 64)
        call StartSound(s)
    elseif id == 3 then
        set s = Snd_Hint()
        call SetSoundVolume(s, 30)
        call StartSound(s)
    elseif id == 4 then
        set s = Snd_Hint()
        call SetSoundPitch(s, 2.0)
        call StartSound(s)
    elseif id == 5 then
        set s = Snd_Hint()
        call SetSoundPitch(s, 0.5)
        call StartSound(s)
    elseif id == 6 then
        set snd_h[0] = Snd_Hint()
        call StartSound(snd_h[0])
        call Snd_Sched(TimerGetElapsed(snd_clock) + 0.5, 106)
    elseif id == 106 then
        call StopSound(snd_h[0], false, false)
    elseif id == 7 then
        set snd_h[1] = CreateSound("Sound\\Interface\\Hint.wav", false, false, false, 10, 1000, "")
        call StartSound(snd_h[1])
        call Snd_Sched(TimerGetElapsed(snd_clock) + 0.5, 107)
    elseif id == 107 then
        call StopSound(snd_h[1], false, true)
    elseif id == 8 then
        set i = 0
        loop
            exitwhen i >= 2
            set s = Snd_Hint()
            call StartSound(s)
            set i = i + 1
        endloop
    elseif id == 9 then
        set i = 0
        loop
            exitwhen i >= 8
            set s = Snd_Hint()
            call StartSound(s)
            set i = i + 1
        endloop
    elseif id == 10 then
        set s = Snd_Hint()
        call StartSound(s)
        call Snd_Sched(TimerGetElapsed(snd_clock) + 0.1, 110)
    elseif id == 110 then
        set s = Snd_Hint()
        call StartSound(s)
    elseif id == 11 then
        call StartSound(Snd_Hint3D(0.0, 0.0))
    elseif id == 12 then
        call StartSound(Snd_Hint3D(1500.0, 0.0))
    elseif id == 13 then
        call StartSound(Snd_Hint3D(3000.0, 0.0))
    elseif id == 14 then
        call StartSound(Snd_Hint3D(6000.0, 0.0))
    elseif id == 15 then
        call StartSound(Snd_Hint3D(-2500.0, 0.0))
    elseif id == 16 then
        call StartSound(Snd_Hint3D(2500.0, 0.0))
    elseif id == 17 then
        set s = Snd_Hint3D(3000.0, 0.0)
        call SetSoundDistances(s, 2000.0, 10000.0)
        call StartSound(s)
    elseif id == 18 then
        set s = Snd_Hint3D(3000.0, 0.0)
        call SetSoundDistanceCutoff(s, 2000.0)
        call StartSound(s)
    elseif id == 19 then
        set snd_h[2] = CreateSound("Sound\\Interface\\BattleNetTick.wav", true, false, false, 10, 10, "")
        call StartSound(snd_h[2])
        call Snd_Sched(TimerGetElapsed(snd_clock) + 2.2, 119)
    elseif id == 119 then
        call StopSound(snd_h[2], false, false)
    elseif id == 20 then
        set s = Snd_Hint()
        call StartSound(s)
        call Snd_Sched(TimerGetElapsed(snd_clock) + 0.3, 120)
        set snd_h[3] = s
    elseif id == 120 then
        call StartSound(snd_h[3])
    elseif id == 99 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("sound-audio-stereo.txt")
    endif
endfunction

function Snd_Poll takes nothing returns nothing
    local integer i = ev_done
    local integer k
    // events run in schedule order; a sub-event scheduled while polling is appended and picked up later
    loop
        exitwhen i >= ev_n
        if ev_at[i] <= TimerGetElapsed(snd_clock) and ev_id[i] != 0 then
            set k = ev_id[i]
            set ev_id[i] = 0
            call Snd_Event(k)
        endif
        set i = i + 1
    endloop
endfunction

function Probe_Start takes nothing returns nothing
    local integer k = 1
    call PreloadGenClear()
    call PreloadGenStart()
    call StopMusic(false)
    call ClearMapMusic()
    set snd_clock = CreateTimer()
    call TimerStart(snd_clock, 1000.0, false, null)
    set snd_cx = GetCameraTargetPositionX()
    set snd_cy = GetCameraTargetPositionY()
    call Snd_Log("camera target " + R2S(snd_cx) + " " + R2S(snd_cy))
    loop
        exitwhen k > 20
        call Snd_Sched(3.0 + 3.5 * (k - 1), k)
        set k = k + 1
    endloop
    call Snd_Sched(3.0 + 3.5 * 20 + 3.0, 99)
    set snd_poll = CreateTimer()
    call TimerStart(snd_poll, 0.02, true, function Snd_Poll)
endfunction

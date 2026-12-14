// Sound natives heard, not read back, on a MONO file (Error.wav, 614 ms; a stereo file never plays as a 3D sound in
// 1.29.2): record the run's audio (tools/parity/probes/sound-record.py) and measure each EV row's onset, length, level and left/right
// balance from a 50 ms RMS envelope. The volume ladder, copies of one file started together, apart or on one
// handle, 3D distance and panning, the distance cutoff, a pitch, StopSound with and without a fade, and a fade in.
// The EV rows carry the probe-clock time of each event, so a recording is cut by them.
// globals
//     timer snd_clock = null
//     timer snd_poll = null
//     real array ev_at
//     integer array ev_id
//     integer ev_n = 0
//     integer ev_done = 0
//     sound array snd_h
//     real snd_t = 3.0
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

function Snd_Add takes integer id, real gap returns nothing
    call Snd_Sched(snd_t, id)
    set snd_t = snd_t + gap
endfunction

function Snd_Err takes nothing returns sound
    return CreateSound("Sound\\Interface\\Error.wav", false, false, false, 10, 10, "")
endfunction

function Snd_Err3D takes real dx, real dy returns sound
    local sound s = CreateSound("Sound\\Interface\\Error.wav", false, true, false, 10, 10, "")
    call SetSoundDistances(s, 600.0, 10000.0)
    call SetSoundDistanceCutoff(s, 10000.0)
    call SetSoundPosition(s, snd_cx + dx, snd_cy + dy, 0.0)
    return s
endfunction

function Snd_Thunder takes integer fin, integer fout returns sound
    return CreateSound("Abilities\\Spells\\Human\\ThunderClap\\ThunderClapCaster.wav", false, false, false, fin, fout, "")
endfunction

function Snd_Vol takes integer v returns nothing
    local sound s = Snd_Err()
    call SetSoundVolume(s, v)
    call StartSound(s)
endfunction

function Snd_Event takes integer id returns nothing
    local sound s
    local integer i
    call Snd_Log("EV " + I2S(id))
    if id == 1 then
        call StartSound(Snd_Err())
    elseif id >= 2 and id <= 8 then
        // volume ladder 127 100 64 32 16 8 0
        if id == 2 then
            call Snd_Vol(127)
        elseif id == 3 then
            call Snd_Vol(100)
        elseif id == 4 then
            call Snd_Vol(64)
        elseif id == 5 then
            call Snd_Vol(32)
        elseif id == 6 then
            call Snd_Vol(16)
        elseif id == 7 then
            call Snd_Vol(8)
        else
            call Snd_Vol(0)
        endif
    elseif id == 9 then
        set i = 0
        loop
            exitwhen i >= 2
            call StartSound(Snd_Err())
            set i = i + 1
        endloop
    elseif id == 10 then
        set i = 0
        loop
            exitwhen i >= 4
            call StartSound(Snd_Err())
            set i = i + 1
        endloop
    elseif id == 11 then
        call StartSound(Snd_Err())
        call Snd_Sched(TimerGetElapsed(snd_clock) + 0.15, 111)
    elseif id == 111 then
        call StartSound(Snd_Err())
    elseif id == 12 then
        call StartSound(Snd_Err())
        call Snd_Sched(TimerGetElapsed(snd_clock) + 0.15, 112)
        call Snd_Sched(TimerGetElapsed(snd_clock) + 0.30, 112)
        call Snd_Sched(TimerGetElapsed(snd_clock) + 0.45, 112)
    elseif id == 112 then
        call StartSound(Snd_Err())
    elseif id == 13 then
        set snd_h[0] = Snd_Err()
        call StartSound(snd_h[0])
        call Snd_Sched(TimerGetElapsed(snd_clock) + 0.15, 113)
        call Snd_Sched(TimerGetElapsed(snd_clock) + 0.30, 113)
        call Snd_Sched(TimerGetElapsed(snd_clock) + 0.45, 113)
    elseif id == 113 then
        call StartSound(snd_h[0])
    elseif id >= 14 and id <= 22 then
        // 3D distance ladder from the camera target: 0 200 400 600 900 1200 1500 2000 3000
        if id == 14 then
            call StartSound(Snd_Err3D(0.0, 0.0))
        elseif id == 15 then
            call StartSound(Snd_Err3D(200.0, 0.0))
        elseif id == 16 then
            call StartSound(Snd_Err3D(400.0, 0.0))
        elseif id == 17 then
            call StartSound(Snd_Err3D(600.0, 0.0))
        elseif id == 18 then
            call StartSound(Snd_Err3D(900.0, 0.0))
        elseif id == 19 then
            call StartSound(Snd_Err3D(1200.0, 0.0))
        elseif id == 20 then
            call StartSound(Snd_Err3D(1500.0, 0.0))
        elseif id == 21 then
            call StartSound(Snd_Err3D(2000.0, 0.0))
        else
            call StartSound(Snd_Err3D(3000.0, 0.0))
        endif
    elseif id == 23 then
        call StartSound(Snd_Err3D(-800.0, 0.0))
    elseif id == 24 then
        call StartSound(Snd_Err3D(800.0, 0.0))
    elseif id == 25 then
        set s = Snd_Err3D(900.0, 0.0)
        call SetSoundDistances(s, 1200.0, 10000.0)
        call StartSound(s)
    elseif id == 26 then
        set s = Snd_Err3D(400.0, 0.0)
        call SetSoundDistanceCutoff(s, 300.0)
        call StartSound(s)
    elseif id == 27 then
        set s = Snd_Err()
        call SetSoundPitch(s, 1.5)
        call StartSound(s)
    elseif id == 28 then
        set snd_h[1] = Snd_Thunder(10, 10)
        call StartSound(snd_h[1])
        call Snd_Sched(TimerGetElapsed(snd_clock) + 0.5, 128)
    elseif id == 128 then
        call StopSound(snd_h[1], false, false)
    elseif id == 29 then
        set snd_h[2] = Snd_Thunder(10, 1000)
        call StartSound(snd_h[2])
        call Snd_Sched(TimerGetElapsed(snd_clock) + 0.5, 129)
    elseif id == 129 then
        call StopSound(snd_h[2], false, true)
    elseif id == 30 then
        set s = Snd_Thunder(2000, 10)
        call StartSound(s)
    elseif id == 31 then
        set s = Snd_Thunder(10, 10)
        call StartSound(s)
    elseif id == 99 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("sound-audio-mono.txt")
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

function Snd_ClearCreeps takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local integer p = 1
    loop
        exitwhen p > 27
        call GroupEnumUnitsOfPlayer(g, Player(p), null)
        loop
            set u = FirstOfGroup(g)
            exitwhen u == null
            call GroupRemoveUnit(g, u)
            call RemoveUnit(u)
        endloop
        set p = p + 1
    endloop
    call DestroyGroup(g)
endfunction

function Probe_Start takes nothing returns nothing
    local integer k = 1
    call Snd_ClearCreeps()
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
        exitwhen k > 31
        if k >= 28 then
            call Snd_Add(k, 6.0)
        else
            call Snd_Add(k, 2.5)
        endif
        set k = k + 1
    endloop
    call Snd_Add(99, 1.0)
    set snd_poll = CreateTimer()
    call TimerStart(snd_poll, 0.02, true, function Snd_Poll)
endfunction

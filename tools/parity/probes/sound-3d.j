// 3D sounds heard: where a mono sound (Error.wav, 614 ms) is placed against the camera target decides whether it
// plays and how loud: SetSoundPosition at offsets from the target, SetSoundDistances, SetSoundDistanceCutoff, the
// default distances, a height. Record the run's audio (tools/parity/probes/sound-record.py)
// and cut it by the EV rows' times; EV 100 is a 2D warm-up that loads the file (the first use of a file is lost natively, #1926).
// globals
//     timer snd_clock = null
//     timer snd_poll = null
//     real array ev_at
//     integer array ev_id
//     integer ev_n = 0
//     integer ev_done = 0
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

function Snd_P takes real dx, real dy, real z, real mn, real mx, real cut returns sound
    local sound s
    set snd_cx = GetCameraTargetPositionX()
    set snd_cy = GetCameraTargetPositionY()
    call Snd_Log("camera target " + R2S(snd_cx) + " " + R2S(snd_cy) + " eye " + R2S(GetCameraEyePositionX()) + " " + R2S(GetCameraEyePositionY()))
    set s = CreateSound("Sound\\Interface\\Error.wav", false, true, false, 10, 10, "")
    if mn > 0.0 then
        call SetSoundDistances(s, mn, mx)
    endif
    if cut > 0.0 then
        call SetSoundDistanceCutoff(s, cut)
    endif
    call SetSoundPosition(s, snd_cx + dx, snd_cy + dy, z)
    return s
endfunction

function Snd_Event takes integer id returns nothing
    call Snd_Log("EV " + I2S(id))
    if id == 100 then
        call StartSound(CreateSound("Sound\\Interface\\Error.wav", false, false, false, 10, 10, ""))
    elseif id == 1 then
        call StartSound(Snd_P(0.0, 0.0, 0.0, 600.0, 10000.0, 10000.0))
    elseif id == 2 then
        call StartSound(Snd_P(0.0, 0.0, 0.0, 600.0, 10000.0, 10000.0))
    elseif id == 3 then
        call StartSound(Snd_P(50.0, 0.0, 0.0, 600.0, 10000.0, 10000.0))
    elseif id == 4 then
        call StartSound(Snd_P(100.0, 0.0, 0.0, 600.0, 10000.0, 10000.0))
    elseif id == 5 then
        call StartSound(Snd_P(200.0, 0.0, 0.0, 600.0, 10000.0, 10000.0))
    elseif id == 6 then
        call StartSound(Snd_P(400.0, 0.0, 0.0, 600.0, 10000.0, 10000.0))
    elseif id == 7 then
        call StartSound(Snd_P(800.0, 0.0, 0.0, 600.0, 10000.0, 10000.0))
    elseif id == 8 then
        call StartSound(Snd_P(1500.0, 0.0, 0.0, 600.0, 10000.0, 10000.0))
    elseif id == 9 then
        call StartSound(Snd_P(2000.0, 0.0, 0.0, 10000.0, 20000.0, 20000.0))
    elseif id == 10 then
        call StartSound(Snd_P(6000.0, 0.0, 0.0, 10000.0, 20000.0, 20000.0))
    elseif id == 11 then
        call StartSound(Snd_P(0.0, 300.0, 0.0, 600.0, 10000.0, 10000.0))
    elseif id == 12 then
        call StartSound(Snd_P(0.0, -300.0, 0.0, 600.0, 10000.0, 10000.0))
    elseif id == 13 then
        call StartSound(Snd_P(0.0, 0.0, 300.0, 600.0, 10000.0, 10000.0))
    elseif id == 14 then
        call StartSound(Snd_P(0.0, 0.0, 0.0, 10.0, 100.0, 100.0))
    elseif id == 15 then
        call StartSound(Snd_P(0.0, 0.0, 0.0, 0.0, 0.0, 0.0))
    elseif id == 16 then
        call StartSound(Snd_P(600.0, 0.0, 0.0, 0.0, 0.0, 0.0))
    elseif id == 17 then
        call StartSound(Snd_P(-1200.0, 0.0, 0.0, 0.0, 0.0, 0.0))
    elseif id == 99 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("sound-3d.txt")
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
    call SetCameraPosition(0.0, 0.0)
    call Snd_Log("camera target " + R2S(snd_cx) + " " + R2S(snd_cy))
    call Snd_Add(100, 2.5)
    set k = 1
    loop
        exitwhen k > 17
        call Snd_Add(k, 2.5)
        set k = k + 1
    endloop
    call Snd_Add(99, 1.0)
    set snd_poll = CreateTimer()
    call TimerStart(snd_poll, 0.02, true, function Snd_Poll)
endfunction

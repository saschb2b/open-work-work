// The music natives heard: record the run's audio (tools/parity/probes/sound-record.py) and read the music's level over
// time around each EV row (a 50 ms RMS envelope): PlayMusic, StopMusic without and with a fade, ResumeMusic (the
// same track or the next), SetMusicVolume, PlayMusicEx's start position and fade in, and the music volume group.
// Each EV row carries the probe-clock time of its call.
// globals
//     timer snd_clock = null
//     timer snd_poll = null
//     real array ev_at
//     integer array ev_id
//     integer ev_n = 0
// endglobals

function Mus_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(snd_clock), 1, 2) + " " + s)
endfunction

function Mus_Sched takes real at, integer id returns nothing
    set ev_at[ev_n] = at
    set ev_id[ev_n] = id
    set ev_n = ev_n + 1
endfunction

function Mus_Event takes integer id returns nothing
    call Mus_Log("EV " + I2S(id))
    if id == 1 then
        call PlayMusic("Sound\\Music\\mp3Music\\Human1.mp3")
    elseif id == 2 then
        call StopMusic(false)
    elseif id == 3 then
        call ResumeMusic()
    elseif id == 4 then
        call StopMusic(true)
    elseif id == 5 then
        call ResumeMusic()
    elseif id == 6 then
        call SetMusicVolume(64)
    elseif id == 7 then
        call SetMusicVolume(127)
    elseif id == 8 then
        call StopMusic(false)
    elseif id == 9 then
        call PlayMusicEx("Sound\\Music\\mp3Music\\Human1.mp3", 30000, 4000)
    elseif id == 10 then
        call StopMusic(false)
    elseif id == 11 then
        call PlayMusic("Sound\\Music\\mp3Music\\Human1.mp3")
    elseif id == 12 then
        call VolumeGroupSetVolume(SOUND_VOLUMEGROUP_MUSIC, 0.5)
    elseif id == 13 then
        call VolumeGroupReset()
    elseif id == 14 then
        call SetMusicVolume(0)
    elseif id == 15 then
        call SetMusicVolume(127)
    elseif id == 16 then
        call StopMusic(false)
    elseif id == 99 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("sound-music.txt")
    endif
endfunction

function Mus_Poll takes nothing returns nothing
    local integer i = 0
    local integer k
    loop
        exitwhen i >= ev_n
        if ev_at[i] <= TimerGetElapsed(snd_clock) and ev_id[i] != 0 then
            set k = ev_id[i]
            set ev_id[i] = 0
            call Mus_Event(k)
        endif
        set i = i + 1
    endloop
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call StopMusic(false)
    call ClearMapMusic()
    set snd_clock = CreateTimer()
    call TimerStart(snd_clock, 1000.0, false, null)
    call Mus_Sched(3.0, 1)
    call Mus_Sched(10.0, 2)
    call Mus_Sched(14.0, 3)
    call Mus_Sched(20.0, 4)
    call Mus_Sched(26.0, 5)
    call Mus_Sched(32.0, 6)
    call Mus_Sched(38.0, 7)
    call Mus_Sched(44.0, 8)
    call Mus_Sched(47.0, 9)
    call Mus_Sched(56.0, 10)
    call Mus_Sched(59.0, 11)
    call Mus_Sched(65.0, 12)
    call Mus_Sched(71.0, 13)
    call Mus_Sched(77.0, 14)
    call Mus_Sched(81.0, 15)
    call Mus_Sched(85.0, 16)
    call Mus_Sched(88.0, 99)
    set snd_poll = CreateTimer()
    call TimerStart(snd_poll, 0.02, true, function Mus_Poll)
endfunction

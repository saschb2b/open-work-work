// JASS sound natives read back on both engines: GetSoundFileDuration, GetSoundDuration, GetSoundIsPlaying and
// GetSoundIsLoading over a sound's life, copies of one file at once, StopSound, KillSoundWhenDone, SetSoundDuration,
// 3D distance cutoff, looping, label sounds. Each PROBE row carries the game time of the observation.
// globals
//     timer snd_clock = null
//     timer snd_poll = null
//     sound array snd_watch
//     string array snd_name
//     boolean array snd_last
//     boolean array snd_lastload
//     integer snd_count = 0
//     sound array snd_dup
//     integer snd_step = 0
// endglobals

function Snd_T takes nothing returns string
    return R2SW(TimerGetElapsed(snd_clock), 1, 2)
endfunction

function Snd_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Snd_Log takes string s returns nothing
    call Preload("PROBE t=" + Snd_T() + " " + s)
endfunction

function Snd_Watch takes sound s, string name returns nothing
    set snd_watch[snd_count] = s
    set snd_name[snd_count] = name
    set snd_last[snd_count] = GetSoundIsPlaying(s)
    set snd_lastload[snd_count] = GetSoundIsLoading(s)
    call Snd_Log(name + " watch playing=" + Snd_B(snd_last[snd_count]) + " loading=" + Snd_B(snd_lastload[snd_count]) + " dur=" + I2S(GetSoundDuration(s)))
    set snd_count = snd_count + 1
endfunction

function Snd_Poll takes nothing returns nothing
    local integer i = 0
    local boolean p
    local boolean l
    loop
        exitwhen i >= snd_count
        if snd_watch[i] != null then
            set p = GetSoundIsPlaying(snd_watch[i])
            set l = GetSoundIsLoading(snd_watch[i])
            if p != snd_last[i] or l != snd_lastload[i] then
                call Snd_Log(snd_name[i] + " playing=" + Snd_B(p) + " loading=" + Snd_B(l))
                set snd_last[i] = p
                set snd_lastload[i] = l
            endif
        endif
        set i = i + 1
    endloop
endfunction

function Snd_FileDur takes string path returns nothing
    call Snd_Log("filedur " + path + " = " + I2S(GetSoundFileDuration(path)))
endfunction

function Snd_New takes string path, boolean is3d returns sound
    return CreateSound(path, false, is3d, false, 10, 10, "")
endfunction

function Snd_CountPlaying takes string what, integer n returns nothing
    local integer i = 0
    local integer c = 0
    local string bits = ""
    loop
        exitwhen i >= n
        if GetSoundIsPlaying(snd_dup[i]) then
            set c = c + 1
            set bits = bits + "1"
        else
            set bits = bits + "0"
        endif
        set i = i + 1
    endloop
    call Snd_Log(what + " playing " + I2S(c) + "/" + I2S(n) + " " + bits)
endfunction

function Snd_Step takes nothing returns nothing
    local sound s
    local integer i
    set snd_step = snd_step + 1
    if snd_step == 1 then
        // a plain 2D one-shot over its life
        set s = Snd_New("Sound\\Interface\\GoodJob.wav", false)
        call Snd_Log("goodjob dur-before-start=" + I2S(GetSoundDuration(s)))
        call StartSound(s)
        call Snd_Log("goodjob after-start playing=" + Snd_B(GetSoundIsPlaying(s)) + " loading=" + Snd_B(GetSoundIsLoading(s)) + " dur=" + I2S(GetSoundDuration(s)))
        call Snd_Watch(s, "goodjob")
    elseif snd_step == 2 then
        // eight handles of one file started together
        set i = 0
        loop
            exitwhen i >= 8
            set snd_dup[i] = Snd_New("Sound\\Interface\\Rescue.wav", false)
            call StartSound(snd_dup[i])
            set i = i + 1
        endloop
        call Snd_CountPlaying("dup8 same-file at-start", 8)
    elseif snd_step == 3 then
        call Snd_CountPlaying("dup8 same-file +1.5s", 8)
    elseif snd_step == 4 then
        // one handle started twice
        set s = Snd_New("Sound\\Interface\\QuestNew.wav", false)
        call StartSound(s)
        call StartSound(s)
        call Snd_Watch(s, "questnew-twice")
        // StopSound right after start
        set s = Snd_New("Sound\\Interface\\Hint.wav", false)
        call StartSound(s)
        call Snd_Watch(s, "hint-stopped")
        set snd_dup[0] = s
    elseif snd_step == 5 then
        call StopSound(snd_dup[0], false, false)
        call Snd_Log("hint after StopSound playing=" + Snd_B(GetSoundIsPlaying(snd_dup[0])))
        // SetSoundDuration read-back
        set s = Snd_New("Sound\\Interface\\Warning.wav", false)
        call SetSoundDuration(s, 1234)
        call Snd_Log("warning SetSoundDuration(1234) -> " + I2S(GetSoundDuration(s)))
        call StartSound(s)
        call Snd_Watch(s, "warning-setdur")
    elseif snd_step == 6 then
        // 3D: near the camera and far beyond a 1500 cutoff
        set s = Snd_New("Sound\\Interface\\Rescue.wav", true)
        call SetSoundDistances(s, 600.0, 10000.0)
        call SetSoundDistanceCutoff(s, 1500.0)
        call SetSoundPosition(s, GetCameraTargetPositionX(), GetCameraTargetPositionY(), 0.0)
        call StartSound(s)
        call Snd_Watch(s, "3d-near")
        set s = CreateSound("Sound\\Interface\\Rescue.wav", false, true, true, 10, 10, "")
        call SetSoundDistances(s, 600.0, 10000.0)
        call SetSoundDistanceCutoff(s, 1500.0)
        call SetSoundPosition(s, GetCameraTargetPositionX() + 6000.0, GetCameraTargetPositionY(), 0.0)
        call StartSound(s)
        call Snd_Watch(s, "3d-far-stopout")
        set s = Snd_New("Sound\\Interface\\Rescue.wav", true)
        call SetSoundDistances(s, 600.0, 10000.0)
        call SetSoundDistanceCutoff(s, 1500.0)
        call SetSoundPosition(s, GetCameraTargetPositionX() + 6000.0, GetCameraTargetPositionY(), 0.0)
        call StartSound(s)
        call Snd_Watch(s, "3d-far")
    elseif snd_step == 7 then
        // looping one-shot file
        set s = CreateSound("Sound\\Interface\\BattleNetTick.wav", true, false, false, 10, 10, "")
        call StartSound(s)
        call Snd_Watch(s, "tick-loop")
        set snd_dup[1] = s
        // KillSoundWhenDone
        set s = Snd_New("Sound\\Interface\\Error.wav", false)
        call StartSound(s)
        call KillSoundWhenDone(s)
        call Snd_Watch(s, "error-killwhendone")
    elseif snd_step == 8 then
        call StopSound(snd_dup[1], false, false)
        call Snd_Log("tick-loop after StopSound playing=" + Snd_B(GetSoundIsPlaying(snd_dup[1])))
        // labels
        set s = CreateSoundFromLabel("QuestNew", false, false, false, 10, 10)
        call Snd_Log("label QuestNew dur=" + I2S(GetSoundDuration(s)))
        call StartSound(s)
        call Snd_Watch(s, "label-questnew")
        set s = CreateSoundFromLabel("FootmanWhat", false, false, false, 10, 10)
        call Snd_Log("label FootmanWhat dur=" + I2S(GetSoundDuration(s)))
        call StartSound(s)
        call Snd_Watch(s, "label-footmanwhat")
        set s = CreateSoundFromLabel("NoSuchLabelAtAll", false, false, false, 10, 10)
        call Snd_Log("label missing null=" + Snd_B(s == null) + " dur=" + I2S(GetSoundDuration(s)))
        set s = Snd_New("Sound\\NoSuchFile.wav", false)
        call Snd_Log("missing-file null=" + Snd_B(s == null) + " dur=" + I2S(GetSoundDuration(s)))
        call StartSound(s)
        call Snd_Watch(s, "missing-file")
        // mp3 one-shot
        set s = Snd_New("Sound\\Dialogue\\GenericWarnings\\GenericWarningUnitAttack1.mp3", false)
        call StartSound(s)
        call Snd_Watch(s, "mp3-oneshot")
        // thirty handles of three files at once on the default channel
        set i = 0
        loop
            exitwhen i >= 30
            if ModuloInteger(i, 3) == 0 then
                set snd_dup[i] = Snd_New("Sound\\Interface\\GoodJob.wav", false)
            elseif ModuloInteger(i, 3) == 1 then
                set snd_dup[i] = Snd_New("Sound\\Interface\\QuestNew.wav", false)
            else
                set snd_dup[i] = Snd_New("Sound\\Interface\\Hint.wav", false)
            endif
            call StartSound(snd_dup[i])
            set i = i + 1
        endloop
    elseif snd_step == 9 then
        call Snd_CountPlaying("30 handles 3 files +1.5s", 30)
    elseif snd_step == 10 then
        call Snd_CountPlaying("30 handles 3 files +3.0s", 30)
    elseif snd_step == 12 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("sound-natives.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call StopMusic(false)
    call ClearMapMusic()
    set snd_clock = CreateTimer()
    call TimerStart(snd_clock, 1000.0, false, null)
    call Snd_FileDur("Sound\\Interface\\GoodJob.wav")
    call Snd_FileDur("Sound\\Interface\\Warning.wav")
    call Snd_FileDur("Units\\Human\\Footman\\FootmanWhat1.wav")
    call Snd_FileDur("Sound\\Interface\\QuestNew.wav")
    call Snd_FileDur("Sound\\Interface\\Error.wav")
    call Snd_FileDur("Sound\\Interface\\BattleNetTick.wav")
    call Snd_FileDur("Sound\\Music\\mp3Music\\Human1.mp3")
    call Snd_FileDur("Sound\\Dialogue\\GenericWarnings\\GenericWarningUnitAttack1.mp3")
    call Snd_FileDur("Sound\\NoSuchFile.wav")
    call Snd_FileDur("sound\\interface\\goodjob.wav")
    set snd_poll = CreateTimer()
    call TimerStart(snd_poll, 0.05, true, function Snd_Poll)
    call TimerStart(CreateTimer(), 1.5, true, function Snd_Step)
endfunction

// #1402: a Preload line built from GetLocalPlayer() in the shared context (map init and a timer) reaches the file once,
// with the machine's own player, in 1.29.2.
// globals
// endglobals

function Probe_End takes nothing returns nothing
    call Preload("PROBE timer local=" + I2S(GetPlayerId(GetLocalPlayer())))
    call Preload("PROBE done S end")
    call PreloadGenEnd("preload-local.txt")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("PROBE init local=" + I2S(GetPlayerId(GetLocalPlayer())))
    call TimerStart(CreateTimer(), 1.0, false, function Probe_End)
endfunction

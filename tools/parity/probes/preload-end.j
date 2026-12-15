// #2017. End a batch without a preceding PreloadStart.
// globals
// endglobals
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("PROBE before S ready")
    call PreloadEnd(0.0)
    call Preload("PROBE after S ready")
    call Preload("PROBE done S end")
    call PreloadGenEnd("preload-end.txt")
endfunction

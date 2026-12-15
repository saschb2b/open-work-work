// #2017. Check continuation and whether the calls interrupt an active generator.
// globals
// endglobals

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("PROBE before S ready")
    call PreloadStart()
    call Preload("PROBE preload S started")
    call AutomationTestStart("Boundary")
    call Preload("PROBE automation S started")
    call AutomationTestEnd("Boundary")
    call Preload("PROBE done S end")
    call PreloadGenEnd("script-boundaries.txt")
endfunction

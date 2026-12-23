//===========================================================================
// PROBE (issue #3364): an escape that the language does not have stops the whole script. In 1.29.2 a map with this in its
// script does not start, so there is no reference to compare with: ours must refuse the map too. The same goes for each of
// \' \/ \0 \101 \x41 and \N in place of \q.
//
// globals
//     integer udg_unused = 0
// endglobals
//===========================================================================
function Row takes string name, string s returns nothing
    call Preload("PROBE " + name + " len=" + I2S(StringLength(s)) + " hash=" + I2S(StringHash(s)))
endfunction

function Probe_Run takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call Row("q", "a\qb")
    call Preload("PROBE done S end")
    call PreloadGenEnd("string-escape-unknown.txt")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 1.00, false, function Probe_Run)
endfunction

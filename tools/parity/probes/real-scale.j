// globals
// endglobals

function Probe_Number takes string s returns nothing
    local real v = S2R(s)
    local integer e = 0
    loop
        exitwhen v < 16777216.
        set v = v / 2.
        set e = e+1
    endloop
    call Preload("PROBE scale " + s + " " + I2S(R2I(v)) + " " + I2S(e) + " " + R2S(S2R(s)))
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 0
    local string zeros = ""
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        call Probe_Number("134217728"+zeros)
        call Probe_Number("987654321"+zeros)
        set zeros = zeros+"0"
        set i = i+1
        exitwhen i > 30
    endloop
    call Probe_Number("99999999999999999999")
    call Probe_Number("340282360000000000000000000000000000000")
    call Probe_Number("2147483648")
    call Preload("PROBE bounds " + R2S(1999999872.) + " " + R2S(2147483647.) + " " + R2S(-2147483648.))
    call Preload("PROBE extrema " + I2S(R2I(Cos(bj_PI)*1000.)) + " " + I2S(R2I(Sin(bj_PI*1.5)*1000.)))
    call Preload("PROBE unit " + I2S(R2I(Cos(0.)*16777216.)) + " " + I2S(R2I(Sin(bj_PI/2.)*16777216.)))
    call Preload("PROBE done S end")
    call PreloadGenEnd("real-scale.txt")
endfunction

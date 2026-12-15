// globals
// endglobals

function Probe_Divisor takes real d, real scale returns nothing
    local real r = I2R(1) / d
    local integer k = 1
    local string row = "PROBE reciprocal " + I2S(R2I(r * scale))
    loop
        set k = k * 7
        set row = row + " " + I2S(R2I(I2R(k) / d * scale)) + "/" + I2S(R2I(I2R(k) * r * scale))
        exitwhen k >= 49
    endloop
    call Preload(row)
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 1
    local integer scale = 16777216
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        if i == 2 or i == 4 or i == 8 or i == 16 or i == 32 or i == 64 then
            set scale = scale * 2
        endif
        call Probe_Divisor(I2R(i), I2R(scale))
        set i = i + 1
        exitwhen i > 100
    endloop
    call Probe_Divisor(I2R(10485759) / 1048576.0, 134217728.0)
    call Probe_Divisor(I2R(10485761) / 1048576.0, 134217728.0)
    call Probe_Divisor(I2R(13107199) / 131072.0, 1073741824.0)
    call Probe_Divisor(I2R(13107201) / 131072.0, 1073741824.0)
    call Preload("PROBE scaled " + I2S(R2I(I2R(2999) / I2R(100) * 524288.0)) + " roundtrip " + I2S(R2I(I2R(2999) / I2R(100) * I2R(100))))
    call Preload("PROBE done S end")
    call PreloadGenEnd("real-reciprocal.txt")
endfunction

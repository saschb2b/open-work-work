// globals
// endglobals

function Probe_Value takes string label, real value, real binaryScale returns nothing
    call Preload("PROBE " + label + " r2i=" + I2S(R2I(value)) + " scaled=" + I2S(R2I(value * binaryScale)))
endfunction

function Probe_Start takes nothing returns nothing
    local real oneBelowTwo = I2R(16777215) / 8388608.0
    local real twoBelowTwo = I2R(16777214) / 8388608.0
    local real lowerElevenTenths = I2R(9227468) / 8388608.0
    local real upperElevenTenths = I2R(9227469) / 8388608.0
    local real oneLarge = I2R(16000000) / 16.0
    local real largeUlp = 1.0 / 16.0
    local real runtimeThreeBillion = I2R(1500000000) * 2.0
    call PreloadGenClear()
    call PreloadGenStart()
    call Probe_Value("lit-1.1", 1.1, 8388608.0)
    call Probe_Value("lit-neg-1.1", -1.1, 8388608.0)
    call Probe_Value("lit-0.29", 0.29, 33554432.0)
    call Probe_Value("lit-4.35", 4.35, 2097152.0)
    call Probe_Value("lit-0.7", 0.7, 16777216.0)
    call Probe_Value("lit-1.001", 1.001, 8388608.0)
    call Probe_Value("lit-1.9999999", 1.9999999, 8388608.0)
    call Probe_Value("lit-neg-1.9999999", -1.9999999, 8388608.0)
    call Probe_Value("lit-0.1", 0.1, 134217728.0)
    call Probe_Value("product-1.1-times-10", 1.1 * 10.0, 1048576.0)
    call Probe_Value("product-0.29-times-100", 0.29 * 100.0, 524288.0)
    call Probe_Value("product-4.35-times-100", 4.35 * 100.0, 32768.0)
    call Probe_Value("product-0.7-times-10", 0.7 * 10.0, 2097152.0)
    call Probe_Value("product-lower-1.1-times-10", lowerElevenTenths * 10.0, 1048576.0)
    call Probe_Value("product-upper-1.1-times-10", upperElevenTenths * 10.0, 1048576.0)
    call Probe_Value("r2i-one-ulp-below-two", oneBelowTwo, 8388608.0)
    call Probe_Value("r2i-two-ulp-below-two", twoBelowTwo, 8388608.0)
    call Probe_Value("r2i-neg-one-ulp-below-two", -oneBelowTwo, 8388608.0)
    call Probe_Value("sub-from-two", 2.0 - I2R(1) / 8388608.0, 8388608.0)
    call Probe_Value("lit-large-tenth", 1000000.1, 16.0)
    call Probe_Value("sum-large-tenth", oneLarge + 0.1, 16.0)
    call Probe_Value("sum-large-ulp", oneLarge + largeUlp, 16.0)
    call Probe_Value("sum-large-two-ulp", oneLarge + largeUlp * 2.0, 16.0)
    call Probe_Value("sum-10000-report", 10000.0 + 0.0011, 1024.0)
    call Probe_Value("lit-before-signed-limit", 2147483647.0, 0.0078125)
    call Probe_Value("lit-signed-limit", 2147483648.0, 0.0078125)
    call Probe_Value("lit-three-billion", 3000000000.0, 0.0078125)
    call Probe_Value("lit-negative-three-billion", -3000000000.0, 0.0078125)
    call Probe_Value("lit-before-wrap-fraction", 4294967295.5, 2.0)
    call Probe_Value("lit-after-wrap-fraction", 4294967296.5, 2.0)
    call Probe_Value("runtime-three-billion", runtimeThreeBillion, 0.0078125)
    call Probe_Value("runtime-negative-three-billion", -runtimeThreeBillion, 0.0078125)
    call Probe_Value("string-to-real-control", S2R("1.1"), 8388608.0)
    call Probe_Value("string-to-real-three-billion", S2R("3000000000"), 0.0078125)
    call Preload("PROBE cap-s2r-runtime=" + I2S(R2I(S2R("3000000000") * 1000.0)) + " neg=" + I2S(R2I(-S2R("3000000000") * 1000.0)))
    call Preload("PROBE cap-s2i=" + I2S(S2I("3000000000")) + " neg=" + I2S(S2I("-3000000000")))
    call Preload("PROBE done S end")
    call PreloadGenEnd("real-rounding-1914.txt")
endfunction

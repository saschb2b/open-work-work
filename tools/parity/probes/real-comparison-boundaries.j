// globals
// endglobals
function Probe_Bool takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Probe_Pair takes string label, real a, real b, real scale returns nothing
    call Preload("PROBE " + label + " delta=" + I2S(R2I((b-a)*scale)) + " eq=" + Probe_Bool(a==b) + " ne=" + Probe_Bool(a!=b) + " rev=" + Probe_Bool(b==a) + Probe_Bool(b!=a))
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 8387
    local real small = 65536.0*131072.0
    local real one = 8388608.0
    call PreloadGenClear()
    call PreloadGenStart()
    call Probe_Pair("zero-prev",0.0,I2R(8589934)/small,small)
    call Probe_Pair("zero-eps",0.0,I2R(8589935)/small,small)
    call Probe_Pair("zero-next",0.0,I2R(8589936)/small,small)
    call Probe_Pair("zero-negative",0.0,-(I2R(8589935)/small),small)
    call Probe_Pair("zero-cross",-0.0005,0.0005,small)
    loop
        exitwhen i > 8391
        call Probe_Pair("one-steps-"+I2S(i),1.0,I2R(8388608+i)/one,one)
        set i = i+1
    endloop
    call Probe_Pair("one-delta-literal",1.0,1.001,one)
    call Probe_Pair("one-delta-added",1.0,1.0+I2R(1000)/1000000.0,one)
    call Probe_Pair("one-one-ulp",1.0,I2R(8388609)/one,one)
    call Probe_Pair("one-two-ulp",1.0,I2R(8388610)/one,one)
    call Probe_Pair("one-three-ulp",1.0,I2R(8388611)/one,one)
    call Probe_Pair("tenth-one-ulp",I2R(13421773)/134217728.0,I2R(13421774)/134217728.0,134217728.0)
    call Probe_Pair("tenth-two-ulp",I2R(13421773)/134217728.0,I2R(13421775)/134217728.0,134217728.0)
    call Probe_Pair("large-one-ulp",1000000.0,I2R(16000001)/16.0,16.0)
    call Probe_Pair("large-two-ulp",1000000.0,I2R(16000002)/16.0,16.0)
    call Probe_Pair("large-three-ulp",1000000.0,I2R(16000003)/16.0,16.0)
    call Probe_Pair("large-four-ulp",1000000.0,I2R(16000004)/16.0,16.0)
    call Probe_Pair("large-added-tenth",1000000.0,1000000.0+0.1,16.0)
    call Probe_Pair("large-literal-tenth",1000000.0,1000000.1,16.0)
    call Probe_Pair("large-negative-one-ulp",-1000000.0,-(I2R(16000001)/16.0),16.0)
    call Probe_Pair("large-negative-two-ulp",-1000000.0,-(I2R(16000002)/16.0),16.0)
    call Preload("PROBE mixed-near eq=" + Probe_Bool(1==1.0001) + " ne=" + Probe_Bool(1!=1.0001))
    call Preload("PROBE mixed-large eq=" + Probe_Bool(1000000==I2R(16000001)/16.0) + " ne=" + Probe_Bool(1000000!=I2R(16000001)/16.0))
    call Preload("PROBE done S end")
    call PreloadGenEnd("real-boundaries-1907.txt")
endfunction

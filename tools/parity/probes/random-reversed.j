//===========================================================================
// PROBE (issue #1198): GetRandomInt and GetRandomReal with reversed or equal bounds. Each case seeds the stream,
// asks the case, then GetRandomInt(0,9999), which shows whether the case consumed a draw. Earlier evidence (#1176,
// Monolith): GetRandomInt(3,3) draws nothing, GetRandomInt(3,2) draws once and gave 3 or 4. The wide ranges here
// tell low + offset from high + 1 + offset; the extremes check the width's overflow.
// Run: tools/oww.py parity tools/parity/probes/random-reversed.j --record
//
// globals
//         integer probe_unused = 0
// endglobals
//===========================================================================
function Probe_Int takes integer seed, integer low, integer high returns nothing
    local integer value
    call SetRandomSeed(seed)
    set value = GetRandomInt(low, high)
    call Preload("PROBE " + I2S(seed) + " int " + I2S(low) + " " + I2S(high) + " " + I2S(value) + " " + I2S(GetRandomInt(0, 9999)))
endfunction

function Probe_Real takes integer seed, real low, real high returns nothing
    local real value
    call SetRandomSeed(seed)
    set value = GetRandomReal(low, high)
    call Preload("PROBE " + I2S(seed) + " real " + R2S(low) + " " + R2S(high) + " " + I2S(R2I(value * 1000.0)) + " " + I2S(GetRandomInt(0, 9999)))
endfunction

function Probe_Seed takes integer seed returns nothing
    call Probe_Int(seed, 10, 0)
    call Probe_Int(seed, 5, -5)
    call Probe_Int(seed, 0, -1)
    call Probe_Int(seed, 100, -100)
    call Probe_Int(seed, 1000000000, -1000000000)
    call Probe_Int(seed, 2147483647, -2147483647)
    call Probe_Int(seed, 2147483647, 0)
    call Probe_Int(seed, 0, -2147483647)
    call Probe_Int(seed, 3, 3)
    call Probe_Int(seed, 0, 2147483647)
    call Probe_Int(seed, -2147483647, 2147483647)
    call Probe_Real(seed, 3.0, 2.0)
    call Probe_Real(seed, 10.0, -10.0)
    call Probe_Real(seed, 2.0, 2.0)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Probe_Seed(42)
    call Probe_Seed(-8675309)
    call Probe_Seed(-1)
    call Probe_Seed(98765321)
    call Probe_Seed(7)
    call Preload("PROBE done S end")
    call PreloadGenEnd("random1198.txt")
endfunction

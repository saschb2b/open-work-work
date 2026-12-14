//===========================================================================
// PROBE (JASS discovery): GetPlayerScore for every PLAYER_SCORE constant (0..26) for players 0 and 1 right after two
// Footmen are created, and again after one kills the other and the food cap is set. Natively the two indices past the
// last constant raise "requested score is not implemented"; retail's values are what this probe is for.
// Run: tools/oww.py parity tools/parity/probes/jass-score.j --record   (one PreloadGenEnd file; retail needs about 145 s)
//===========================================================================
// globals
//     integer probe_dummy = 0
// endglobals
function Probe_P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction
function Probe_S0 takes nothing returns nothing
    call Probe_P("score 0 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(0))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(0))))
endfunction
function Probe_S1 takes nothing returns nothing
    call Probe_P("score 1 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(1))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(1))))
endfunction
function Probe_S2 takes nothing returns nothing
    call Probe_P("score 2 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(2))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(2))))
endfunction
function Probe_S3 takes nothing returns nothing
    call Probe_P("score 3 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(3))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(3))))
endfunction
function Probe_S4 takes nothing returns nothing
    call Probe_P("score 4 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(4))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(4))))
endfunction
function Probe_S5 takes nothing returns nothing
    call Probe_P("score 5 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(5))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(5))))
endfunction
function Probe_S6 takes nothing returns nothing
    call Probe_P("score 6 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(6))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(6))))
endfunction
function Probe_S7 takes nothing returns nothing
    call Probe_P("score 7 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(7))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(7))))
endfunction
function Probe_S8 takes nothing returns nothing
    call Probe_P("score 8 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(8))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(8))))
endfunction
function Probe_S9 takes nothing returns nothing
    call Probe_P("score 9 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(9))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(9))))
endfunction
function Probe_S10 takes nothing returns nothing
    call Probe_P("score 10 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(10))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(10))))
endfunction
function Probe_S11 takes nothing returns nothing
    call Probe_P("score 11 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(11))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(11))))
endfunction
function Probe_S12 takes nothing returns nothing
    call Probe_P("score 12 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(12))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(12))))
endfunction
function Probe_S13 takes nothing returns nothing
    call Probe_P("score 13 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(13))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(13))))
endfunction
function Probe_S14 takes nothing returns nothing
    call Probe_P("score 14 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(14))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(14))))
endfunction
function Probe_S15 takes nothing returns nothing
    call Probe_P("score 15 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(15))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(15))))
endfunction
function Probe_S16 takes nothing returns nothing
    call Probe_P("score 16 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(16))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(16))))
endfunction
function Probe_S17 takes nothing returns nothing
    call Probe_P("score 17 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(17))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(17))))
endfunction
function Probe_S18 takes nothing returns nothing
    call Probe_P("score 18 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(18))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(18))))
endfunction
function Probe_S19 takes nothing returns nothing
    call Probe_P("score 19 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(19))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(19))))
endfunction
function Probe_S20 takes nothing returns nothing
    call Probe_P("score 20 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(20))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(20))))
endfunction
function Probe_S21 takes nothing returns nothing
    call Probe_P("score 21 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(21))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(21))))
endfunction
function Probe_S22 takes nothing returns nothing
    call Probe_P("score 22 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(22))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(22))))
endfunction
function Probe_S23 takes nothing returns nothing
    call Probe_P("score 23 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(23))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(23))))
endfunction
function Probe_S24 takes nothing returns nothing
    call Probe_P("score 24 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(24))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(24))))
endfunction
function Probe_S25 takes nothing returns nothing
    call Probe_P("score 25 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(25))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(25))))
endfunction
function Probe_S26 takes nothing returns nothing
    call Probe_P("score 26 p0=" + I2S(GetPlayerScore(Player(0), ConvertPlayerScore(26))) + " p1=" + I2S(GetPlayerScore(Player(1), ConvertPlayerScore(26))))
endfunction
function Probe_Run takes nothing returns nothing
    local unit u = CreateUnit(Player(0), 'hfoo', 0.0, -3000.0, 0.0)
    local unit v = CreateUnit(Player(1), 'hfoo', 0.0, -3100.0, 0.0)
    call Probe_P("before")
    call ExecuteFunc("Probe_S0")
    call ExecuteFunc("Probe_S1")
    call ExecuteFunc("Probe_S2")
    call ExecuteFunc("Probe_S3")
    call ExecuteFunc("Probe_S4")
    call ExecuteFunc("Probe_S5")
    call ExecuteFunc("Probe_S6")
    call ExecuteFunc("Probe_S7")
    call ExecuteFunc("Probe_S8")
    call ExecuteFunc("Probe_S9")
    call ExecuteFunc("Probe_S10")
    call ExecuteFunc("Probe_S11")
    call ExecuteFunc("Probe_S12")
    call ExecuteFunc("Probe_S13")
    call ExecuteFunc("Probe_S14")
    call ExecuteFunc("Probe_S15")
    call ExecuteFunc("Probe_S16")
    call ExecuteFunc("Probe_S17")
    call ExecuteFunc("Probe_S18")
    call ExecuteFunc("Probe_S19")
    call ExecuteFunc("Probe_S20")
    call ExecuteFunc("Probe_S21")
    call ExecuteFunc("Probe_S22")
    call ExecuteFunc("Probe_S23")
    call ExecuteFunc("Probe_S24")
    call ExecuteFunc("Probe_S25")
    call ExecuteFunc("Probe_S26")
    call UnitDamageTarget(u, v, 1000.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 20)
    call Probe_P("after kill")
    call ExecuteFunc("Probe_S1")
    call ExecuteFunc("Probe_S7")
    call ExecuteFunc("Probe_S21")
    call ExecuteFunc("Probe_S22")
    call ExecuteFunc("Probe_S23")
    call ExecuteFunc("Probe_S24")
    call ExecuteFunc("Probe_S14")
    call ExecuteFunc("Probe_S15")
    call Probe_P("done S end")
    call PreloadGenEnd("score.txt")
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Run)
endfunction

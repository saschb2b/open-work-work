//===========================================================================
// PROBE (issue #1787): where CreateUnit puts a Gold Mine asked for near the edge of buildable ground. A mine's path
// texture (16x16Goldmine.tga) is an 8x8 no-walk centre inside a four-texel blue (unbuildable) ring. Every 0.1 s one
// mine is made for Neutral Passive at a start location plus an offset, logged and removed. Rows:
// "m <start> <dx> <dy> <x> <y>" with the request's offset from the start and where the mine stands, from that start.
// Run: tools/oww.py parity tools/parity/probes/create-mine-edge.j --record
//
// globals
//         integer cme_step = 0
//         real array cme_dx
//         real array cme_dy
// endglobals
//===========================================================================
function Cme_Step takes nothing returns nothing
    local integer s = cme_step / 8
    local integer k = ModuloInteger(cme_step, 8)
    local real sx = GetStartLocationX(s)
    local real sy = GetStartLocationY(s)
    local unit u = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', sx + cme_dx[k], sy + cme_dy[k], 270.0)
    call Preload("PROBE m " + I2S(s) + " " + I2S(R2I(cme_dx[k])) + " " + I2S(R2I(cme_dy[k])) + " " + I2S(R2I(GetUnitX(u) - sx)) + " " + I2S(R2I(GetUnitY(u) - sy)))
    call RemoveUnit(u)
    set u = null
    set cme_step = cme_step + 1
    if cme_step >= 32 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("minedge1787.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set cme_dx[0] = 0.0
    set cme_dy[0] = 1100.0
    set cme_dx[1] = 0.0
    set cme_dy[1] = 1500.0
    set cme_dx[2] = 1100.0
    set cme_dy[2] = 1100.0
    set cme_dx[3] = 0.0
    set cme_dy[3] = 560.0
    set cme_dx[4] = -1100.0
    set cme_dy[4] = -1100.0
    set cme_dx[5] = 0.0
    set cme_dy[5] = -1500.0
    set cme_dx[6] = 1500.0
    set cme_dy[6] = 0.0
    set cme_dx[7] = -1500.0
    set cme_dy[7] = 0.0
    call TimerStart(CreateTimer(), 0.1, true, function Cme_Step)
endfunction

// PROBE (#3126): units SetUnitX and SetUnitY put on blocked ground. Twelve Grunts of Player 11 and Footmen of Player 0 on a
// grid over the south-west of Lost Temple, all at peace, and where they are after 0, 0.3, 0.6 and 0.9 s. Spots 1 and 9 are
// blocked ground: 1.29.2 leaves both units there, ours moves them off it within the first 0.3 s.
// Run: tools/oww.py parity blocked-spots --ensure --timeout 120
//
// globals
//     unit array rsp_u
//     unit array rsp_r
//     integer rsp_n = 0
// endglobals

function Rsp_Show takes nothing returns nothing
    local integer i = 0
    set rsp_n = rsp_n + 1
    loop
        exitwhen i > 11
        call Preload("PROBE " + I2S(rsp_n) + " spot " + I2S(i) + " unit " + R2SW(GetUnitX(rsp_u[i]), 1, 0) + " " + R2SW(GetUnitY(rsp_u[i]), 1, 0) + " order " + I2S(GetUnitCurrentOrder(rsp_u[i])) + " life " + R2SW(GetUnitState(rsp_u[i], UNIT_STATE_LIFE), 1, 0) + " rescuer " + R2SW(GetUnitX(rsp_r[i]), 1, 0) + " " + R2SW(GetUnitY(rsp_r[i]), 1, 0) + " order " + I2S(GetUnitCurrentOrder(rsp_r[i])) + " life " + R2SW(GetUnitState(rsp_r[i], UNIT_STATE_LIFE), 1, 0))
        set i = i + 1
    endloop
    if rsp_n == 4 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("blockedspots.txt")
    endif
endfunction

function Rsp_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 0
    local integer k
    local real x = GetRectMinX(bj_mapInitialPlayableArea) + 1200.0
    local real y = GetRectMinY(bj_mapInitialPlayableArea) + 1200.0
    local real a
    local real b
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Rsp_RemoveOne)
    loop
        exitwhen i > 11
        set k = 0
        loop
            exitwhen k >= i
            call SetPlayerAlliance(Player(k), Player(i), ALLIANCE_PASSIVE, true)
            call SetPlayerAlliance(Player(i), Player(k), ALLIANCE_PASSIVE, true)
            set k = k + 1
        endloop
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i > 11
        set a = x + I2R(i - (i / 4) * 4) * 1800.0
        set b = y + I2R(i / 4) * 1800.0
        set rsp_u[i] = CreateUnit(Player(11), 'ogru', a, b, 270.0)
        call Preload("PROBE made " + I2S(i) + " asked " + R2SW(a, 1, 0) + " " + R2SW(b, 1, 0) + " got " + R2SW(GetUnitX(rsp_u[i]), 1, 0) + " " + R2SW(GetUnitY(rsp_u[i]), 1, 0))
        call SetUnitX(rsp_u[i], a)
        call SetUnitY(rsp_u[i], b)
        set rsp_r[i] = CreateUnit(Player(0), 'hfoo', a + 90.0, b, 270.0)
        call SetUnitX(rsp_r[i], a + 90.0)
        call SetUnitY(rsp_r[i], b)
        set i = i + 1
    endloop
    call Rsp_Show()
    call TimerStart(CreateTimer(), 0.3, true, function Rsp_Show)
endfunction

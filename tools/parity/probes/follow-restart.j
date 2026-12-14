// PROBE (issue #1571): when a follower that stands at its line walks again. A Footman of player 0 is given
// IssueTargetOrder(u, "move", mate) at 1 s at an idle own Footman 450 due south and settles at FollowRange (about 362).
// At 1.52 s after the first call its mate is put DELTA further south with SetUnitY, so the distance is exact (a walk
// ends short by a varying amount, #1601). A first version put mates 14 (row 0) and 42 (row 1) above a multiple of 64:
// every DELTA from 16 to 60 brought the row 0 followers back to the line, and only 48 and up the row 1 ones; under
// FollowRange 200 the same, under 450 (a gap still inside it) none. Cases aOFFdDELTA, the mate OFF above a multiple of
// 64 in world y:
//   a10d16, a40d44, a60d64, a20d24, a2d4   DELTA takes the mate into the next 64-unit row
//   a40d16, a60d56, a30d24                  it does not
//   o12           as a10d16, the follow order given 0.12 s after the others: whether its checks keep their own phase
// Logged every 0.02 s while the follower moves: "NAME p DIST FY T", the distance centre to centre and how far south the
// follower is from where it stood when the mate was moved, in whole units; "NAME put DIST MOD T" as the mate is moved,
// MOD its y modulo 64, and "NAME end DIST FY" at 4 s. T in hundredths of a second since the first follow order. Run it
// as well with --import war3mapMisc.txt=FILE where FILE holds "[Misc]" and "FollowRange=200" (or 450).
// Slots: follow-near.j's clear ones on (4)LostTemple, row 0 columns 0, 2, 3, 4, then row 1 columns 0 to 4.
// Run: tools/oww.py parity tools/parity/probes/follow-restart.j --record
// globals
//     unit array fr_unit
//     unit array fr_mate
//     string array fr_name
//     real array fr_delta
//     integer array fr_order
//     real array fr_uy
//     string array fr_last
//     integer fr_count = 0
//     integer fr_ticks = 0
// endglobals

function Fr_Dist takes integer i returns integer
    local real dx = GetUnitX(fr_mate[i]) - GetUnitX(fr_unit[i])
    local real dy = GetUnitY(fr_mate[i]) - GetUnitY(fr_unit[i])
    return R2I(SquareRoot(dx * dx + dy * dy) + 0.5)
endfunction

function Fr_Row takes integer i returns string
    return I2S(Fr_Dist(i)) + " " + I2S(R2I(fr_uy[i] - GetUnitY(fr_unit[i]) + 0.5))
endfunction

function Fr_Tick takes nothing returns nothing
    local integer i = 0
    local string r
    set fr_ticks = fr_ticks + 1
    loop
        exitwhen i >= fr_count
        if fr_ticks * 2 == fr_order[i] then
            call IssueTargetOrder(fr_unit[i], "move", fr_mate[i])
            call Preload("PROBE " + fr_name[i] + " order " + I2S(Fr_Dist(i)) + " " + I2S(fr_ticks * 2))
        endif
        if fr_ticks == 76 then
            set fr_uy[i] = GetUnitY(fr_unit[i])
            call SetUnitY(fr_mate[i], GetUnitY(fr_mate[i]) - fr_delta[i])
            set fr_last[i] = Fr_Row(i)
            call Preload("PROBE " + fr_name[i] + " put " + I2S(Fr_Dist(i)) + " " + R2SW(ModuloReal(GetUnitY(fr_mate[i]), 64.0), 1, 1) + " " + I2S(fr_ticks * 2))
        endif
        if fr_ticks > 76 then
            set r = Fr_Row(i)
            if r != fr_last[i] then
                set fr_last[i] = r
                call Preload("PROBE " + fr_name[i] + " p " + r + " " + I2S(fr_ticks * 2))
            endif
        endif
        if fr_ticks == 200 then
            call Preload("PROBE " + fr_name[i] + " end " + Fr_Row(i))
        endif
        set i = i + 1
    endloop
    if fr_ticks == 200 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("follow-restart.txt")
    endif
endfunction

function Fr_Go takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= fr_count
        if fr_order[i] == 0 then
            call IssueTargetOrder(fr_unit[i], "move", fr_mate[i])
            call Preload("PROBE " + fr_name[i] + " order " + I2S(Fr_Dist(i)) + " 0")
        endif
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.02, true, function Fr_Tick)
endfunction

// OFF: how far above a multiple of 64 (world y) the mate stands, so DELTA does or does not take it into the next
// 64-unit row; ORDER: hundredths of a second after the first follow order at which this one's is given.
function Fr_Case takes string name, real off, real delta, integer order returns nothing
    local integer i = fr_count
    local integer col = i
    local real y = -1664.0 + off
    if i > 0 and i < 4 then
        set col = i + 1
    endif
    if i >= 4 then
        set col = i - 4
        set y = -3392.0 + off
    endif
    set fr_name[i] = name
    set fr_delta[i] = delta
    set fr_order[i] = order
    set fr_unit[i] = CreateUnit(Player(0), 'hfoo', -3700.0 + 1100.0 * col, y + 450.0, 270.0)
    set fr_mate[i] = CreateUnit(Player(0), 'hfoo', -3700.0 + 1100.0 * col, y, 270.0)
    set fr_count = fr_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call Fr_Case("a10d16", 10.0, 16.0, 0)
    call Fr_Case("a40d16", 40.0, 16.0, 0)
    call Fr_Case("a40d44", 40.0, 44.0, 0)
    call Fr_Case("a60d56", 60.0, 56.0, 0)
    call Fr_Case("a60d64", 60.0, 64.0, 0)
    call Fr_Case("a20d24", 20.0, 24.0, 0)
    call Fr_Case("a30d24", 30.0, 24.0, 0)
    call Fr_Case("a2d4", 2.0, 4.0, 0)
    call Fr_Case("o12", 10.0, 16.0, 12)
    call TimerStart(CreateTimer(), 1.0, false, function Fr_Go)
endfunction

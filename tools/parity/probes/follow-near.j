// PROBE (issue #1595): how a follow begun within FollowRange + 64 of its unit walks in. follow-stop-2.j found 1.29.2's
// Footman walking in to about half the gap (190 from 320, 102 from 150). A unit of player 0 is given
// IssueTargetOrder(u, "move", mate) at 1 s at an own mate due south (MiscData FollowRange 300), cases NAME =
// follower, mate, start distance:
//   f320, f200        Footman (speed 270) at a paused Footman
//   p320, p200        Peasant (speed 190) at a paused Footman: does the walk end at a distance or after a time?
//   k320, k200        Knight (speed 350) at a paused Footman
//   u320              Footman at an idle Footman that is not paused
//   s320              Footman given IssueTargetOrder(u, "smart", mate) instead of "move"
//   f700              Footman at a paused Footman from beyond FollowRange: where the far line lies
// The case slots are follow-stop.j's that stood clear on (4)LostTemple (the ninth and a tenth one row lower).
// Logged: "NAME p DIST FACING T" every 0.02 s while the follower moves or turns (first at the call), "NAME order ID T"
// at each change of its current order, and "NAME end DIST" at 3 s; DIST centre to centre and FACING in whole units and
// degrees, T in hundredths of a second since the call.
// Run: tools/oww.py parity tools/parity/probes/follow-near.j --record, and again with
// --import war3mapMisc.txt=FILE where FILE holds "[Misc]" and "FollowRange=200" (or 450) to move FollowRange.
// globals
//     unit array fn_unit
//     unit array fn_mate
//     string array fn_name
//     string array fn_order
//     integer array fn_last
//     integer array fn_face
//     integer array fn_cur
//     integer fn_count = 0
//     timer fn_clock = null
//     integer fn_ticks = 0
// endglobals

function Fn_Dist takes integer i returns integer
    local real dx = GetUnitX(fn_mate[i]) - GetUnitX(fn_unit[i])
    local real dy = GetUnitY(fn_mate[i]) - GetUnitY(fn_unit[i])
    return R2I(SquareRoot(dx * dx + dy * dy) + 0.5)
endfunction

function Fn_Log takes integer i, integer d, integer f returns nothing
    call Preload("PROBE " + fn_name[i] + " p " + I2S(d) + " " + I2S(f) + " " + I2S(fn_ticks * 2))
endfunction

function Fn_Tick takes nothing returns nothing
    local integer i = 0
    local integer d
    local integer f
    local integer o
    set fn_ticks = fn_ticks + 1
    loop
        exitwhen i >= fn_count
        set d = Fn_Dist(i)
        set f = R2I(GetUnitFacing(fn_unit[i]) + 0.5)
        if d != fn_last[i] or f != fn_face[i] then
            set fn_last[i] = d
            set fn_face[i] = f
            call Fn_Log(i, d, f)
        endif
        set o = GetUnitCurrentOrder(fn_unit[i])
        if o != fn_cur[i] then
            set fn_cur[i] = o
            call Preload("PROBE " + fn_name[i] + " order " + I2S(o) + " " + I2S(fn_ticks * 2))
        endif
        if fn_ticks == 150 then
            call Preload("PROBE " + fn_name[i] + " end " + I2S(d))
        endif
        set i = i + 1
    endloop
    if fn_ticks == 150 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("follow-near.txt")
    endif
endfunction

function Fn_Go takes nothing returns nothing
    local integer i = 0
    call TimerStart(fn_clock, 1000.0, false, null)
    loop
        exitwhen i >= fn_count
        call IssueTargetOrder(fn_unit[i], fn_order[i], fn_mate[i])
        set fn_last[i] = Fn_Dist(i)
        set fn_face[i] = R2I(GetUnitFacing(fn_unit[i]) + 0.5)
        set fn_cur[i] = GetUnitCurrentOrder(fn_unit[i])
        call Fn_Log(i, fn_last[i], fn_face[i])
        call Preload("PROBE " + fn_name[i] + " order " + I2S(fn_cur[i]) + " 0")
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.02, true, function Fn_Tick)
endfunction

// Slots: follow-stop.j's clear ones (row 0 columns 0, 2, 3, 4, then row 1 columns 0 to 4), then row 2 column 0.
function Fn_Case takes string name, integer id, real dist, boolean paused, string order returns nothing
    local integer i = fn_count
    local integer col = i
    local real y = -1200.0
    if i > 0 and i < 4 then
        set col = i + 1
    endif
    if i >= 4 then
        set col = i - 4
        set y = -2900.0
    endif
    if i >= 9 then
        set col = 0
        set y = -4400.0
    endif
    set fn_name[i] = name
    set fn_order[i] = order
    set fn_unit[i] = CreateUnit(Player(0), id, -3700.0 + 1100.0 * col, y, 270.0)
    set fn_mate[i] = CreateUnit(Player(0), 'hfoo', -3700.0 + 1100.0 * col, y - dist, 90.0)
    if paused then
        call PauseUnit(fn_mate[i], true)
    endif
    set fn_count = fn_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set fn_clock = CreateTimer()
    call Fn_Case("f320", 'hfoo', 320.0, true, "move")
    call Fn_Case("f200", 'hfoo', 200.0, true, "move")
    call Fn_Case("p320", 'hpea', 320.0, true, "move")
    call Fn_Case("p200", 'hpea', 200.0, true, "move")
    call Fn_Case("k320", 'hkni', 320.0, true, "move")
    call Fn_Case("k200", 'hkni', 200.0, true, "move")
    call Fn_Case("u320", 'hfoo', 320.0, false, "move")
    call Fn_Case("s320", 'hfoo', 320.0, true, "smart")
    call Fn_Case("f700", 'hfoo', 700.0, true, "move")
    call TimerStart(CreateTimer(), 1.0, false, function Fn_Go)
endfunction

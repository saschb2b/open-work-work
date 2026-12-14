// PROBE (issue #1571), follow-stop.j's second round: where a follow ordered from close in stops. A unit of player 0 is
// given IssueTargetOrder(u, "move", mate) at 1 s at a paused own mate due south of it (MiscData FollowRange 300).
// follow-stop.j found 1.29.2's follower stopping 356 to 360 from its mate when it started 380 to 1000 away, and walking
// in to 190 to 206 when it started 320 or 360 away. Cases NAME = follower, mate, start distance:
//   s362 .. s375   Footman at a Footman 362, 366, 370 and 375 away: where the close-in walk begins
//   i250, i150     Footman at a Footman 250 and 150 away: where the close-in walk ends
//   k320           Knight at a Footman 320 away (collision 24 against 16 here)
//   fk320          Footman at a Knight 320 away
// The case slots are follow-stop.j's that stood clear on (4)LostTemple.
// Logged: "NAME d DIST T" every 0.05 s while the distance changes (first at the call) and "NAME end DIST" at 4 s,
// DIST centre to centre in whole units, T in hundredths of a second since the call.
// Run: tools/oww.py parity tools/parity/probes/follow-stop-2.j --record
// globals
//     unit array fs_unit
//     unit array fs_mate
//     string array fs_name
//     integer array fs_last
//     integer fs_count = 0
//     timer fs_clock = null
//     integer fs_ticks = 0
// endglobals

function Fs_Dist takes integer i returns integer
    local real dx = GetUnitX(fs_mate[i]) - GetUnitX(fs_unit[i])
    local real dy = GetUnitY(fs_mate[i]) - GetUnitY(fs_unit[i])
    return R2I(SquareRoot(dx * dx + dy * dy) + 0.5)
endfunction

function Fs_Tick takes nothing returns nothing
    local integer i = 0
    local integer d
    set fs_ticks = fs_ticks + 1
    loop
        exitwhen i >= fs_count
        set d = Fs_Dist(i)
        if d != fs_last[i] then
            set fs_last[i] = d
            call Preload("PROBE " + fs_name[i] + " d " + I2S(d) + " " + I2S(fs_ticks * 5))
        endif
        if fs_ticks == 80 then
            call Preload("PROBE " + fs_name[i] + " end " + I2S(d))
        endif
        set i = i + 1
    endloop
    if fs_ticks == 80 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("follow-stop-2.txt")
    endif
endfunction

function Fs_Go takes nothing returns nothing
    local integer i = 0
    call TimerStart(fs_clock, 1000.0, false, null)
    loop
        exitwhen i >= fs_count
        call IssueTargetOrder(fs_unit[i], "move", fs_mate[i])
        set fs_last[i] = Fs_Dist(i)
        call Preload("PROBE " + fs_name[i] + " d " + I2S(fs_last[i]) + " 0")
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.05, true, function Fs_Tick)
endfunction

// Slot k of the nine follow-stop.j slots that stood clear: row 0 columns 0, 2, 3, 4, then row 1 columns 0 to 4.
function Fs_Case takes string name, integer id, integer mate, real dist returns nothing
    local integer i = fs_count
    local integer col = i - 5
    local real x
    local real y = -2900.0
    if i < 4 then
        set col = i
        if i > 0 then
            set col = i + 1
        endif
        set y = -1200.0
    endif
    if i >= 4 then
        set col = i - 4
    endif
    set x = -3700.0 + 1100.0 * col
    set fs_name[i] = name
    set fs_unit[i] = CreateUnit(Player(0), id, x, y, 270.0)
    set fs_mate[i] = CreateUnit(Player(0), mate, x, y - dist, 90.0)
    call PauseUnit(fs_mate[i], true)
    set fs_count = fs_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set fs_clock = CreateTimer()
    call Fs_Case("s362", 'hfoo', 'hfoo', 362.0)
    call Fs_Case("s366", 'hfoo', 'hfoo', 366.0)
    call Fs_Case("s370", 'hfoo', 'hfoo', 370.0)
    call Fs_Case("s375", 'hfoo', 'hfoo', 375.0)
    call Fs_Case("i250", 'hfoo', 'hfoo', 250.0)
    call Fs_Case("i150", 'hfoo', 'hfoo', 150.0)
    call Fs_Case("k320", 'hkni', 'hfoo', 320.0)
    call Fs_Case("fk320", 'hfoo', 'hkni', 320.0)
    call TimerStart(CreateTimer(), 1.0, false, function Fs_Go)
endfunction

// PROBE (issue #1571): where a follow stops. A unit of player 0 is given IssueTargetOrder(u, "move", mate) at 1 s at a
// paused own mate due south of it, with MiscData FollowRange 300. Cases NAME = follower, mate, start distance:
//   f320 .. f1000   Footman at a Footman 320, 340, 360, 380, 400, 450, 600 and 1000 away
//   k600            Knight at a Footman 600 away (collision 24 against 16 here; speed 350)
//   p600            Peasant at a Footman 600 away (speed 190)
//   fk600           Footman at a Knight 600 away
// Logged: "NAME d DIST T" every 0.05 s while the distance changes (first at the call) and "NAME end DIST" at 4 s,
// DIST centre to centre in whole units, T in hundredths of a second since the call.
// Run: tools/oww.py parity tools/parity/probes/follow-stop.j --record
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
        call PreloadGenEnd("follow-stop.txt")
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

function Fs_Case takes string name, integer id, integer mate, real dist returns nothing
    local integer i = fs_count
    local real x = -3700.0 + 1100.0 * ModuloInteger(i, 6)
    local real y = -1200.0 - 1700.0 * (i / 6)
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
    call Fs_Case("f320", 'hfoo', 'hfoo', 320.0)
    call Fs_Case("f340", 'hfoo', 'hfoo', 340.0)
    call Fs_Case("f360", 'hfoo', 'hfoo', 360.0)
    call Fs_Case("f380", 'hfoo', 'hfoo', 380.0)
    call Fs_Case("f400", 'hfoo', 'hfoo', 400.0)
    call Fs_Case("f450", 'hfoo', 'hfoo', 450.0)
    call Fs_Case("f600", 'hfoo', 'hfoo', 600.0)
    call Fs_Case("f1000", 'hfoo', 'hfoo', 1000.0)
    call Fs_Case("k600", 'hkni', 'hfoo', 600.0)
    call Fs_Case("p600", 'hpea', 'hfoo', 600.0)
    call Fs_Case("fk600", 'hfoo', 'hkni', 600.0)
    call TimerStart(CreateTimer(), 1.0, false, function Fs_Go)
endfunction

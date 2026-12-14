// PROBE (issue #1571): how a follower trails a mate that walks off. A unit of player 0 is given
// IssueTargetOrder(u, "move", mate) at 1 s at an idle own mate 450 due south; it settles at FollowRange (about 362).
// At START after the call the mate is ordered to move W due south. Cases NAME = follower, mate, W, START:
//   w270          Footman at a Footman (speed 270), W 800, 1.52 s: steady trail at the same speed
//   w190          Footman at a Peasant (190), W 800, 1.52 s: a slower mate
//   w350          Footman at a Knight (350), W 800, 1.52 s: a faster mate
//   p270          Peasant at a Footman, W 800, 1.52 s: a slower follower
//   t112 to t176  Footman at a Footman, W 200, starting at 1.12, 1.24, 1.36, 1.64, 1.76 s: when the follower notices
//   r48 to r72    Footman at a Footman, W 48, 56, 64, 72, 1.52 s: how far the mate must go for the follower to walk
//                 again (a first run: it stayed for a mate 393 off, walked for one 426 off)
// Logged every 0.04 s while either unit moves: "NAME p DIST FX FY MX MY T", the distance centre to centre and where
// the follower and the mate are from where they stood when the mate was ordered (until then from their places), in
// whole units; "NAME walk ..." the same at the mate's order, "NAME order ID T" at each change of the follower's
// current order, and "NAME end ..." at 8 s. T in hundredths of a second since the follow order.
// Slots (x = -3700 + 1100 c, y = -1200 - 1700 r for the follower) on (4)LostTemple: the w and t cases' let a
// Footman walk 1000 due south in a straight line; the r cases' are follow-near.j's clear ones, for short walks.
// Run: tools/oww.py parity tools/parity/probes/follow-trail.j --record
// globals
//     unit array ft_unit
//     unit array ft_mate
//     string array ft_name
//     real array ft_walk
//     integer array ft_start
//     real array ft_ux
//     real array ft_uy
//     real array ft_mx
//     real array ft_my
//     string array ft_last
//     integer array ft_cur
//     integer ft_count = 0
//     integer ft_ticks = 0
// endglobals

function Ft_Row takes integer i returns string
    local real ux = GetUnitX(ft_unit[i])
    local real uy = GetUnitY(ft_unit[i])
    local real mx = GetUnitX(ft_mate[i])
    local real my = GetUnitY(ft_mate[i])
    local integer d = R2I(SquareRoot((mx - ux) * (mx - ux) + (my - uy) * (my - uy)) + 0.5)
    return I2S(d) + " " + I2S(R2I(ux - ft_ux[i])) + " " + I2S(R2I(uy - ft_uy[i])) + " " + I2S(R2I(mx - ft_mx[i])) + " " + I2S(R2I(my - ft_my[i]))
endfunction

function Ft_Mark takes integer i returns nothing
    set ft_ux[i] = GetUnitX(ft_unit[i])
    set ft_uy[i] = GetUnitY(ft_unit[i])
    set ft_mx[i] = GetUnitX(ft_mate[i])
    set ft_my[i] = GetUnitY(ft_mate[i])
endfunction

function Ft_Tick takes nothing returns nothing
    local integer i = 0
    local integer o
    local string r
    set ft_ticks = ft_ticks + 1
    loop
        exitwhen i >= ft_count
        if ft_ticks * 4 == ft_start[i] then
            call Ft_Mark(i)
            call IssuePointOrder(ft_mate[i], "move", GetUnitX(ft_mate[i]), GetUnitY(ft_mate[i]) - ft_walk[i])
            call Preload("PROBE " + ft_name[i] + " walk " + Ft_Row(i) + " " + I2S(ft_ticks * 4))
        endif
        set r = Ft_Row(i)
        if r != ft_last[i] then
            set ft_last[i] = r
            call Preload("PROBE " + ft_name[i] + " p " + r + " " + I2S(ft_ticks * 4))
        endif
        set o = GetUnitCurrentOrder(ft_unit[i])
        if o != ft_cur[i] then
            set ft_cur[i] = o
            call Preload("PROBE " + ft_name[i] + " order " + I2S(o) + " " + I2S(ft_ticks * 4))
        endif
        if ft_ticks == 200 then
            call Preload("PROBE " + ft_name[i] + " end " + r)
        endif
        set i = i + 1
    endloop
    if ft_ticks == 200 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("follow-trail.txt")
    endif
endfunction

function Ft_Go takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= ft_count
        call Ft_Mark(i)
        call IssueTargetOrder(ft_unit[i], "move", ft_mate[i])
        set ft_last[i] = Ft_Row(i)
        set ft_cur[i] = GetUnitCurrentOrder(ft_unit[i])
        call Preload("PROBE " + ft_name[i] + " p " + ft_last[i] + " 0")
        call Preload("PROBE " + ft_name[i] + " order " + I2S(ft_cur[i]) + " 0")
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.04, true, function Ft_Tick)
endfunction

// START in hundredths of a second after the follow order, a multiple of the 0.04 s tick.
function Ft_Case takes string name, integer id, integer mate, real walk, integer start, integer col, integer row returns nothing
    local integer i = ft_count
    local real x = -3700.0 + 1100.0 * col
    local real y = -1200.0 - 1700.0 * row
    set ft_name[i] = name
    set ft_walk[i] = walk
    set ft_start[i] = start
    set ft_unit[i] = CreateUnit(Player(0), id, x, y, 270.0)
    set ft_mate[i] = CreateUnit(Player(0), mate, x, y - 450.0, 270.0)
    set ft_count = ft_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call Ft_Case("w270", 'hfoo', 'hfoo', 800.0, 152, 0, 0)
    call Ft_Case("w190", 'hfoo', 'hpea', 800.0, 152, 1, 0)
    call Ft_Case("w350", 'hfoo', 'hkni', 800.0, 152, 3, 0)
    call Ft_Case("p270", 'hpea', 'hfoo', 800.0, 152, 1, 1)
    call Ft_Case("t112", 'hfoo', 'hfoo', 200.0, 112, 1, 2)
    call Ft_Case("t124", 'hfoo', 'hfoo', 200.0, 124, 2, 1)
    call Ft_Case("t136", 'hfoo', 'hfoo', 200.0, 136, 2, 2)
    call Ft_Case("t164", 'hfoo', 'hfoo', 200.0, 164, 4, 1)
    call Ft_Case("t176", 'hfoo', 'hfoo', 200.0, 176, 4, 2)
    call Ft_Case("r48", 'hfoo', 'hfoo', 48.0, 152, 2, 0)
    call Ft_Case("r56", 'hfoo', 'hfoo', 56.0, 152, 4, 0)
    call Ft_Case("r64", 'hfoo', 'hfoo', 64.0, 152, 0, 1)
    call Ft_Case("r72", 'hfoo', 'hfoo', 72.0, 152, 3, 1)
    call TimerStart(CreateTimer(), 1.0, false, function Ft_Go)
endfunction

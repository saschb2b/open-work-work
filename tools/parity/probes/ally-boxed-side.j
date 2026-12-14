//===========================================================================
// PROBE (issue #1608): what a walker does when allies stand close round it, and when two walkers cross.
// Splice into the flat map with the Shade's collision 0 and abilities cleared (maptool -obj ushd.ucol=0
// -obj ushd.uabi=). Units are put on their exact points with SetUnitX/SetUnitY, which skip CreateUnit's free-spot
// search, as t_ally_avoidance.c puts them. Each scene has its own row, 1024 apart:
//   B (boxed): stock Footmen at (40,0), (0,32), (-40,0) round a Footman at (0,0) facing 60, attack-moved to (700,0).
//   K (back): Footmen at (40,0), (0,32), (-20,36), the walker as in B.
//   E90, E30 (ease): one Footman at (40,0), the walker facing 90 or 30, as in B.
//   X (crossing): a Shade at speed 350 from (256,0) east to (1024,0), another from (512,-256) north to (512,512).
// Rows "PB <scene> <who> t=.. x=.. y=.. a=.." every 0.03 s for 1.5 s, relative to the scene's origin, to
// allyboxed.txt. The result is in docs/games/warcraft-3/move-cell-hops.md.
//===========================================================================
// globals
//     unit array pb_units
//     string array pb_names
//     real array pb_ox
//     real array pb_oy
//     integer pb_count = 0
//     real pb_time = 0.0
// endglobals

function PB_Put takes integer id, string name, real ox, real oy, real x, real y, real facing returns unit
    local unit u = CreateUnit(Player(0), id, ox + x + 4000.0, oy + y, facing)
    call SetUnitX(u, ox + x)
    call SetUnitY(u, oy + y)
    call SetUnitFacing(u, facing)
    set pb_units[pb_count] = u
    set pb_names[pb_count] = name
    set pb_ox[pb_count] = ox
    set pb_oy[pb_count] = oy
    set pb_count = pb_count + 1
    return u
endfunction

function PB_Tick takes nothing returns nothing
    local integer i = 0
    set pb_time = pb_time + 0.03
    loop
        exitwhen i >= pb_count
        if pb_names[i] != "ally" then
            call Preload("PB " + pb_names[i] + " t=" + R2SW(pb_time, 1, 2) + " x=" + R2SW(GetUnitX(pb_units[i]) - pb_ox[i], 1, 1) + " y=" + R2SW(GetUnitY(pb_units[i]) - pb_oy[i], 1, 1) + " a=" + R2SW(GetUnitFacing(pb_units[i]), 1, 0))
        endif
        set i = i + 1
    endloop
    if pb_time > 1.5 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PB done")
        call PreloadGenEnd("allyboxed.txt")
    endif
endfunction

function PB_Walker takes string name, real oy, real facing returns unit
    local unit u = PB_Put('hfoo', name, -2560.0, oy, 0.0, 0.0, facing)
    return u
endfunction

function Probe_Start takes nothing returns nothing
    local unit b
    local unit k
    local unit e90
    local unit e30
    local unit xe
    local unit xn
    call PreloadGenClear()
    call PreloadGenStart()
    call PB_Put('hfoo', "ally", -2560.0, 2048.0, 40.0, 0.0, 0.0)
    call PB_Put('hfoo', "ally", -2560.0, 2048.0, 0.0, 32.0, 0.0)
    call PB_Put('hfoo', "ally", -2560.0, 2048.0, -40.0, 0.0, 0.0)
    set b = PB_Walker("B", 2048.0, 60.0)
    call PB_Put('hfoo', "ally", -2560.0, 1024.0, 40.0, 0.0, 0.0)
    call PB_Put('hfoo', "ally", -2560.0, 1024.0, 0.0, 32.0, 0.0)
    call PB_Put('hfoo', "ally", -2560.0, 1024.0, -20.0, 36.0, 0.0)
    set k = PB_Walker("K", 1024.0, 60.0)
    call PB_Put('hfoo', "ally", -2560.0, 0.0, 40.0, 0.0, 0.0)
    set e90 = PB_Walker("E90", 0.0, 90.0)
    call PB_Put('hfoo', "ally", -2560.0, -1024.0, 40.0, 0.0, 0.0)
    set e30 = PB_Walker("E30", -1024.0, 30.0)
    set xe = PB_Put('ushd', "XE", -2560.0, -2048.0, 256.0, 0.0, 0.0)
    set xn = PB_Put('ushd', "XN", -2560.0, -2048.0, 512.0, -256.0, 90.0)
    call SetUnitMoveSpeed(xe, 350.0)
    call SetUnitMoveSpeed(xn, 350.0)
    call IssuePointOrder(b, "attack", -2560.0 + 700.0, 2048.0)
    call IssuePointOrder(k, "attack", -2560.0 + 700.0, 1024.0)
    call IssuePointOrder(e90, "attack", -2560.0 + 700.0, 0.0)
    call IssuePointOrder(e30, "attack", -2560.0 + 700.0, -1024.0)
    call IssuePointOrder(xe, "move", -2560.0 + 1024.0, -2048.0)
    call IssuePointOrder(xn, "move", -2560.0 + 512.0, -2048.0 + 512.0)
    call TimerStart(CreateTimer(), 0.03, true, function PB_Tick)
endfunction

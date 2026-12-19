//===========================================================================
// PROBE (issue #2726): Blight Growth and Blight Dispel of a structure that dies, and the hole of a living Farm, the
// same script in 1.29.2 and in Open Work Work (docs/games/warcraft-3/blight.md#a-dead-source).
//   python3 tools/oww.py parity blight-growth-death --ensure
// Ticks of 0.1 s:
//   PROBE E <scene> <tick> <west> <east> <south> <north>   cells of 32 from the structure to the first one whose
//                                                          Blight differs from the structure's own
//   PROBE G <scene> <tick> <row> <tiles>                   the 16 tiles of a row, south to north, 1 is blighted
// Scenes: zig a Ziggurat killed after 0.1 s, its Blight cleared at 1.6 s; farm a Farm on a disc of Blight killed after
// 0.1 s; keep a Farm made 512 east of a full-grown Ziggurat killed 0.1 s before; hole a living Farm on a disc; set a
// SetBlight(..., 384, false) hole on a disc.
//
// globals
//         integer bgd_tick = -1
//         unit bgd_unit = null
//         unit bgd_farm = null
//         real bgd_x = 2560.0
//         real bgd_y = -2048.0
// endglobals
//===========================================================================
function Bgd_Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Bgd_Edge takes real dx, real dy returns string
    local integer d = 0
    local boolean own = IsPointBlighted(bgd_x, bgd_y)
    loop
        set d = d + 1
        exitwhen d > 40 or IsPointBlighted(bgd_x + dx * 32.0 * d, bgd_y + dy * 32.0 * d) != own
    endloop
    return " " + I2S(d)
endfunction

function Bgd_Edges takes string scene returns nothing
    call Bgd_Log("E " + scene + " " + I2S(bgd_tick) + Bgd_Edge(-1.0, 0.0) + Bgd_Edge(1.0, 0.0) + Bgd_Edge(0.0, -1.0) + Bgd_Edge(0.0, 1.0))
endfunction

function Bgd_Grid takes string scene returns nothing
    local integer i
    local integer j = 0
    local string s
    loop
        exitwhen j >= 16
        set s = ""
        set i = 0
        loop
            exitwhen i >= 16
            if IsPointBlighted(bgd_x + (i - 8) * 128.0 + 64.0, bgd_y + (j - 8) * 128.0 + 64.0) then
                set s = s + "1"
            else
                set s = s + "0"
            endif
            set i = i + 1
        endloop
        call Bgd_Log("G " + scene + " " + I2S(bgd_tick) + " " + I2S(j) + " " + s)
        set j = j + 1
    endloop
endfunction

function Bgd_Clear takes nothing returns nothing
    call SetBlight(Player(0), bgd_x, bgd_y, 2400.0, false)
endfunction

function Bgd_Disc takes nothing returns nothing
    call SetBlight(Player(0), bgd_x, bgd_y, 1280.0, true)
endfunction

function Bgd_Make takes integer id, real dx returns unit
    return CreateUnit(Player(0), id, bgd_x + dx, bgd_y, 270.0)
endfunction

function Bgd_Zig takes integer t returns nothing
    if t == 0 then
        set bgd_unit = Bgd_Make('uzig', 0.0)
    elseif t == 1 then
        call KillUnit(bgd_unit)
    elseif t == 16 then
        call Bgd_Clear()
    endif
    if t <= 16 or ModuloInteger(t, 5) == 0 then
        call Bgd_Edges("zig")
    endif
    if t == 60 then
        call RemoveUnit(bgd_unit)
        call Bgd_Clear()
    endif
endfunction

function Bgd_Farm takes integer t returns nothing
    if t == 70 then
        call Bgd_Disc()
        set bgd_unit = Bgd_Make('hhou', 0.0)
    elseif t == 71 then
        call KillUnit(bgd_unit)
    endif
    if t <= 85 then
        call Bgd_Edges("farm")
    elseif t == 90 then
        call RemoveUnit(bgd_unit)
        call Bgd_Clear()
    endif
endfunction

function Bgd_Keep takes integer t returns nothing
    if t == 100 then
        set bgd_unit = Bgd_Make('uzig', 0.0)
    elseif t == 115 then
        call KillUnit(bgd_unit)
    elseif t == 116 then
        set bgd_farm = Bgd_Make('hhou', 512.0)
    elseif t == 118 or t == 126 then
        call Bgd_Grid("keep")
    elseif t == 127 then
        call RemoveUnit(bgd_unit)
        call RemoveUnit(bgd_farm)
        call Bgd_Clear()
    endif
endfunction

function Bgd_Hole takes integer t returns nothing
    if t == 130 then
        call Bgd_Disc()
        set bgd_unit = Bgd_Make('hhou', 0.0)
    elseif t == 132 or t == 134 or t == 135 or t == 142 then
        call Bgd_Grid("hole")
    elseif t == 143 then
        call RemoveUnit(bgd_unit)
        call Bgd_Clear()
    elseif t == 145 then
        call Bgd_Disc()
        call SetBlight(Player(0), bgd_x, bgd_y, 384.0, false)
        call Bgd_Grid("set")
    elseif t == 146 then
        call PauseTimer(GetExpiredTimer())
        call Bgd_Log("done S end")
        call PreloadGenEnd("blight-growth-death.txt")
    endif
endfunction

function Bgd_Tick takes nothing returns nothing
    set bgd_tick = bgd_tick + 1
    if bgd_tick <= 60 then
        call Bgd_Zig(bgd_tick)
    elseif bgd_tick >= 130 then
        call Bgd_Hole(bgd_tick)
    elseif bgd_tick >= 100 then
        call Bgd_Keep(bgd_tick)
    elseif bgd_tick >= 70 then
        call Bgd_Farm(bgd_tick)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call TimerStart(CreateTimer(), 0.1, true, function Bgd_Tick)
endfunction

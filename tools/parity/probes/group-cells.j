// #2035: the order an area query visits units in. 64 Footmen in a row (then a column), oldest at the low end.
// globals
// unit array probe_u
// integer probe_n = 0
// string probe_row = ""
// integer probe_len = 0
// group probe_g = null
// endglobals
function Probe_Flush takes nothing returns nothing
    call Preload("PROBE " + probe_row)
    set probe_row = "  .."
    set probe_len = 0
endfunction
function Probe_Note takes integer i returns nothing
    set probe_row = probe_row + " " + I2S(i)
    set probe_len = probe_len + 1
    if probe_len == 40 then
        call Probe_Flush()
    endif
endfunction
function Probe_Filter takes nothing returns boolean
    if GetOwningPlayer(GetFilterUnit()) == Player(0) and GetUnitUserData(GetFilterUnit()) > 0 then
        call Probe_Note(GetUnitUserData(GetFilterUnit()))
    endif
    return false
endfunction
function Probe_Area takes string label, real x, real y returns nothing
    set probe_row = label + " range"
    set probe_len = 0
    call GroupEnumUnitsInRange(probe_g, x, y, 2500., Filter(function Probe_Filter))
    call Probe_Flush()
endfunction
function Probe_Clear takes nothing returns nothing
    loop
        exitwhen probe_n == 0
        call RemoveUnit(probe_u[probe_n])
        set probe_n = probe_n - 1
    endloop
endfunction
function Probe_Line takes real x, real y, real dx, real dy, integer count returns nothing
    loop
        exitwhen probe_n == count
        set probe_n = probe_n + 1
        set probe_u[probe_n] = CreateUnit(Player(0), 'hfoo', x, y, 0.)
        call SetUnitX(probe_u[probe_n], x + dx*probe_n)
        call SetUnitY(probe_u[probe_n], y + dy*probe_n)
        call SetUnitUserData(probe_u[probe_n], probe_n)
    endloop
endfunction
function Probe_Column takes nothing returns nothing
    call Probe_Line(-1000., -1000., 0., 32., 64)
    call Probe_Area("column", -1000., 0.)
    // Moving a unit inside its place and back, then out and back.
    call SetUnitX(probe_u[3], -990.)
    call Probe_Area("nudged3", -1000., 0.)
    call SetUnitX(probe_u[3], 1000.)
    call SetUnitX(probe_u[3], -1000.)
    call Probe_Area("away3", -1000., 0.)
    call Preload("PROBE done S end")
    call PreloadGenEnd("group-cells.txt")
endfunction
function Probe_Row takes nothing returns nothing
    call Probe_Line(-1000., -1000., 32., 0., 64)
    call Probe_Area("row", 0., -1000.)
    call Probe_Clear()
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Column)
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set probe_g = CreateGroup()
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Row)
endfunction

// globals
// unit array probe_u
// string probe_trace = ""
// endglobals

function Probe_Visit takes nothing returns nothing
    set probe_trace = probe_trace + " " + I2S(GetUnitUserData(GetEnumUnit()))
endfunction

function Probe_Read takes integer lo, integer hi, boolean backwards returns nothing
    local group g = CreateGroup()
    local integer i = lo
    loop
        exitwhen i > hi
        if backwards then
            call GroupAddUnit(g, probe_u[hi + lo - i])
        else
            call GroupAddUnit(g, probe_u[i])
        endif
        set i = i + 1
    endloop
    set probe_trace = ""
    call ForGroup(g, function Probe_Visit)
    call Preload("PROBE cohort " + I2S(lo) + "-" + I2S(hi) + probe_trace)
    call DestroyGroup(g)
endfunction

function Probe_Spawn takes integer offset, real y returns nothing
    local integer i = 1
    loop
        exitwhen i > 24
        set probe_u[offset+i] = CreateUnit(Player(0), 'hfoo', 100.*i, y, 0.)
        call SetUnitUserData(probe_u[offset+i], offset+i)
        set i = i + 1
    endloop
    call Probe_Read(offset+1, offset+24, false)
    call Probe_Read(offset+1, offset+24, true)
endfunction

function Probe_Timer takes nothing returns nothing
    call Probe_Spawn(24, -3300.)
    call Probe_Read(1, 48, false)
    call Probe_Read(1, 48, true)
    call Probe_Read(22, 27, false)
    call Preload("PROBE done S end")
    call PreloadGenEnd("group-cohorts.txt")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Probe_Spawn(0, -3000.)
    call TimerStart(CreateTimer(), .5, false, function Probe_Timer)
endfunction


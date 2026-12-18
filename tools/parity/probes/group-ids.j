// #2035: how 1.29.2 hands out the ids a group sorts by. Footmen at map start, then batches from timers, listed together.
// globals
// unit array probe_u
// integer probe_n = 0
// string probe_row = ""
// integer probe_len = 0
// integer probe_step = 0
// group probe_g = null
// endglobals
function Probe_Visit takes nothing returns nothing
    set probe_row = probe_row + " " + I2S(GetUnitUserData(GetEnumUnit()))
    set probe_len = probe_len + 1
    if probe_len == 40 then
        call Preload("PROBE " + probe_row)
        set probe_row = "  .."
        set probe_len = 0
    endif
endfunction
function Probe_Read takes string label returns nothing
    local integer i = 1
    call GroupClear(probe_g)
    loop
        exitwhen i > probe_n
        call GroupAddUnit(probe_g, probe_u[i])
        set i = i + 1
    endloop
    set probe_row = label
    set probe_len = 0
    call ForGroup(probe_g, function Probe_Visit)
    call Preload("PROBE " + probe_row)
endfunction
function Probe_Spawn takes integer count returns nothing
    local integer i = 0
    loop
        exitwhen i >= count
        set probe_n = probe_n + 1
        set probe_u[probe_n] = CreateUnit(Player(0), 'hfoo', -1500. + 100.*ModuloInteger(probe_n, 30), -3000. - 100.*(probe_n/30), 0.)
        call SetUnitUserData(probe_u[probe_n], probe_n)
        set i = i + 1
    endloop
endfunction
function Probe_Timer takes nothing returns nothing
    local integer i = 10
    set probe_step = probe_step + 1
    if probe_step <= 3 then
        call Probe_Spawn(60)
        call Probe_Read("timer" + I2S(probe_step))
    elseif probe_step == 4 then
        loop
            exitwhen i > 14
            call RemoveUnit(probe_u[i])
            set probe_u[i] = null
            set i = i + 1
        endloop
    elseif probe_step == 6 then
        call Probe_Spawn(8)
        call Probe_Read("reuse")
        call Preload("PROBE done S end")
        call PreloadGenEnd("group-ids.txt")
    endif
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set probe_g = CreateGroup()
    call Probe_Spawn(30)
    call Probe_Read("start")
    call TimerStart(CreateTimer(), 0.5, true, function Probe_Timer)
endfunction

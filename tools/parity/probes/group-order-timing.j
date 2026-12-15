// #2035. Rebuild the same permutation with the same four units, then with four created by a timer.
// globals
// unit array probe_member
// group probe_group = null
// string probe_order = ""
// endglobals

function Probe_Visit takes nothing returns nothing
    set probe_order = probe_order + I2S(GetUnitUserData(GetEnumUnit()))
endfunction

function Probe_Read takes string label returns nothing
    set probe_order = ""
    call ForGroup(probe_group, function Probe_Visit)
    call Preload("PROBE " + label + " first=" + I2S(GetUnitUserData(FirstOfGroup(probe_group))) + " for=" + probe_order)
endfunction

function Probe_Fill takes nothing returns nothing
    call GroupClear(probe_group)
    call GroupAddUnit(probe_group, probe_member[3])
    call GroupAddUnit(probe_group, probe_member[1])
    call GroupAddUnit(probe_group, probe_member[4])
    call GroupAddUnit(probe_group, probe_member[2])
endfunction

function Probe_Create takes real y returns nothing
    local integer i = 1
    loop
        exitwhen i > 4
        set probe_member[i] = CreateUnit(Player(0), 'hfoo', 100.0 * i, y, 0.0)
        call SetUnitUserData(probe_member[i], i)
        set i = i + 1
    endloop
    call Probe_Fill()
endfunction

function Probe_Timer takes nothing returns nothing
    call Probe_Read("retained")
    call Probe_Fill()
    call Probe_Read("refilled")
    call Probe_Create(-3300.0)
    call Probe_Read("created later")
    call GroupRemoveUnit(probe_group, probe_member[1])
    call GroupAddUnit(probe_group, probe_member[1])
    call Probe_Read("readded")
    call Preload("PROBE done S end")
    call PreloadGenEnd("group-order-timing.txt")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set probe_group = CreateGroup()
    call Probe_Create(-3000.0)
    call Probe_Read("initial")
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Timer)
endfunction

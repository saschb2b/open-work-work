// globals
// integer c = 0
// integer v = 0
// endglobals

function Increment takes integer x returns integer
    return x + 1
endfunction

function Eight takes nothing returns nothing
    set v = 1
    set v = 1
    set v = 1
    set v = 1
    loop
        set c = c + 1
        set v = c + 1
        exitwhen c >= 400000
    endloop
endfunction

function Single takes nothing returns nothing
    loop
        exitwhen c >= 500000
        set c = c + 1
    endloop
endfunction

function Extra takes nothing returns nothing
    local integer i = 0
    local integer z = 0
    loop
        exitwhen i >= 400000
        set i = i + 1
        set c = c + 1
        set z = z + 1
    endloop
endfunction

function Zero takes nothing returns nothing
    local integer i = 0
    local integer z = 0
    loop
        exitwhen i >= 400000
        set i = i + 1
        set c = c + 1 + z
    endloop
endfunction

function Nested takes nothing returns nothing
    local integer i = 0
    local integer z = 0
    loop
        exitwhen i >= 400000
        set i = i + 1
        set c = Increment(c)
    endloop
endfunction

function Measure takes string name returns nothing
    set c = 0
    call ExecuteFunc(name)
    call Preload("PROBE " + name + " " + I2S(c))
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Measure("Eight")
    call Measure("Single")
    call Measure("Extra")
    call Measure("Zero")
    call Measure("Nested")
    call Preload("PROBE done S end")
    call PreloadGenEnd("vm-variants.txt")
endfunction

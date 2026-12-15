// globals
// integer c = 0
// integer v = 0
// endglobals
function Inc takes integer x returns integer
    return x + 1
endfunction
function Pick takes integer x returns integer
    if x > 0 then
        return x
    endif
    return -x
endfunction
function Cost0 takes nothing returns nothing
    loop
        set c = c + 1

        exitwhen c >= 400000
    endloop
endfunction

function Cost1 takes nothing returns nothing
    loop
        set c = c + 1
        set v = c
        exitwhen c >= 400000
    endloop
endfunction

function Cost2 takes nothing returns nothing
    loop
        set c = c + 1
        set v = c + 1
        exitwhen c >= 400000
    endloop
endfunction

function Cost3 takes nothing returns nothing
    loop
        set c = c + 1
        set v = c + 1 + 1
        exitwhen c >= 400000
    endloop
endfunction

function Cost4 takes nothing returns nothing
    loop
        set c = c + 1
        set v = Inc(c)
        exitwhen c >= 400000
    endloop
endfunction

function Cost5 takes nothing returns nothing
    loop
        set c = c + 1
        set v = Pick(c)
        exitwhen c >= 400000
    endloop
endfunction

function Cost6 takes nothing returns nothing
    loop
        set c = c + 1
        if true then
        endif
        exitwhen c >= 400000
    endloop
endfunction

function Cost7 takes nothing returns nothing
    loop
        set c = c + 1
        if c > 0 then
        endif
        exitwhen c >= 400000
    endloop
endfunction

function Cost8 takes nothing returns nothing
    loop
        set c = c + 1
        if c > 0 then
            set v = 0
        endif
        exitwhen c >= 400000
    endloop
endfunction

function Cost9 takes nothing returns nothing
    loop
        set c = c + 1
        if c < 0 then
            set v = 0
        endif
        exitwhen c >= 400000
    endloop
endfunction

function Cost10 takes nothing returns nothing
    loop
        set c = c + 1
        exitwhen false and true
        exitwhen c >= 400000
    endloop
endfunction

function Cost11 takes nothing returns nothing
    loop
        set c = c + 1
        exitwhen true and false
        exitwhen c >= 400000
    endloop
endfunction

function Cost12 takes nothing returns nothing
    loop
        set c = c + 1
        exitwhen c < 0 and c > 1
        exitwhen c >= 400000
    endloop
endfunction

function Cost13 takes nothing returns nothing
    loop
        set c = c + 1
        exitwhen c > 0 and c < 0
        exitwhen c >= 400000
    endloop
endfunction

function Cost14 takes nothing returns nothing
    loop
        set c = c + 1
        set v = -c
        exitwhen c >= 400000
    endloop
endfunction

function Cost15 takes nothing returns nothing
    loop
        set c = c + 1
        set v = R2I(1.0)
        exitwhen c >= 400000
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
    call Measure("Cost0")
    call Measure("Cost1")
    call Measure("Cost2")
    call Measure("Cost3")
    call Measure("Cost4")
    call Measure("Cost5")
    call Measure("Cost6")
    call Measure("Cost7")
    call Measure("Cost8")
    call Measure("Cost9")
    call Measure("Cost10")
    call Measure("Cost11")
    call Measure("Cost12")
    call Measure("Cost13")
    call Measure("Cost14")
    call Measure("Cost15")
    call Preload("PROBE done S end")
    call PreloadGenEnd("vm-operations.txt")
endfunction

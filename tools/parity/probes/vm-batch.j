// globals
// integer c = 0
// integer v = 0
// endglobals
function Seven takes nothing returns nothing
    set v = 1
    set v = 1
    set v = -c
    loop
        set c = c + 1
        set v = c + 1
        exitwhen c >= 400000
    endloop
endfunction
function Batch takes integer n returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        set i = i + 1
        set c = c + 1
    endloop
endfunction
function Twice takes nothing returns nothing
    call Batch(100000)
    call Batch(100000)
endfunction
function Original takes nothing returns nothing
    set c = 0
    call Batch(400000)
endfunction
function Probe_Start takes nothing returns nothing
    local texttag tag
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Seven")
    call Preload("PROBE seven " + I2S(c))
    set c = 0
    call ExecuteFunc("Twice")
    call Preload("PROBE twice " + I2S(c))
    call ExecuteFunc("Original")
    call Preload("PROBE original " + I2S(c))
    loop
        set tag = CreateTextTag()
        set i = i + 1
        if tag == null then
            call Preload("PROBE null " + I2S(i) + " id " + I2S(GetHandleId(tag)))
        endif
        exitwhen i >= 101
    endloop
    call Preload("PROBE format " + R2SW(1.5, 0, -1) + "/" + R2SW(-0.25, 8, -2) + "/" + R2SW(1.23456789, 0, -9))
    call Preload("PROBE done S end")
    call PreloadGenEnd("vm-batch.txt")
endfunction

//===========================================================================
// PROBE: in which order a flushed hashtable lets go of its entries. Each entry is the last one to name a location that
// is removed, so its number is free the moment the entry goes and the last one freed is the first one given. Every row
// lists the entries, by their place in the order they were saved in, in the order in which their numbers come back.
//
// globals
//     hashtable array table
//     integer array place
//     integer tables = 0
//     integer first = 0
//     integer top = 0
//     integer saved = 0
//     location array keep
//     integer keeps = 0
//     integer stage = 0
//     integer many = 0
//     integer manyFirst = 0
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Next takes nothing returns integer
    set keep[keeps] = Location(0.0, 0.0)
    set keeps = keeps + 1
    return GetHandleId(keep[keeps - 1])
endfunction

// Use up what is free, so that the numbers from here on are new.
function Fresh takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 80
        set top = IMaxBJ(top, Next())
        set i = i + 1
    endloop
    set first = top + 1
    set saved = 0
endfunction

function Put takes integer t, integer parent, integer child returns nothing
    local location l = Location(0.0, 0.0)
    set saved = saved + 1
    set place[GetHandleId(l) - first] = saved
    set top = IMaxBJ(top, GetHandleId(l))
    call SaveLocationHandle(table[t], parent, child, l)
    call RemoveLocation(l)
    set l = null
endfunction

function Back takes string name returns nothing
    local string s = ""
    local integer n
    local integer i = 0
    loop
        set n = Next()
        exitwhen n > top or i == 60
        if n >= first then
            set s = s + " " + I2S(place[n - first])
        else
            set s = s + " ?"
        endif
        set i = i + 1
    endloop
    set top = IMaxBJ(top, n)
    call P(name + ":" + s)
endfunction

function Fill takes integer n returns nothing
    local integer i = 1
    if n == 1 or n == 2 then
        loop
            exitwhen i > 8
            call Put(n, 1, i)
            set i = i + 1
        endloop
    elseif n == 3 then
        loop
            exitwhen i > 8
            call Put(n, 1, 9 - i)
            set i = i + 1
        endloop
    elseif n == 4 then
        loop
            exitwhen i > 8
            call Put(n, 1 + i - i / 2 * 2, i)
            set i = i + 1
        endloop
    elseif n == 5 then
        loop
            exitwhen i > 8
            call Put(n, 9 - i, 0)
            set i = i + 1
        endloop
    elseif n == 6 then
        loop
            exitwhen i > 8
            call Put(n, 1048576 + i * i * 37, 1000 - i * i * 91)
            set i = i + 1
        endloop
    elseif n == 7 then
        loop
            exitwhen i > 40
            call Put(n, 7, i * i)
            set i = i + 1
        endloop
    elseif n == 8 then
        loop
            exitwhen i > 40
            call Put(n, i * 5, i)
            set i = i + 1
        endloop
    elseif n == 9 then
        // Two entries go and come again, and two are saved over.
        loop
            exitwhen i > 8
            call Put(n, 1, i)
            set i = i + 1
        endloop
        call SaveInteger(table[n], 1, 3, 5)
    elseif n == 10 then
        // Four parents of one slot. The first loses its only entry and gets another.
        call Put(n, 4, 0)
        call Put(n, 8, 0)
        call Put(n, 12, 0)
        call Put(n, 16, 0)
    elseif n == 11 then
        // The same with a flush of the first parent.
        call Put(n, 4, 0)
        call Put(n, 8, 0)
        call Put(n, 12, 0)
        call Put(n, 16, 0)
    elseif n == 12 then
        // Integers of 40 other parents first, and of the last of these parents.
        loop
            exitwhen i > 40
            call SaveInteger(table[n], 100 + i, 0, i)
            set i = i + 1
        endloop
        call SaveInteger(table[n], 8, 0, 1)
        set i = 1
        loop
            exitwhen i > 8
            call Put(n, i, 0)
            set i = i + 1
        endloop
    elseif n == 13 then
        // Integers of 40 other children first, and of the last of these children.
        loop
            exitwhen i > 40
            call SaveInteger(table[n], 1, 100 + i, i)
            set i = i + 1
        endloop
        call SaveInteger(table[n], 1, 8, 1)
        set i = 1
        loop
            exitwhen i > 8
            call Put(n, 1, i)
            set i = i + 1
        endloop
    elseif n == 14 then
        // Below zero.
        loop
            exitwhen i > 8
            call Put(n, 1, 0 - i)
            set i = i + 1
        endloop
    elseif n == 15 then
        // Three parents of one slot with four children each, saved in turn.
        loop
            exitwhen i > 12
            call Put(n, 4 * (i - (i - 1) / 3 * 3), i)
            set i = i + 1
        endloop
    endif
endfunction

function Again takes nothing returns nothing
    call RemoveSavedHandle(table[9], 1, 2)
    call RemoveSavedHandle(table[9], 1, 5)
    call Put(9, 1, 5)
    call Put(9, 1, 2)
    call Put(9, 1, 7)
endfunction

function Again10 takes nothing returns nothing
    call RemoveSavedHandle(table[10], 4, 0)
    call Put(10, 4, 0)
endfunction

function Again11 takes nothing returns nothing
    call FlushChildHashtable(table[11], 4)
    call Put(11, 4, 0)
endfunction

// 34000 entries, 2000 at a time.
function Many takes nothing returns nothing
    local integer i = 0
    local location l
    loop
        exitwhen i == 2000
        set l = Location(0.0, 0.0)
        set many = many + 1
        if many == 1 then
            set manyFirst = GetHandleId(l)
        endif
        call SaveLocationHandle(table[16], 1, many, l)
        call RemoveLocation(l)
        set i = i + 1
    endloop
    set l = null
    if many == 34000 then
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function ManyBack takes nothing returns nothing
    local string s = ""
    local integer i = 0
    call FlushParentHashtable(table[16])
    loop
        exitwhen i == 5
        set s = s + " " + I2S(Next() - manyFirst + 1)
        set i = i + 1
    endloop
    call P("whole, " + I2S(many) + " keys up, the first five:" + s)
    call Preload("PROBE done S end")
    call PreloadGenEnd("hashtable-flush-order.txt")
endfunction

function Flush takes integer n returns nothing
    if n == 1 then
        call FlushChildHashtable(table[n], 1)
        call Back("child, 8 keys up")
    elseif n == 2 then
        call FlushParentHashtable(table[n])
        call Back("whole, 8 keys up")
    elseif n == 3 then
        call FlushChildHashtable(table[n], 1)
        call Back("child, 8 keys down")
    elseif n == 4 then
        call FlushParentHashtable(table[n])
        call Back("whole, two parents in turn")
    elseif n == 5 then
        call FlushParentHashtable(table[n])
        call Back("whole, 8 parents down")
    elseif n == 6 then
        call FlushParentHashtable(table[n])
        call Back("whole, 8 far keys")
    elseif n == 7 then
        call FlushChildHashtable(table[n], 7)
        call Back("child, 40 keys")
    elseif n == 8 then
        call FlushParentHashtable(table[n])
        call Back("whole, 40 parents")
    elseif n == 9 then
        call FlushChildHashtable(table[n], 1)
        call Back("child, removed and saved again")
    elseif n == 10 then
        call FlushParentHashtable(table[n])
        call Back("whole, a parent emptied and filled again")
    elseif n == 11 then
        call FlushParentHashtable(table[n])
        call Back("whole, a parent flushed and filled again")
    elseif n == 12 then
        call FlushParentHashtable(table[n])
        call Back("whole, after integers of 40 parents")
    elseif n == 13 then
        call FlushChildHashtable(table[n], 1)
        call Back("child, after 40 integers")
    elseif n == 14 then
        call FlushChildHashtable(table[n], 1)
        call Back("child, 8 keys below zero")
    elseif n == 15 then
        call FlushParentHashtable(table[n])
        call Back("whole, three parents of one slot in turn")
    endif
endfunction

function Step takes nothing returns nothing
    local integer n = stage / 2 + 1
    if n > 15 then
        call PauseTimer(GetExpiredTimer())
        call Fresh()
        call TimerStart(CreateTimer(), 0.05, true, function Many)
        call TimerStart(CreateTimer(), 1.50, false, function ManyBack)
        return
    endif
    if stage - stage / 2 * 2 == 0 then
        call Fresh()
        call Fill(n)
        if n == 9 then
            call TimerStart(CreateTimer(), 0.02, false, function Again)
        elseif n == 10 then
            call TimerStart(CreateTimer(), 0.02, false, function Again10)
        elseif n == 11 then
            call TimerStart(CreateTimer(), 0.02, false, function Again11)
        endif
    else
        call Flush(n)
    endif
    set stage = stage + 1
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 1
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i > 16
        set table[i] = InitHashtable()
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.10, true, function Step)
endfunction

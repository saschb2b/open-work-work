// What becomes of a statement whose expression calls a script function that sleeps (#3393). AMAI, a computer the
// community wrote, waits in functions it calls with `set x = f()`, `return f()`, `if a and f()` and the like.
// Each case is a thread of its own, started at 1.0 s, and every wait lasts 0.3 s.
//   1   set x = f()                          9   call f(g(), g())
//   2   local integer x = f()               10   call Native(f())
//   3   return f()                          11   elseif f() == 13
//   4   set x = 10 + f() * 2                12   set x = a[f()]
//   5   set a[f()] = f()                    13   set x = f(), and f waits three times in a loop
//   6   if f() == 7                         14   call ForForce(p, function f)
//   7   if a and f()                        15   set b = TriggerEvaluate(t), and its condition is f
//   8   exitwhen f()                        16   set x = 100 + f(), and f waits in a function it calls in a condition
// Rows: "N waits V" before each wait, "N woke V" after it, "N ends V" as the statement and the lines after it are
// through.
// Run with: python3 tools/oww.py parity sleep-in-expression
// globals
//     timer se_clock = null
//     integer array se_slot
//     integer se_case = 0
// endglobals

function SE_Row takes string s returns nothing
    call Preload("PROBE " + R2SW(TimerGetElapsed(se_clock), 1, 1) + " " + s)
endfunction

function SE_Wait takes integer n, integer v returns integer
    call SE_Row(I2S(n) + " waits " + I2S(v))
    call TriggerSleepAction(0.3)
    call SE_Row(I2S(n) + " woke " + I2S(v))
    return v
endfunction

function SE_Is takes integer n, integer v returns boolean
    return SE_Wait(n, v) == v
endfunction

function SE_Ends takes integer n, integer v returns nothing
    call SE_Row(I2S(n) + " ends " + I2S(v))
endfunction

function SE_Pass takes integer n, integer v returns integer
    return SE_Wait(n, v)
endfunction

function SE_Loop takes integer n, integer rounds returns integer
    local integer i = 0
    local integer sum = 0
    loop
        exitwhen i == rounds
        set i = i + 1
        set sum = sum + SE_Wait(n, i)
    endloop
    return sum
endfunction

function SE_Deep takes integer n returns integer
    if n == 16 and SE_Is(n, 17) then
        call SE_Wait(n, 18)
        return 1
    endif
    return 2
endfunction

function SE_Two takes integer n, integer a, integer b returns nothing
    call SE_Ends(n, a * 100 + b)
endfunction

function SE_Callback takes nothing returns nothing
    call SE_Wait(14, 14)
endfunction

function SE_Condition takes nothing returns boolean
    return SE_Is(15, 15)
endfunction

function SE_Case takes nothing returns nothing
    local integer n = se_case
    local integer x = 0
    local integer y
    local trigger t
    if n == 1 then
        set x = SE_Wait(n, 1)
        call SE_Ends(n, x)
    elseif n == 3 then
        set x = SE_Pass(n, 3)
        call SE_Ends(n, x)
    elseif n == 4 then
        set x = 10 + SE_Wait(n, 4) * 2
        call SE_Ends(n, x)
    elseif n == 5 then
        set se_slot[SE_Wait(n, 5)] = SE_Wait(n, 6)
        call SE_Ends(n, se_slot[5])
    elseif n == 6 then
        if SE_Wait(n, 7) == 7 then
            call SE_Ends(n, 1)
        else
            call SE_Ends(n, 0)
        endif
    elseif n == 7 then
        if x == 0 and SE_Is(n, 8) then
            call SE_Ends(n, 1)
        else
            call SE_Ends(n, 0)
        endif
    elseif n == 8 then
        loop
            set x = x + 1
            exitwhen SE_Is(n, x) and x == 2
        endloop
        call SE_Ends(n, x)
    elseif n == 9 then
        call SE_Two(n, SE_Wait(n, 10), SE_Wait(n, 11))
    elseif n == 10 then
        call SE_Row("10 ends " + I2S(SE_Wait(n, 12)))
    elseif n == 11 then
        if x == 1 then
            call SE_Ends(n, 0)
        elseif SE_Wait(n, 13) == 13 then
            call SE_Ends(n, 1)
        else
            call SE_Ends(n, 2)
        endif
    elseif n == 12 then
        set se_slot[20] = 21
        set x = se_slot[SE_Wait(n, 20)]
        call SE_Ends(n, x)
    elseif n == 13 then
        set x = SE_Loop(n, 3)
        call SE_Ends(n, x)
    elseif n == 14 then
        call ForForce(bj_FORCE_PLAYER[0], function SE_Callback)
        call SE_Ends(n, 14)
    elseif n == 15 then
        set t = CreateTrigger()
        call TriggerAddCondition(t, Condition(function SE_Condition))
        if TriggerEvaluate(t) then
            set x = 1
        endif
        call SE_Ends(n, x)
    elseif n == 16 then
        set x = 100 + SE_Deep(n)
        call SE_Ends(n, x)
    endif
endfunction

function SE_Local takes nothing returns nothing
    local integer x = SE_Wait(2, 2)
    call SE_Ends(2, x)
endfunction

function SE_Finish takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("sleep-in-expression.txt")
endfunction

function SE_Go takes nothing returns nothing
    local integer i = 1
    local trigger t
    set se_clock = CreateTimer()
    call TimerStart(se_clock, 1000.0, false, null)
    loop
        exitwhen i == 17
        set se_case = i
        set t = CreateTrigger()
        if i == 2 then
            call TriggerAddAction(t, function SE_Local)
        else
            call TriggerAddAction(t, function SE_Case)
        endif
        call TriggerExecute(t)
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 4.0, false, function SE_Finish)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 1.0, false, function SE_Go)
endfunction

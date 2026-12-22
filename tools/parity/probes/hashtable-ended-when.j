//===========================================================================
// PROBE: the moment from which the hashtable entry of an object loads as null, for those that are still there right
// after the call that ends them (hashtable-ended.j): a removed unit, the item of a removed Hero, and the event and the
// condition of a destroyed trigger. The calls run at each of the five milliseconds of the clock's 5 ms step. The looks
// come from the same callback after the call, from a function it calls, from a trigger it executes, from a timer that
// expires at the same time, from timers of 0.0 started there before and after the call, and then every millisecond.
// Each row lists the first look that found null.
//
// globals
//     hashtable ht = null
//     integer round = -1
//     integer ticks = 0
//     string array found
//     string array names
//     trigger looker = null
//     timer clock = null
//     unit array victim
//     unit array hero
//     trigger array doomed
//     string when = ""
//     unit thrall = null
//     trigger killer = null
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Yes takes nothing returns boolean
    return true
endfunction

function Note takes integer n, handle load returns nothing
    if load == null and found[round * 10 + n] == null then
        set found[round * 10 + n] = when
    endif
endfunction

function Look takes nothing returns nothing
    call Note(0, LoadUnitHandle(ht, round, 0))
    call Note(1, LoadUnitHandle(ht, round, 1))
    call Note(2, LoadItemHandle(ht, round, 2))
    call Note(3, LoadTriggerHandle(ht, round, 3))
    call Note(4, LoadTriggerEventHandle(ht, round, 4))
    call Note(5, LoadTriggerConditionHandle(ht, round, 5))
endfunction

function Same takes nothing returns nothing
    set when = "timer at the same time"
    call Look()
endfunction

function Early takes nothing returns nothing
    set when = "timer of 0.0 from before the call"
    call Look()
endfunction

function Zero takes nothing returns nothing
    set when = "timer of 0.0"
    call Look()
endfunction

function Tick takes nothing returns nothing
    set ticks = ticks + 1
    set when = "+" + I2S(ticks) + "ms"
    call Look()
    if ticks == 12 then
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Act takes nothing returns nothing
    set round = round + 1
    set ticks = 0
    call TimerStart(CreateTimer(), 0.00, false, function Early)
    call RemoveUnit(victim[round])
    call RemoveUnit(hero[round])
    call DestroyTrigger(doomed[round])
    set when = "after the call"
    call Look()
    set when = "in a function it calls"
    call ExecuteFunc("Look")
    set when = "in a trigger it executes"
    call TriggerExecute(looker)
    set when = "after both"
    call Look()
    call TimerStart(CreateTimer(), 0.00, false, function Zero)
    call TimerStart(clock, 0.001, true, function Tick)
endfunction

// A unit removed by a trigger's action that a unit's death runs, looked at by the function that killed.
function Removes takes nothing returns nothing
    call RemoveUnit(LoadUnitHandle(ht, 9, 0))
endfunction

function Dies takes nothing returns nothing
    set round = 9
    set when = "before"
    call Look()
    call KillUnit(thrall)
    set when = "after the event's trigger"
    call Look()
    call TimerStart(CreateTimer(), 0.00, false, function Zero)
endfunction

function Waits takes nothing returns nothing
    set round = 8
    call RemoveUnit(LoadUnitHandle(ht, 8, 0))
    set when = "after the call"
    call Look()
    call TriggerSleepAction(0.00)
    set when = "after a wait of 0.0"
    call Look()
endfunction

// The same from a timer of 0.0, whose moment lies between two milliseconds.
function Chained takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.00, false, function Early)
    call RemoveUnit(LoadUnitHandle(ht, 7, 0))
    set when = "after the call"
    call Look()
    call TimerStart(CreateTimer(), 0.00, false, function Zero)
endfunction

function Chain takes nothing returns nothing
    set round = 7
    call TimerStart(CreateTimer(), 0.00, false, function Chained)
endfunction

function Report takes nothing returns nothing
    local integer i = 0
    local integer n
    loop
        exitwhen i > 4
        set n = 0
        loop
            exitwhen n > 5
            call P("step +" + I2S(i) + "ms, " + names[n] + ": " + found[i * 10 + n])
            set n = n + 1
        endloop
        set i = i + 1
    endloop
    call P("removed by a death's trigger: " + found[90])
    call P("removed by a thread that waits: " + found[80])
    call P("removed by a timer of 0.0: " + found[70])
    call Preload("PROBE done S end")
    call PreloadGenEnd("hashtable-ended-when.txt")
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 0
    local trigger t
    call PreloadGenClear()
    call PreloadGenStart()
    set names[0] = "removed unit"
    set names[1] = "removed Hero"
    set names[2] = "item of the removed Hero"
    set names[3] = "destroyed trigger"
    set names[4] = "its event"
    set names[5] = "its condition"
    set ht = InitHashtable()
    set clock = CreateTimer()
    set looker = CreateTrigger()
    call TriggerAddAction(looker, function Look)
    loop
        exitwhen i > 4
        set victim[i] = CreateUnit(Player(15), 'hfoo', 100.0 * i, 0.0, 0.0)
        set hero[i] = CreateUnit(Player(15), 'Hpal', 100.0 * i, 200.0, 0.0)
        set doomed[i] = CreateTrigger()
        call SaveUnitHandle(ht, i, 0, victim[i])
        call SaveUnitHandle(ht, i, 1, hero[i])
        call SaveItemHandle(ht, i, 2, UnitAddItemById(hero[i], 'ratf'))
        call SaveTriggerHandle(ht, i, 3, doomed[i])
        call SaveTriggerEventHandle(ht, i, 4, TriggerRegisterTimerEvent(doomed[i], 500.0, false))
        call SaveTriggerConditionHandle(ht, i, 5, TriggerAddCondition(doomed[i], Condition(function Yes)))
        // 1.000, 1.201, 1.402, 1.603 and 1.804: each a millisecond further into the step.
        call TimerStart(CreateTimer(), 1.0 + 0.201 * i, false, function Act)
        call TimerStart(CreateTimer(), 1.0 + 0.201 * i, false, function Same)
        set i = i + 1
    endloop
    set thrall = CreateUnit(Player(15), 'hfoo', 0.0, 400.0, 0.0)
    call SaveUnitHandle(ht, 9, 0, CreateUnit(Player(15), 'hfoo', 100.0, 400.0, 0.0))
    set killer = CreateTrigger()
    call TriggerRegisterDeathEvent(killer, thrall)
    call TriggerAddAction(killer, function Removes)
    call TimerStart(CreateTimer(), 3.0, false, function Dies)
    call SaveUnitHandle(ht, 8, 0, CreateUnit(Player(15), 'hfoo', 200.0, 400.0, 0.0))
    call SaveUnitHandle(ht, 7, 0, CreateUnit(Player(15), 'hfoo', 300.0, 400.0, 0.0))
    call TimerStart(CreateTimer(), 5.0, false, function Chain)
    set t = CreateTrigger()
    call TriggerRegisterTimerEvent(t, 4.0, false)
    call TriggerAddAction(t, function Waits)
    call TimerStart(CreateTimer(), 6.0, false, function Report)
endfunction

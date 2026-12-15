// Lost Temple #2420. Six orders 31 ms apart. Interrupt the first swing of pairs 3–5.
// Each hit logs pair, swing number, elapsed time and seconds since EVENT_UNIT_ATTACKED.
// globals
//     timer rf_clock = null
//     unit array rf_a
//     unit array rf_t
//     real array rf_when
//     integer array rf_n
//     integer rf_i = 0
// endglobals
function RF_Event takes nothing returns nothing
    local integer i = 0
    local real now = TimerGetElapsed(rf_clock)
    loop
        exitwhen i == 6 or rf_t[i] == GetTriggerUnit()
        set i = i + 1
    endloop
    if GetTriggerEventId() == EVENT_UNIT_ATTACKED then
        set rf_when[i] = now
        set rf_n[i] = rf_n[i] + 1
        call Preload("PROBE swing " + I2S(i) + " " + I2S(rf_n[i]) + " " + R2S(now))
        if i >= 3 and rf_n[i] == 1 then
            call BlzUnitInterruptAttack(rf_a[i])
        endif
    else
        call Preload("PROBE hit " + I2S(i) + " " + I2S(rf_n[i]) + " " + R2S(now) + " " + R2S(now - rf_when[i]))
    endif
endfunction
function RF_Start takes nothing returns nothing
    local integer i = rf_i
    local real y = -3550.0 + I2R(i - 3) * 380.0
    local trigger t = CreateTrigger()
    set rf_a[i] = CreateUnit(Player(0), 'hrif', 500.0, y, 0.0)
    set rf_t[i] = CreateUnit(Player(1), 'hfoo', 750.0, y, 180.0)
    call PauseUnit(rf_t[i], true)
    call TriggerRegisterUnitEvent(t, rf_t[i], EVENT_UNIT_ATTACKED)
    call TriggerRegisterUnitEvent(t, rf_t[i], EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function RF_Event)
    call IssueTargetOrder(rf_a[i], "attack", rf_t[i])
    set rf_i = i + 1
    if rf_i == 6 then
        call PauseTimer(GetExpiredTimer())
    endif
endfunction
function RF_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("rifle.txt")
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set rf_clock = CreateTimer()
    call TimerStart(rf_clock, 50.0, false, null)
    call TimerStart(CreateTimer(), 0.031, true, function RF_Start)
    call TimerStart(CreateTimer(), 6.0, false, function RF_End)
endfunction

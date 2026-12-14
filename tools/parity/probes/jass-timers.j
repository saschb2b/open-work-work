//===========================================================================
// PROBE (JASS discovery): timer and TriggerSleepAction contracts, each row stamped with the game time from a master
// clock timer (TimerGetElapsed of a long one-shot). Covers: one-shot timers of 0 / 0.01 / 0.05 / 0.1 / 0.5 s, periodic
// 0.05 and 0.01 s counts, firing order of timers that expire together (started in reverse creation order), a timer
// started with timeout 0 inside a callback, pause / resume remaining time, TimerStart on a running timer,
// TimerGetRemaining / TimerGetElapsed / TimerGetTimeout on unstarted, running, paused and expired timers, destroying
// a timer in its own callback, TriggerSleepAction(d) for many d (real time slept in game time), and PolledWait.
// Rows are "T=<seconds> tag ..."; the first column is the clock, so a difference is a timing difference.
// Run: python3 tools/parity/probes/jass-multi.py tools/parity/probes/jass-timers.j build/jass/jass-timers
//
// globals
//     timer probe_clock = null
//     timer array probe_tm
//     integer probe_n = 0
//     integer probe_per = 0
//     integer probe_per2 = 0
//     timer probe_pauset = null
//     timer probe_restart = null
//     timer probe_selfdestroy = null
// endglobals
//===========================================================================
function Probe_P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Probe_T takes nothing returns string
    return "T=" + R2SW(TimerGetElapsed(probe_clock), 1, 3)
endfunction

function Probe_Log takes string s returns nothing
    call Probe_P(Probe_T() + " " + s)
endfunction

function Probe_B takes boolean b returns string
    if b then
        return "T"
    endif
    return "F"
endfunction

function Probe_R3 takes real r returns string
    return R2SW(r, 1, 3)
endfunction

// ---- one-shot timers -------------------------------------------------------
function Probe_OneShot takes nothing returns nothing
    call Probe_Log("oneshot " + Probe_R3(TimerGetTimeout(GetExpiredTimer())) + " expired remaining=" + Probe_R3(TimerGetRemaining(GetExpiredTimer())) + " elapsed=" + Probe_R3(TimerGetElapsed(GetExpiredTimer())))
    call DestroyTimer(GetExpiredTimer())
endfunction

function Probe_StartOneShots takes nothing returns nothing
    call Probe_Log("oneshots start")
    call TimerStart(CreateTimer(), 0.0, false, function Probe_OneShot)
    call TimerStart(CreateTimer(), 0.001, false, function Probe_OneShot)
    call TimerStart(CreateTimer(), 0.01, false, function Probe_OneShot)
    call TimerStart(CreateTimer(), 0.05, false, function Probe_OneShot)
    call TimerStart(CreateTimer(), 0.1, false, function Probe_OneShot)
    call TimerStart(CreateTimer(), 0.25, false, function Probe_OneShot)
    call TimerStart(CreateTimer(), 0.5, false, function Probe_OneShot)
    call TimerStart(CreateTimer(), -1.0, false, function Probe_OneShot)
endfunction

// ---- periodic timers ------------------------------------------------------
function Probe_Periodic05 takes nothing returns nothing
    set probe_per = probe_per + 1
    if probe_per <= 24 then
        call Probe_Log("per05 #" + I2S(probe_per))
    endif
endfunction

function Probe_Periodic01 takes nothing returns nothing
    set probe_per2 = probe_per2 + 1
endfunction

function Probe_PeriodicStop takes nothing returns nothing
    call PauseTimer(probe_tm[0])
    call PauseTimer(probe_tm[1])
    call Probe_Log("periodic stop per05=" + I2S(probe_per) + " per01=" + I2S(probe_per2))
endfunction

function Probe_StartPeriodics takes nothing returns nothing
    set probe_per = 0
    set probe_per2 = 0
    set probe_tm[0] = CreateTimer()
    set probe_tm[1] = CreateTimer()
    call Probe_Log("periodics start")
    call TimerStart(probe_tm[0], 0.05, true, function Probe_Periodic05)
    call TimerStart(probe_tm[1], 0.01, true, function Probe_Periodic01)
    call TimerStart(CreateTimer(), 1.0, false, function Probe_PeriodicStop)
endfunction

// ---- order of timers that expire together ---------------------------------
function Probe_Order takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 4
        if GetExpiredTimer() == probe_tm[10 + i] then
            call Probe_Log("order created#" + I2S(i))
        endif
        set i = i + 1
    endloop
endfunction

function Probe_StartOrder takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 4
        set probe_tm[10 + i] = CreateTimer()
        set i = i + 1
    endloop
    call Probe_Log("order start (started 4,3,2,1,0)")
    set i = 4
    loop
        exitwhen i < 0
        call TimerStart(probe_tm[10 + i], 0.5, false, function Probe_Order)
        set i = i - 1
    endloop
endfunction

// ---- a zero timer started inside a callback -------------------------------
function Probe_ZeroInner takes nothing returns nothing
    call Probe_Log("zero inner fired")
endfunction

function Probe_ZeroOuter takes nothing returns nothing
    call Probe_Log("zero outer fired")
    call TimerStart(CreateTimer(), 0.0, false, function Probe_ZeroInner)
    call Probe_Log("zero outer after start")
endfunction

function Probe_StartZero takes nothing returns nothing
    call Probe_Log("zero start")
    call TimerStart(CreateTimer(), 0.2, false, function Probe_ZeroOuter)
endfunction

// ---- pause, resume, restart, query ---------------------------------------
function Probe_PauseExpired takes nothing returns nothing
    call Probe_Log("pause timer expired (started 1.0)")
endfunction

function Probe_PauseStep3 takes nothing returns nothing
    call Probe_Log("pause step3 remaining=" + Probe_R3(TimerGetRemaining(probe_pauset)) + " elapsed=" + Probe_R3(TimerGetElapsed(probe_pauset)))
endfunction

function Probe_PauseStep2 takes nothing returns nothing
    call Probe_Log("pause step2 (paused) remaining=" + Probe_R3(TimerGetRemaining(probe_pauset)) + " elapsed=" + Probe_R3(TimerGetElapsed(probe_pauset)))
    call ResumeTimer(probe_pauset)
    call Probe_Log("pause resumed remaining=" + Probe_R3(TimerGetRemaining(probe_pauset)))
    call TimerStart(CreateTimer(), 0.2, false, function Probe_PauseStep3)
endfunction

function Probe_PauseStep1 takes nothing returns nothing
    call Probe_Log("pause step1 running remaining=" + Probe_R3(TimerGetRemaining(probe_pauset)) + " elapsed=" + Probe_R3(TimerGetElapsed(probe_pauset)))
    call PauseTimer(probe_pauset)
    call Probe_Log("pause paused remaining=" + Probe_R3(TimerGetRemaining(probe_pauset)))
    call TimerStart(CreateTimer(), 0.3, false, function Probe_PauseStep2)
endfunction

function Probe_RestartExpired takes nothing returns nothing
    call Probe_Log("restart timer expired (started 0.4, restarted at +0.2 with 0.4)")
endfunction

function Probe_RestartStep takes nothing returns nothing
    call Probe_Log("restart step remaining=" + Probe_R3(TimerGetRemaining(probe_restart)))
    call TimerStart(probe_restart, 0.4, false, function Probe_RestartExpired)
    call Probe_Log("restart done remaining=" + Probe_R3(TimerGetRemaining(probe_restart)))
endfunction

function Probe_SelfDestroy takes nothing returns nothing
    call Probe_Log("selfdestroy fired same=" + Probe_B(GetExpiredTimer() == probe_selfdestroy))
    call DestroyTimer(GetExpiredTimer())
    call Probe_Log("selfdestroy after destroy expired_null=" + Probe_B(GetExpiredTimer() == null))
endfunction

function Probe_StartQueries takes nothing returns nothing
    local timer fresh = CreateTimer()
    call Probe_Log("fresh timer remaining=" + Probe_R3(TimerGetRemaining(fresh)) + " elapsed=" + Probe_R3(TimerGetElapsed(fresh)) + " timeout=" + Probe_R3(TimerGetTimeout(fresh)))
    call PauseTimer(fresh)
    call ResumeTimer(fresh)
    call Probe_Log("fresh after pause/resume remaining=" + Probe_R3(TimerGetRemaining(fresh)))
    set probe_pauset = CreateTimer()
    call TimerStart(probe_pauset, 1.0, false, function Probe_PauseExpired)
    call TimerStart(CreateTimer(), 0.3, false, function Probe_PauseStep1)
    set probe_restart = CreateTimer()
    call TimerStart(probe_restart, 0.4, false, function Probe_RestartExpired)
    call TimerStart(CreateTimer(), 0.2, false, function Probe_RestartStep)
    set probe_selfdestroy = CreateTimer()
    call TimerStart(probe_selfdestroy, 0.1, false, function Probe_SelfDestroy)
    call Probe_Log("outside callback expired_null=" + Probe_B(GetExpiredTimer() == null))
endfunction

// ---- TriggerSleepAction -------------------------------------------------
function Probe_Sleep takes real d returns nothing
    local real t0 = TimerGetElapsed(probe_clock)
    call TriggerSleepAction(d)
    call Probe_P("sleep " + Probe_R3(d) + " slept=" + Probe_R3(TimerGetElapsed(probe_clock) - t0))
endfunction

function Probe_Polled takes real d returns nothing
    local real t0 = TimerGetElapsed(probe_clock)
    call PolledWait(d)
    call Probe_P("polled " + Probe_R3(d) + " slept=" + Probe_R3(TimerGetElapsed(probe_clock) - t0))
endfunction

function Probe_Sleeps takes nothing returns nothing
    call Probe_P("sleeps begin")
    call Probe_Sleep(0.0)
    call Probe_Sleep(0.0)
    call Probe_Sleep(0.001)
    call Probe_Sleep(0.01)
    call Probe_Sleep(0.02)
    call Probe_Sleep(0.05)
    call Probe_Sleep(0.1)
    call Probe_Sleep(0.15)
    call Probe_Sleep(0.25)
    call Probe_Sleep(0.5)
    call Probe_Sleep(1.0)
    call Probe_Sleep(-1.0)
    call Probe_Polled(0.0)
    call Probe_Polled(0.01)
    call Probe_Polled(0.1)
    call Probe_Polled(0.5)
    call Probe_Polled(1.0)
    call Probe_P("sleeps end")
endfunction

function Probe_ClockCheck takes nothing returns nothing
    call Probe_P("clock check elapsed=" + Probe_R3(TimerGetElapsed(probe_clock)) + " remaining=" + Probe_R3(TimerGetRemaining(probe_clock)))
endfunction

function Probe_F1 takes nothing returns nothing
    call Probe_P("g1 done S end")
    call PreloadGenEnd("jass-timers-g1.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_F2 takes nothing returns nothing
    call Probe_P("g2 done S end")
    call PreloadGenEnd("jass-timers-g2.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_F3 takes nothing returns nothing
    call Probe_P("g3 done S end")
    call PreloadGenEnd("jass-timers-g3.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_F4 takes nothing returns nothing
    call Probe_P("g4 done S end")
    call PreloadGenEnd("jass-timers-g4.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_End takes nothing returns nothing
    call Probe_Log("done S end")
    call PreloadGenEnd("jass-timers.txt")
endfunction

function Probe_Run takes nothing returns nothing
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 100000.0, false, null)
    call Probe_Log("run start")
    call ExecuteFunc("Probe_Sleeps")
    call TimerStart(CreateTimer(), 8.0, false, function Probe_StartOneShots)
    call TimerStart(CreateTimer(), 8.9, false, function Probe_F1)
    call TimerStart(CreateTimer(), 9.0, false, function Probe_StartPeriodics)
    call TimerStart(CreateTimer(), 10.6, false, function Probe_F2)
    call TimerStart(CreateTimer(), 11.0, false, function Probe_StartOrder)
    call TimerStart(CreateTimer(), 11.8, false, function Probe_F3)
    call TimerStart(CreateTimer(), 12.0, false, function Probe_StartZero)
    call TimerStart(CreateTimer(), 12.8, false, function Probe_F4)
    call TimerStart(CreateTimer(), 13.0, false, function Probe_StartQueries)
    call TimerStart(CreateTimer(), 15.0, false, function Probe_End)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Run)
endfunction

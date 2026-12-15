// Footman against a running Peasant on Lost Temple (#1867). T samples every 0.03 s, S is the
// attacked event, H is damage. Each logs case, sample, and both positions relative to (-3000,-2880).
// Cases 0-6 vary the gap, 7-9 turn north, 10-11 vary speed. See attack-reach.md.
// globals
// unit runner = null
// unit hunter = null
// integer sample = 0
// integer trial = -1
// trigger swings = null
// trigger hits = null
// endglobals

function TracePair takes string kind returns nothing
    call Preload("PROBE " + kind + " " + I2S(trial) + " " + I2S(sample) + " " + R2S(GetUnitX(hunter)+3000.) + " " + R2S(GetUnitY(hunter)+2880.) + " " + R2S(GetUnitX(runner)+3000.) + " " + R2S(GetUnitY(runner)+2880.))
endfunction

function SwingPair takes nothing returns nothing
    call TracePair("S")
endfunction

function HitPair takes nothing returns nothing
    call TracePair("H")
endfunction

function TickPair takes nothing returns nothing
    local real gap = 0.
    set sample = sample + 1
    if sample == 121 or trial == -1 then
        call RemoveUnit(runner)
        call RemoveUnit(hunter)
        set trial = trial + 1
        set sample = 0
        if trial == 12 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("pursuit.txt")
            return
        endif
        set gap = 180. + 20.*I2R(trial)
        if trial >= 7 then
            set gap = 300.
        endif
        set runner = CreateUnit(Player(1), 'hpea', -3000.+gap, -2880., 0.)
        set hunter = CreateUnit(Player(0), 'hfoo', -3000., -2880., 0.)
        call SetUnitMoveSpeed(runner, 190.)
        if trial == 10 then
            call SetUnitMoveSpeed(runner, 150.)
        elseif trial == 11 then
            call SetUnitMoveSpeed(runner, 220.)
        endif
        call TriggerRegisterUnitEvent(swings, runner, EVENT_UNIT_ATTACKED)
        call TriggerRegisterUnitEvent(hits, runner, EVENT_UNIT_DAMAGED)
        call IssuePointOrder(runner, "move", 0., -2880.)
        call IssueTargetOrder(hunter, "attack", runner)
    endif
    if trial >= 7 and trial <= 9 and sample == 30 + (trial-7)*10 then
        call IssuePointOrder(runner, "move", GetUnitX(runner), -1200.)
    endif
    call TracePair("T")
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set swings = CreateTrigger()
    set hits = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerAddAction(swings, function SwingPair)
    call TriggerAddAction(hits, function HitPair)
    call TriggerRegisterTimerEvent(t, 0.03, true)
    call TriggerAddAction(t, function TickPair)
endfunction

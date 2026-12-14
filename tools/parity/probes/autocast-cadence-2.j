// PROBE (issue #1247): the period and anchor of the idle autocast scan. autocast-cadence.j: eight idle Priests whose
// Footmen were wounded between 0 and 1.75 s all healed at 2.52 s; one ordered to move or given healon healed 0.6 s
// after the order. Here, the clock starting with the probe (T in hundredths of a second):
//   late300 .. late800   a Priest made at 0; its Footman drops to 100/420 at 300, 400, ... 800
//   made100 .. made600   a Priest made at 100, 200, ... 600 beside a Footman already at 100/420
// Twelve scenes 700 apart, each Footman paused 150 east of its Priest. Logged: "NAME made T", "NAME wound T" and
// "NAME effect T" for the Priest's first SPELL_EFFECT, for 15 s.
// Run: tools/oww.py parity tools/parity/probes/autocast-cadence-2.j --record
// globals
//     unit array ad_priest
//     unit array ad_foot
//     string array ad_name
//     integer array ad_at
//     boolean array ad_made
//     boolean array ad_done
//     integer ad_count = 0
//     timer ad_clock = null
//     integer ad_ticks = 0
// endglobals

function Ad_Now takes nothing returns string
    return I2S(R2I(TimerGetElapsed(ad_clock) * 100.0 + 0.5))
endfunction

function Ad_Effect takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= ad_count
        if ad_priest[i] == GetTriggerUnit() and not ad_done[i] then
            set ad_done[i] = true
            call Preload("PROBE " + ad_name[i] + " effect " + Ad_Now())
        endif
        set i = i + 1
    endloop
endfunction

function Ad_Make takes integer i returns nothing
    local real x = -3700.0 + 700.0 * ModuloInteger(i, 4)
    local real y = -3400.0 + 700.0 * (i / 4)
    set ad_priest[i] = CreateUnit(Player(0), 'hmpr', x, y, 0.0)
    set ad_foot[i] = CreateUnit(Player(0), 'hfoo', x + 150.0, y, 180.0)
    call SetUnitState(ad_priest[i], UNIT_STATE_MANA, GetUnitState(ad_priest[i], UNIT_STATE_MAX_MANA))
    call PauseUnit(ad_foot[i], true)
    set ad_made[i] = true
    call Preload("PROBE " + ad_name[i] + " made " + Ad_Now())
endfunction

function Ad_Tick takes nothing returns nothing
    local integer i = 0
    set ad_ticks = ad_ticks + 1
    loop
        exitwhen i >= ad_count
        if ad_at[i] == ad_ticks then
            if not ad_made[i] then
                call Ad_Make(i)
            endif
            call SetWidgetLife(ad_foot[i], 100.0)
            call Preload("PROBE " + ad_name[i] + " wound " + Ad_Now())
        endif
        set i = i + 1
    endloop
    if ad_ticks == 1500 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("autocast-cadence-2.txt")
    endif
endfunction

function Ad_Case takes string name, integer at, boolean now returns nothing
    local integer i = ad_count
    set ad_name[i] = name
    set ad_at[i] = at
    set ad_made[i] = false
    set ad_done[i] = false
    set ad_count = ad_count + 1
    if now then
        call Ad_Make(i)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger effect = CreateTrigger()
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    set ad_clock = CreateTimer()
    call TimerStart(ad_clock, 1000.0, false, null)
    loop
        exitwhen i > 5
        call Ad_Case("late" + I2S(300 + 100 * i), 300 + 100 * i, true)
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i > 5
        call Ad_Case("made" + I2S(100 + 100 * i), 100 + 100 * i, false)
        set i = i + 1
    endloop
    call TriggerRegisterPlayerUnitEvent(effect, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(effect, function Ad_Effect)
    call TimerStart(CreateTimer(), 0.01, true, function Ad_Tick)
endfunction

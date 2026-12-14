// PROBE (issue #1247): does a caster take up an ordered attack or an attack-move after a cast it was ordered in the
// middle of, with no enemy in reach afterwards? Paladin A has a script attack order on a paused Footman 1100 east;
// Paladin B attack-moves to a point 1100 east, 400 north of A. At 1.5 s each is ordered to Holy Light a wounded
// Footman of its own beside its path (5 s cooldown: one cast). It walks on if its order resumed, and stands if not.
// Logged: each caster's current order whenever it changes (the seconds since the cast order, one decimal), its
// acquisitions, its spell effect, and its x then and at 1, 2 and 3 s after.
// Run: tools/oww.py parity tools/parity/probes/cast-resume.j --record
// globals
//     unit array crs_caster
//     unit array crs_side
//     string array crs_spell
//     unit crs_far = null
//     integer array crs_order
//     timer crs_clock = null
//     integer crs_ticks = 0
// endglobals

function Crs_Now takes nothing returns string
    return R2SW(TimerGetElapsed(crs_clock), 1, 1)
endfunction

function Crs_Name takes unit u returns string
    if u == crs_caster[0] then
        return "A"
    endif
    return "B"
endfunction

function Crs_Acquired takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local string what = "side"
    if crs_ticks == 0 and TimerGetElapsed(crs_clock) == 0.0 then
        return
    endif
    if GetEventTargetUnit() == crs_far then
        set what = "far"
    endif
    call Preload("PROBE " + Crs_Name(u) + " acquired " + what + " t=" + Crs_Now())
endfunction

function Crs_X takes unit u returns string
    return I2S(R2I(GetUnitX(u) + 3800.0) / 50 * 50)
endfunction

function Crs_Effect takes nothing returns nothing
    call Preload("PROBE " + Crs_Name(GetTriggerUnit()) + " effect t=" + Crs_Now() + " x=" + Crs_X(GetTriggerUnit()))
endfunction

function Crs_Report takes integer at returns nothing
    local integer i = 0
    loop
        exitwhen i > 1
        call Preload("PROBE " + Crs_Name(crs_caster[i]) + " x+" + I2S(at) + "=" + Crs_X(crs_caster[i]))
        set i = i + 1
    endloop
endfunction

// Every 0.1 s: order changes; x at 2.5, 3.5 and 4.5 s after the cast order, about 1, 2 and 3 s after its effect.
function Crs_Tick takes nothing returns nothing
    local integer i = 0
    local integer order
    set crs_ticks = crs_ticks + 1
    loop
        exitwhen i > 1
        set order = GetUnitCurrentOrder(crs_caster[i])
        if order != crs_order[i] then
            set crs_order[i] = order
            call Preload("PROBE " + Crs_Name(crs_caster[i]) + " order " + I2S(order) + " t=" + Crs_Now())
        endif
        set i = i + 1
    endloop
    if crs_ticks == 25 or crs_ticks == 35 or crs_ticks == 45 then
        call Crs_Report((crs_ticks - 15) / 10)
    endif
    if crs_ticks == 50 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("cast-resume.txt")
    endif
endfunction

function Crs_Cast takes nothing returns nothing
    local integer i = 0
    call TimerStart(crs_clock, 1000.0, false, null)
    loop
        exitwhen i > 1
        call Preload("PROBE " + Crs_Name(crs_caster[i]) + " x=" + Crs_X(crs_caster[i]) + " order " + I2S(GetUnitCurrentOrder(crs_caster[i])))
        call Preload("PROBE " + Crs_Name(crs_caster[i]) + " cast-ordered " + I2S(IntegerTertiaryOp(IssueTargetOrder(crs_caster[i], crs_spell[i], crs_side[i]), 1, 0)))
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.1, true, function Crs_Tick)
endfunction

function Crs_Go takes nothing returns nothing
    call Preload("PROBE A attack-ordered " + I2S(IntegerTertiaryOp(IssueTargetOrder(crs_caster[0], "attack", crs_far), 1, 0)))
    call Preload("PROBE B attack-move-ordered " + I2S(IntegerTertiaryOp(IssuePointOrder(crs_caster[1], "attack", -2600.0, -2480.0), 1, 0)))
    call TimerStart(CreateTimer(), 1.5, false, function Crs_Cast)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger acquired = CreateTrigger()
    local trigger effect = CreateTrigger()
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    set crs_clock = CreateTimer()
    set crs_caster[0] = CreateUnit(Player(0), 'Hpal', -3700.0, -2880.0, 0.0)
    set crs_caster[1] = CreateUnit(Player(0), 'Hpal', -3700.0, -2480.0, 0.0)
    set crs_far = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', -2600.0, -2880.0, 180.0)
    set crs_side[0] = CreateUnit(Player(0), 'hfoo', -3300.0, -3080.0, 90.0)
    set crs_side[1] = CreateUnit(Player(0), 'hfoo', -3300.0, -2280.0, 270.0)
    set crs_spell[0] = "holybolt"
    set crs_spell[1] = "holybolt"
    call SetWidgetLife(crs_side[0], 100.0)
    call SetWidgetLife(crs_side[1], 100.0)
    call PauseUnit(crs_far, true)
    call PauseUnit(crs_side[0], true)
    call PauseUnit(crs_side[1], true)
    call SelectHeroSkill(crs_caster[0], 'AHhb')
    call SelectHeroSkill(crs_caster[1], 'AHhb')
    loop
        exitwhen i > 1
        call SetUnitState(crs_caster[i], UNIT_STATE_MANA, GetUnitState(crs_caster[i], UNIT_STATE_MAX_MANA))
        call TriggerRegisterUnitEvent(acquired, crs_caster[i], EVENT_UNIT_ACQUIRED_TARGET)
        call TriggerRegisterUnitEvent(effect, crs_caster[i], EVENT_UNIT_SPELL_EFFECT)
        set crs_order[i] = 0
        set i = i + 1
    endloop
    call TriggerAddAction(acquired, function Crs_Acquired)
    call TriggerAddAction(effect, function Crs_Effect)
    call TimerStart(CreateTimer(), 1.0, false, function Crs_Go)
endfunction

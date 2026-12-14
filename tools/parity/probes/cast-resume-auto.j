// PROBE (issue #1247): does a caster take up an ordered attack or an attack-move after an autocast interrupted it?
// Priests with Heal autocast on: A has a script attack order on a paused Footman 1500 east (beyond its 600
// acquisition), B attack-moves to a point 1500 east, 400 north of A. 1 s after the orders a Footman of each one's own,
// standing paused beside its path, loses 20 life, and the Priest's autocast Heal tops it up. A walks on if its order
// came back after the cast, and stands if not. Logged: each Priest's current order whenever it changes (seconds since
// the orders, one decimal), its acquisitions, its spell effects with x, and its x every 0.5 s from the wound to 9 s.
// Run: tools/oww.py parity tools/parity/probes/cast-resume-auto.j --record
// globals
//     unit array cra_caster
//     unit array cra_side
//     unit cra_far = null
//     integer array cra_order
//     timer cra_clock = null
//     integer cra_ticks = 0
// endglobals

function Cra_Now takes nothing returns string
    return R2SW(TimerGetElapsed(cra_clock), 1, 1)
endfunction

function Cra_Name takes unit u returns string
    if u == cra_caster[0] then
        return "A"
    endif
    return "B"
endfunction

function Cra_X takes unit u returns string
    return I2S(R2I(GetUnitX(u) + 3800.0) / 50 * 50)
endfunction

function Cra_Acquired takes nothing returns nothing
    local string what = "side"
    if GetEventTargetUnit() == cra_far then
        set what = "far"
    endif
    call Preload("PROBE " + Cra_Name(GetTriggerUnit()) + " acquired " + what + " t=" + Cra_Now())
endfunction

function Cra_Effect takes nothing returns nothing
    call Preload("PROBE " + Cra_Name(GetTriggerUnit()) + " effect " + GetObjectName(GetSpellAbilityId()) + " t=" + Cra_Now() + " x=" + Cra_X(GetTriggerUnit()))
endfunction

// Every 0.1 s: order changes; the wound at 1 s; x every 0.5 s from 1 s to 9 s.
function Cra_Tick takes nothing returns nothing
    local integer i = 0
    local integer order
    set cra_ticks = cra_ticks + 1
    loop
        exitwhen i > 1
        set order = GetUnitCurrentOrder(cra_caster[i])
        if order != cra_order[i] then
            set cra_order[i] = order
            call Preload("PROBE " + Cra_Name(cra_caster[i]) + " order " + I2S(order) + " t=" + Cra_Now())
        endif
        if cra_ticks == 10 then
            call SetWidgetLife(cra_side[i], GetUnitState(cra_side[i], UNIT_STATE_MAX_LIFE) - 20.0)
        endif
        if cra_ticks >= 10 and cra_ticks <= 90 and ModuloInteger(cra_ticks, 5) == 0 then
            call Preload("PROBE " + Cra_Name(cra_caster[i]) + " x=" + Cra_X(cra_caster[i]) + " t=" + Cra_Now())
        endif
        set i = i + 1
    endloop
    if cra_ticks == 90 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("cast-resume-auto.txt")
    endif
endfunction

function Cra_Go takes nothing returns nothing
    call TimerStart(cra_clock, 1000.0, false, null)
    call Preload("PROBE A attack-ordered " + I2S(IntegerTertiaryOp(IssueTargetOrder(cra_caster[0], "attack", cra_far), 1, 0)))
    call Preload("PROBE B attack-move-ordered " + I2S(IntegerTertiaryOp(IssuePointOrder(cra_caster[1], "attack", -2200.0, -2480.0), 1, 0)))
    call TimerStart(CreateTimer(), 0.1, true, function Cra_Tick)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger acquired = CreateTrigger()
    local trigger effect = CreateTrigger()
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    set cra_clock = CreateTimer()
    set cra_caster[0] = CreateUnit(Player(0), 'hmpr', -3700.0, -2880.0, 0.0)
    set cra_caster[1] = CreateUnit(Player(0), 'hmpr', -3700.0, -2480.0, 0.0)
    set cra_far = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', -2200.0, -2880.0, 180.0)
    set cra_side[0] = CreateUnit(Player(0), 'hfoo', -3450.0, -3030.0, 90.0)
    set cra_side[1] = CreateUnit(Player(0), 'hfoo', -3450.0, -2330.0, 270.0)
    call PauseUnit(cra_far, true)
    call PauseUnit(cra_side[0], true)
    call PauseUnit(cra_side[1], true)
    loop
        exitwhen i > 1
        call SetUnitState(cra_caster[i], UNIT_STATE_MANA, GetUnitState(cra_caster[i], UNIT_STATE_MAX_MANA))
        call Preload("PROBE " + Cra_Name(cra_caster[i]) + " healon " + I2S(IntegerTertiaryOp(IssueImmediateOrder(cra_caster[i], "healon"), 1, 0)))
        call TriggerRegisterUnitEvent(acquired, cra_caster[i], EVENT_UNIT_ACQUIRED_TARGET)
        call TriggerRegisterUnitEvent(effect, cra_caster[i], EVENT_UNIT_SPELL_EFFECT)
        set cra_order[i] = 0
        set i = i + 1
    endloop
    call TriggerAddAction(acquired, function Cra_Acquired)
    call TriggerAddAction(effect, function Cra_Effect)
    call TimerStart(CreateTimer(), 1.0, false, function Cra_Go)
endfunction

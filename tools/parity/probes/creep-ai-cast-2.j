// PROBE (issue #1247): what clock a creep caster's own cast follows. creep-ai-cast.j had every Slow and Curse at 3.02 s
// of game time, whenever the Footman came; this one makes each caster and its Footman (350 east, player 0) at its own
// time, so a beat counted from the caster's creation, a beat of the game clock and a delay after acquisition give
// different times:
//   NAME   caster  made at  Footman at (s)
//   a      nkog    0.0      1.0
//   b      nkog    0.0      3.6
//   c      nkog    0.0      5.2
//   d      nkog    0.3      1.0
//   e      nkog    1.1      1.3
//   f      nsts    0.0      3.6
//   g      nsts    0.4      1.0
//   h      nsts    0.0      7.0
//   i      nkog    0.0      2.0
// Logged with T the game time in hundredths of a second: "NAME made T" (caster), "NAME foe T", "NAME acq T"
// (ACQUIRED_TARGET), "NAME swing T" (the caster's swing starts: its Footman's EVENT_PLAYER_UNIT_ATTACKED), "NAME order ID T" (issued target order) and "NAME cast ID T" (SPELL_CHANNEL), until 12 s.
// Noon held and no fog: creeps sleep at night and do not acquire.
// Run: tools/oww.py parity tools/parity/probes/creep-ai-cast-2.j --record
// globals
//     unit array cc_unit
//     unit array cc_foe
//     string array cc_name
//     integer array cc_type
//     real array cc_at
//     real array cc_fat
//     integer cc_count = 0
//     trigger cc_acq = null
//     timer cc_clock = null
// endglobals

function Cc_Index takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= cc_count
        if cc_unit[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function Cc_Log takes integer i, string s returns nothing
    call Preload("PROBE " + cc_name[i] + " " + s + " " + I2S(R2I(TimerGetElapsed(cc_clock) * 100.0 + 0.5)))
endfunction

function Cc_OnAcq takes nothing returns nothing
    local integer i = Cc_Index(GetTriggerUnit())
    if i >= 0 then
        call Cc_Log(i, "acq")
    endif
endfunction

function Cc_OnOrder takes nothing returns nothing
    local integer i = Cc_Index(GetTriggerUnit())
    if i >= 0 then
        call Cc_Log(i, "order " + I2S(GetIssuedOrderId()))
    endif
endfunction

function Cc_OnAttacked takes nothing returns nothing
    local integer i = Cc_Index(GetAttacker())
    if i >= 0 then
        call Cc_Log(i, "swing")
    endif
endfunction

function Cc_OnCast takes nothing returns nothing
    local integer i = Cc_Index(GetTriggerUnit())
    if i >= 0 then
        call Cc_Log(i, "cast " + I2S(GetSpellAbilityId()))
    endif
endfunction

// Slot i of the nine slots that stood clear on (4)LostTemple: row y=-1200 columns 0, 2, 3, 4, row y=-2900 columns 0-4.
function Cc_X takes integer i returns real
    if i == 0 then
        return -3700.0
    elseif i < 4 then
        return -3700.0 + 1100.0 * (i + 1)
    endif
    return -3700.0 + 1100.0 * (i - 4)
endfunction

function Cc_Y takes integer i returns real
    if i < 4 then
        return -1200.0
    endif
    return -2900.0
endfunction

function Cc_Tick takes nothing returns nothing
    local real now = TimerGetElapsed(cc_clock)
    local integer i = 0
    loop
        exitwhen i >= cc_count
        if cc_unit[i] == null and now >= cc_at[i] - 0.001 then
            set cc_unit[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), cc_type[i], Cc_X(i), Cc_Y(i), 0.0)
            call TriggerRegisterUnitEvent(cc_acq, cc_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
            call Cc_Log(i, "made")
        endif
        if cc_foe[i] == null and now >= cc_fat[i] - 0.001 then
            set cc_foe[i] = CreateUnit(Player(0), 'hfoo', Cc_X(i) + 350.0, Cc_Y(i), 180.0)
            call Cc_Log(i, "foe")
        endif
        set i = i + 1
    endloop
    if now >= 12.0 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("creep-ai-cast-2.txt")
    endif
endfunction

function Cc_Case takes string name, integer id, real at, real fat returns nothing
    set cc_name[cc_count] = name
    set cc_type[cc_count] = id
    set cc_at[cc_count] = at
    set cc_fat[cc_count] = fat
    set cc_unit[cc_count] = null
    set cc_foe[cc_count] = null
    set cc_count = cc_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    local trigger o = CreateTrigger()
    local trigger c = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set cc_clock = CreateTimer()
    call TimerStart(cc_clock, 1000.0, false, null)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    set cc_acq = CreateTrigger()
    call TriggerAddAction(cc_acq, function Cc_OnAcq)
    call Cc_Case("a", 'nkog', 0.0, 1.0)
    call Cc_Case("b", 'nkog', 0.0, 3.6)
    call Cc_Case("c", 'nkog', 0.0, 5.2)
    call Cc_Case("d", 'nkog', 0.3, 1.0)
    call Cc_Case("e", 'nkog', 1.1, 1.3)
    call Cc_Case("f", 'nsts', 0.0, 3.6)
    call Cc_Case("g", 'nsts', 0.4, 1.0)
    call Cc_Case("h", 'nsts', 0.0, 7.0)
    call Cc_Case("i", 'nkog', 0.0, 2.0)
    call TriggerRegisterPlayerUnitEvent(o, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(o, function Cc_OnOrder)
    call TriggerRegisterPlayerUnitEvent(c, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerAddAction(c, function Cc_OnCast)
    set c = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(c, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(c, function Cc_OnAttacked)
    call TimerStart(CreateTimer(), 0.01, true, function Cc_Tick)
endfunction

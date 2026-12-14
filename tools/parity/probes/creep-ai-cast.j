// PROBE (issue #1247): how long after a creep caster acquires a foe does it cast its own (non-autocast) spell? One
// Neutral Hostile caster per case, made at 0; a Footman of player 0 is made 350 east of it at 1 s + PHASE so the
// caster's 0.5 s acquisition scan falls at a different moment after each Footman's creation:
//   geoN   Kobold Geomancer (Slow, Abolish Magic)
//   stsN   Satyr Shadowdancer (Curse)
//   hagN   nhrh (Curse, Sleep)
// N = 0, 1, 2 for PHASE 0, 0.17 and 0.34 s. Logged per case, T in hundredths of a second since its Footman was made:
// "NAME acq T" at the caster's ACQUIRED_TARGET, "NAME order ID T" at each of its issued target orders and
// "NAME cast ID T" at its SPELL_CHANNEL (ID the ability), until 6 s after the last Footman.
// Run: tools/parity/probes/creep-ai-cast.j with tools/oww.py parity --record
// globals
//     unit array cc_unit
//     unit array cc_foe
//     string array cc_name
//     real array cc_phase
//     real array cc_made
//     integer cc_count = 0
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

function Cc_Time takes integer i returns string
    return I2S(R2I((TimerGetElapsed(cc_clock) - cc_made[i]) * 100.0 + 0.5))
endfunction

function Cc_OnAcq takes nothing returns nothing
    local integer i = Cc_Index(GetTriggerUnit())
    if i >= 0 and cc_made[i] > 0.0 then
        call Preload("PROBE " + cc_name[i] + " acq " + Cc_Time(i))
    endif
endfunction

function Cc_OnOrder takes nothing returns nothing
    local integer i = Cc_Index(GetTriggerUnit())
    if i >= 0 and cc_made[i] > 0.0 then
        call Preload("PROBE " + cc_name[i] + " order " + I2S(GetIssuedOrderId()) + " " + Cc_Time(i))
    endif
endfunction

function Cc_OnCast takes nothing returns nothing
    local integer i = Cc_Index(GetTriggerUnit())
    if i >= 0 and cc_made[i] > 0.0 then
        call Preload("PROBE " + cc_name[i] + " cast " + I2S(GetSpellAbilityId()) + " " + Cc_Time(i))
    endif
endfunction

function Cc_Make takes integer i returns nothing
    set cc_foe[i] = CreateUnit(Player(0), 'hfoo', GetUnitX(cc_unit[i]) + 350.0, GetUnitY(cc_unit[i]), 180.0)
    set cc_made[i] = TimerGetElapsed(cc_clock)
endfunction

function Cc_Tick takes nothing returns nothing
    local real now = TimerGetElapsed(cc_clock)
    local integer i = 0
    loop
        exitwhen i >= cc_count
        if cc_made[i] == 0.0 and now >= 1.0 + cc_phase[i] - 0.001 then
            call Cc_Make(i)
        endif
        set i = i + 1
    endloop
    if now >= 7.5 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("creep-ai-cast.txt")
    endif
endfunction

// Slot k of the nine follow-stop.j slots that stood clear on (4)LostTemple.
function Cc_Case takes string name, integer id, real phase returns nothing
    local integer i = cc_count
    local integer col = i
    local real y = -1200.0
    local trigger a
    if i > 0 and i < 4 then
        set col = i + 1
    endif
    if i >= 4 then
        set col = i - 4
        set y = -2900.0
    endif
    set cc_name[i] = name
    set cc_phase[i] = phase
    set cc_made[i] = 0.0
    set cc_unit[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), id, -3700.0 + 1100.0 * col, y, 0.0)
    set a = CreateTrigger()
    call TriggerRegisterUnitEvent(a, cc_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(a, function Cc_OnAcq)
    set cc_count = cc_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    local trigger o = CreateTrigger()
    local trigger c = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set cc_clock = CreateTimer()
    call TimerStart(cc_clock, 1000.0, false, null)
    // Noon held and no fog: creeps sleep at night and do not acquire (acquire-scan-phase.j does the same).
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    call Cc_Case("geo0", 'nkog', 0.0)
    call Cc_Case("geo1", 'nkog', 0.17)
    call Cc_Case("geo2", 'nkog', 0.34)
    call Cc_Case("sts0", 'nsts', 0.0)
    call Cc_Case("sts1", 'nsts', 0.17)
    call Cc_Case("sts2", 'nsts', 0.34)
    call Cc_Case("hag0", 'nhrh', 0.0)
    call Cc_Case("hag1", 'nhrh', 0.17)
    call Cc_Case("hag2", 'nhrh', 0.34)
    call TriggerRegisterPlayerUnitEvent(o, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(o, function Cc_OnOrder)
    call TriggerRegisterPlayerUnitEvent(c, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerAddAction(c, function Cc_OnCast)
    call TimerStart(CreateTimer(), 0.01, true, function Cc_Tick)
endfunction

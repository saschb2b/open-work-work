// PROBE (issue #1247): when a creep nhrh (Curse, Sleep) casts its Sleep, a spell it has no autocast for. In
// creep-ai-cast.j one hag slept its lone Footman 1.37 s after acquiring it and two never did. Each hag is made at 0
// (Neutral Hostile) with a Footman of player 0 350 east made at its own time, so a rule on acquisition, on a hit taken
// or on the Footman's first swing gives different times:
//   NAME   Footman at (s)
//   a      1.0
//   b      1.17
//   c      1.34
//   d      1.5
//   e      2.0
//   f      2.5
//   g      3.0
//   h      4.0
//   i      1.17
// Logged with T the game time in hundredths of a second: "NAME made T", "NAME foe T", "NAME acq T" (hag's
// ACQUIRED_TARGET), "NAME facq T" (Footman's ACQUIRED_TARGET), "NAME swing T" (hag's swing starts), "NAME fswing T"
// (Footman's swing starts), "NAME hit L T" (hag damaged, L its life after), "NAME order ID T" (hag's target or no-target
// order), "NAME cast ID T" (SPELL_CHANNEL), "NAME mana M T" with each order, until 15 s.
// Noon held and no fog: creeps sleep at night and do not acquire. The hag flies, so a Footman cannot attack it; the
// map's own camps stay, and the Footmen that fought ("facq", "fswing") fought those creeps. In 1.29.2 only hags beside
// such a fight slept (creep-sleep-support.j takes that apart).
// Run: tools/oww.py parity tools/parity/probes/creep-sleep-ai.j --record
// globals
//     unit array cs_unit
//     unit array cs_foe
//     string array cs_name
//     real array cs_fat
//     integer cs_count = 0
//     trigger cs_ev = null
//     timer cs_clock = null
// endglobals

function Cs_Index takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= cs_count
        if cs_unit[i] == u or cs_foe[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function Cs_Log takes integer i, string s returns nothing
    call Preload("PROBE " + cs_name[i] + " " + s + " " + I2S(R2I(TimerGetElapsed(cs_clock) * 100.0 + 0.5)))
endfunction

function Cs_OnAcq takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local integer i = Cs_Index(u)
    if i >= 0 and u == cs_unit[i] then
        call Cs_Log(i, "acq")
    elseif i >= 0 then
        call Cs_Log(i, "facq")
    endif
    set u = null
endfunction

function Cs_OnDamaged takes nothing returns nothing
    local integer i = Cs_Index(GetTriggerUnit())
    if i >= 0 then
        call Cs_Log(i, "hit " + I2S(R2I(GetWidgetLife(cs_unit[i]) - GetEventDamage() + 0.5)))
    endif
endfunction

function Cs_OnOrder takes nothing returns nothing
    local integer i = Cs_Index(GetTriggerUnit())
    if i >= 0 and GetTriggerUnit() == cs_unit[i] then
        call Cs_Log(i, "order " + I2S(GetIssuedOrderId()))
        call Cs_Log(i, "mana " + I2S(R2I(GetUnitState(cs_unit[i], UNIT_STATE_MANA) + 0.5)))
    endif
endfunction

function Cs_OnAttacked takes nothing returns nothing
    local unit a = GetAttacker()
    local integer i = Cs_Index(a)
    if i >= 0 and a == cs_unit[i] then
        call Cs_Log(i, "swing")
    elseif i >= 0 then
        call Cs_Log(i, "fswing")
    endif
    set a = null
endfunction

function Cs_OnCast takes nothing returns nothing
    local integer i = Cs_Index(GetTriggerUnit())
    if i >= 0 then
        call Cs_Log(i, "cast " + I2S(GetSpellAbilityId()))
    endif
endfunction

// Slot i of the nine slots that stood clear on (4)LostTemple: row y=-1200 columns 0, 2, 3, 4, row y=-2900 columns 0-4.
function Cs_X takes integer i returns real
    if i == 0 then
        return -3700.0
    elseif i < 4 then
        return -3700.0 + 1100.0 * (i + 1)
    endif
    return -3700.0 + 1100.0 * (i - 4)
endfunction

function Cs_Y takes integer i returns real
    if i < 4 then
        return -1200.0
    endif
    return -2900.0
endfunction

function Cs_Tick takes nothing returns nothing
    local real now = TimerGetElapsed(cs_clock)
    local integer i = 0
    loop
        exitwhen i >= cs_count
        if cs_unit[i] == null then
            set cs_unit[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nhrh', Cs_X(i), Cs_Y(i), 0.0)
            call TriggerRegisterUnitEvent(cs_ev, cs_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
            call TriggerRegisterUnitEvent(cs_ev, cs_unit[i], EVENT_UNIT_DAMAGED)
            call Cs_Log(i, "made")
        endif
        if cs_foe[i] == null and now >= cs_fat[i] - 0.001 then
            set cs_foe[i] = CreateUnit(Player(0), 'hfoo', Cs_X(i) + 350.0, Cs_Y(i), 180.0)
            call TriggerRegisterUnitEvent(cs_ev, cs_foe[i], EVENT_UNIT_ACQUIRED_TARGET)
            call Cs_Log(i, "foe")
        endif
        set i = i + 1
    endloop
    if now >= 15.0 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("creep-sleep-ai.txt")
    endif
endfunction

function Cs_Event takes nothing returns nothing
    if GetTriggerEventId() == EVENT_UNIT_DAMAGED then
        call Cs_OnDamaged()
    else
        call Cs_OnAcq()
    endif
endfunction

function Cs_Case takes string name, real fat returns nothing
    set cs_name[cs_count] = name
    set cs_fat[cs_count] = fat
    set cs_unit[cs_count] = null
    set cs_foe[cs_count] = null
    set cs_count = cs_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t
    call PreloadGenClear()
    call PreloadGenStart()
    set cs_clock = CreateTimer()
    call TimerStart(cs_clock, 1000.0, false, null)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    set cs_ev = CreateTrigger()
    call TriggerAddAction(cs_ev, function Cs_Event)
    call Cs_Case("a", 1.0)
    call Cs_Case("b", 1.17)
    call Cs_Case("c", 1.34)
    call Cs_Case("d", 1.5)
    call Cs_Case("e", 2.0)
    call Cs_Case("f", 2.5)
    call Cs_Case("g", 3.0)
    call Cs_Case("h", 4.0)
    call Cs_Case("i", 1.17)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function Cs_OnOrder)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerAddAction(t, function Cs_OnCast)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function Cs_OnAttacked)
    call TimerStart(CreateTimer(), 0.01, true, function Cs_Tick)
endfunction

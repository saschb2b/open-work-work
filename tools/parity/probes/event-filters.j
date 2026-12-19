// PROBE (sweep of #3072): the filters of the other event registrations in 1.29.2. Each case has its own unit and raises
// one thing. Logged in order:
//   f     a filter ran: its registration, GetFilterUnit, GetTriggerUnit, GetTriggerEventId and what it answers
//   c, a  the condition and the action of that registration's trigger
//   back  the native that raised it returned
// Registrations: "pass" and "fail" are TriggerRegisterPlayerUnitEvent with a filter that answers so, "plain" the same
// without one, registered between them. "upass" and "ufail" are TriggerRegisterFilterUnitEvent.
// Run: tools/oww.py parity event-filters --ensure --timeout 90
//
// globals
//     integer evf_case = -1
//     unit evf_a = null
//     unit evf_b = null
//     timer evf_step = null
// endglobals

function Evf_Name takes unit u returns string
    if u == null then
        return "none"
    endif
    return UnitId2String(GetUnitTypeId(u))
endfunction

function Evf_Log takes string s returns nothing
    call Preload("PROBE " + s + " filter=" + Evf_Name(GetFilterUnit()) + " trig=" + Evf_Name(GetTriggerUnit()) + " event=" + I2S(GetHandleId(GetTriggerEventId())))
endfunction

function Evf_FPass takes nothing returns boolean
    call Evf_Log("f pass")
    return true
endfunction

function Evf_FFail takes nothing returns boolean
    call Evf_Log("f fail")
    return false
endfunction

function Evf_FUPass takes nothing returns boolean
    call Evf_Log("f upass")
    return true
endfunction

function Evf_FUFail takes nothing returns boolean
    call Evf_Log("f ufail")
    return false
endfunction

function Evf_CPass takes nothing returns boolean
    call Evf_Log("c pass")
    return true
endfunction

function Evf_CPlain takes nothing returns boolean
    call Evf_Log("c plain")
    return true
endfunction

function Evf_CFail takes nothing returns boolean
    call Evf_Log("c fail")
    return true
endfunction

function Evf_CUPass takes nothing returns boolean
    call Evf_Log("c upass")
    return true
endfunction

function Evf_CUFail takes nothing returns boolean
    call Evf_Log("c ufail")
    return true
endfunction

function Evf_APass takes nothing returns nothing
    call Evf_Log("a pass")
endfunction

function Evf_APlain takes nothing returns nothing
    call Evf_Log("a plain")
endfunction

function Evf_AFail takes nothing returns nothing
    call Evf_Log("a fail")
endfunction

function Evf_AUPass takes nothing returns nothing
    call Evf_Log("a upass")
endfunction

function Evf_AUFail takes nothing returns nothing
    call Evf_Log("a ufail")
endfunction

function Evf_Player takes playerunitevent e, code f, code c, code a returns nothing
    local trigger t = CreateTrigger()
    if f == null then
        call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    else
        call TriggerRegisterPlayerUnitEvent(t, Player(0), e, Filter(f))
    endif
    call TriggerAddCondition(t, Condition(c))
    call TriggerAddAction(t, a)
    set t = null
endfunction

function Evf_Unit takes unit u, unitevent e, code f, code c, code a returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterFilterUnitEvent(t, u, e, Filter(f))
    call TriggerAddCondition(t, Condition(c))
    call TriggerAddAction(t, a)
    set t = null
endfunction

function Evf_All takes playerunitevent e returns nothing
    call Evf_Player(e, function Evf_FPass, function Evf_CPass, function Evf_APass)
    call Evf_Player(e, null, function Evf_CPlain, function Evf_APlain)
    call Evf_Player(e, function Evf_FFail, function Evf_CFail, function Evf_AFail)
endfunction

function Evf_Both takes unit u, unitevent e returns nothing
    call Evf_Unit(u, e, function Evf_FUPass, function Evf_CUPass, function Evf_AUPass)
    call Evf_Unit(u, e, function Evf_FUFail, function Evf_CUFail, function Evf_AUFail)
endfunction

function Evf_Title takes integer i returns string
    if i == 0 then
        return "order"
    elseif i == 1 then
        return "death"
    elseif i == 2 then
        return "summon"
    elseif i == 3 then
        return "damage"
    elseif i == 4 then
        return "acquired"
    elseif i == 5 then
        return "targetrange"
    endif
    return "spell"
endfunction

function Evf_Case takes nothing returns nothing
    call Preload("PROBE case " + I2S(evf_case) + " " + Evf_Title(evf_case))
    if evf_case == 0 then
        call Evf_Both(evf_a, EVENT_UNIT_ISSUED_ORDER)
        call IssueImmediateOrder(evf_a, "holdposition")
        call Preload("PROBE back")
    elseif evf_case == 1 then
        call Evf_Both(evf_a, EVENT_UNIT_DEATH)
        call KillUnit(evf_a)
        call Preload("PROBE back")
    elseif evf_case == 2 then
        call Evf_Both(evf_a, EVENT_UNIT_SUMMON)
        call IssueImmediateOrder(evf_a, "waterelemental")
        call Preload("PROBE back")
    elseif evf_case == 3 then
        call Evf_Both(evf_a, EVENT_UNIT_DAMAGED)
        call UnitDamageTarget(evf_b, evf_a, 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
        call Preload("PROBE back")
    elseif evf_case == 4 then
        call Evf_Both(evf_a, EVENT_UNIT_ACQUIRED_TARGET)
        call SetUnitPosition(evf_b, GetUnitX(evf_a) + 200.0, GetUnitY(evf_a))
        call Preload("PROBE back")
    elseif evf_case == 5 then
        call Evf_Both(evf_a, EVENT_UNIT_TARGET_IN_RANGE)
        call SetUnitPosition(evf_b, GetUnitX(evf_a) + 200.0, GetUnitY(evf_a))
        call Preload("PROBE back")
    else
        call Evf_Both(evf_a, EVENT_UNIT_SPELL_EFFECT)
        call IssueImmediateOrder(evf_a, "divineshield")
        call Preload("PROBE back")
    endif
endfunction

function Evf_Next takes nothing returns nothing
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    if evf_case >= 0 then
        call RemoveUnit(evf_a)
        call RemoveUnit(evf_b)
    endif
    set evf_case = evf_case + 1
    if evf_case > 6 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("eventfilters.txt")
        return
    endif
    set evf_b = null
    if evf_case == 2 then
        set evf_a = CreateUnit(Player(0), 'Hamg', x, y, 0.0)
        call SelectHeroSkill(evf_a, 'AHwe')
    elseif evf_case == 6 then
        set evf_a = CreateUnit(Player(0), 'Hpal', x, y, 0.0)
        call SelectHeroSkill(evf_a, 'AHds')
    else
        set evf_a = CreateUnit(Player(0), 'hfoo', x, y, 0.0)
    endif
    if evf_case >= 3 and evf_case <= 5 then
        set evf_b = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ogru', x + 1800.0, y, 180.0)
        call PauseUnit(evf_b, true)
    endif
    call TimerStart(CreateTimer(), 0.5, false, function Evf_Case)
    call TimerStart(evf_step, 4.0, false, function Evf_Next)
endfunction

function Evf_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Evf_RemoveOne)
    call DestroyGroup(g)
    set evf_step = CreateTimer()
    call Evf_All(EVENT_PLAYER_UNIT_ISSUED_ORDER)
    call Evf_All(EVENT_PLAYER_UNIT_DEATH)
    call Evf_All(EVENT_PLAYER_UNIT_SUMMON)
    call Evf_All(EVENT_PLAYER_UNIT_SPELL_EFFECT)
    call Evf_Next()
    set g = null
endfunction

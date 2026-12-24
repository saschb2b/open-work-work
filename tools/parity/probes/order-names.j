// PROBE (#3261, #3098): the string and the id a script's order takes for spells whose profile names no Order, and what an
// arrow's target order does on a unit that strikes in melee.
// One Sorceress of 1000 mana per row gets the ability; every name is tried without a target, at a point 200 away and at an
// enemy Footman, an own Footman and itself, each after a stop. Rows "names": the ability, its name, the id 1.29.2 gives for
// it (OrderId) and the name for that id, then the answers in this order: i immediate, p point, e enemy, o own, m itself,
// and the order the unit had right after the first that was taken. "none" is the unit without the ability.
// Rows "arrow": a Footman (melee) with the arrow ability, ordered at a target: the answer, the events (H channel, C cast,
// E effect, N endcast, D damage on the target with its amount), and the target's buff level after 3 s.
// Run: tools/oww.py parity order-names --ensure --timeout 200
//
// globals
//     timer orn_clock = null
//     string array orn_log
//     unit array orn_u
//     unit array orn_t
//     string array orn_name
//     integer array orn_buff
//     integer orn_n = 0
//     integer orn_case = 0
//     integer array orn_abil
//     string array orn_order
//     string array orn_code
//     integer orn_cases = 0
//     unit orn_foe = null
//     unit orn_own = null
//     real orn_x = 0.0
//     real orn_y = 0.0
// endglobals

function ORN_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function ORN_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function ORN_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("order-names.txt")
endfunction

function ORN_Say takes boolean b, string s returns string
    if b then
        return s
    endif
    return "-"
endfunction

function ORN_Case takes integer abil, string raw, string order returns nothing
    set orn_cases = orn_cases + 1
    set orn_abil[orn_cases] = abil
    set orn_code[orn_cases] = raw
    set orn_order[orn_cases] = order
endfunction

function ORN_Try takes integer c returns nothing
    local unit u = CreateUnit(Player(0), 'hsor', orn_x, orn_y, 0.0)
    local string s = "PROBE names " + orn_order[c]
    local integer id = OrderId(orn_order[c])
    local integer got = 0
    local boolean b
    call UnitRemoveAbility(u, 'Aatk')
    set s = s + " " + orn_code[c]
    if orn_abil[c] != 0 then
        set s = s + " " + ORN_B(UnitAddAbility(u, orn_abil[c]))
    endif
    call BlzSetUnitMaxMana(u, 1000)
    call SetUnitState(u, UNIT_STATE_MANA, 1000.0)
    set s = s + " id " + I2S(id) + " " + OrderId2String(id) + " "
    set b = IssueImmediateOrder(u, orn_order[c])
    set s = s + ORN_Say(b, "i")
    if b and got == 0 then
        set got = GetUnitCurrentOrder(u)
    endif
    call IssueImmediateOrder(u, "stop")
    call UnitResetCooldown(u)
    set b = IssuePointOrder(u, orn_order[c], orn_x + 200.0, orn_y)
    set s = s + ORN_Say(b, "p")
    if b and got == 0 then
        set got = GetUnitCurrentOrder(u)
    endif
    call IssueImmediateOrder(u, "stop")
    call UnitResetCooldown(u)
    set b = IssueTargetOrder(u, orn_order[c], orn_foe)
    set s = s + ORN_Say(b, "e")
    if b and got == 0 then
        set got = GetUnitCurrentOrder(u)
    endif
    call IssueImmediateOrder(u, "stop")
    set b = IssueTargetOrder(u, orn_order[c], orn_own)
    set s = s + ORN_Say(b, "o")
    if b and got == 0 then
        set got = GetUnitCurrentOrder(u)
    endif
    call IssueImmediateOrder(u, "stop")
    set b = IssueTargetOrder(u, orn_order[c], u)
    set s = s + ORN_Say(b, "m")
    if b and got == 0 then
        set got = GetUnitCurrentOrder(u)
    endif
    call Preload(s + " order " + I2S(got))
    call RemoveUnit(u)
endfunction

function ORN_Log takes integer i, string what returns nothing
    if i > 0 then
        set orn_log[i] = orn_log[i] + " " + R2SW(TimerGetElapsed(orn_clock), 1, 1) + what
    endif
endfunction
function ORN_H takes nothing returns nothing
    call ORN_Log(GetUnitUserData(GetTriggerUnit()), "H")
endfunction
function ORN_C takes nothing returns nothing
    call ORN_Log(GetUnitUserData(GetTriggerUnit()), "C")
endfunction
function ORN_E takes nothing returns nothing
    call ORN_Log(GetUnitUserData(GetTriggerUnit()), "E")
endfunction
function ORN_N takes nothing returns nothing
    call ORN_Log(GetUnitUserData(GetTriggerUnit()), "N")
endfunction
function ORN_D takes nothing returns nothing
    call ORN_Log(GetUnitUserData(GetTriggerUnit()), "D" + I2S(R2I(GetEventDamage() / 5.0) * 5))
endfunction

function ORN_Hear takes playerunitevent what, code run returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), what, null)
    call TriggerAddAction(t, run)
endfunction

function ORN_Arrow takes string name, integer abil, integer buff, integer owner, real far returns nothing
    local trigger t = CreateTrigger()
    local real y
    set orn_n = orn_n + 1
    set y = orn_y - 500.0 - 250.0 * orn_n
    set orn_u[orn_n] = CreateUnit(Player(0), 'hfoo', orn_x - 900.0, y, 0.0)
    call UnitAddAbility(orn_u[orn_n], abil)
    call BlzSetUnitMaxMana(orn_u[orn_n], 1000)
    call SetUnitState(orn_u[orn_n], UNIT_STATE_MANA, 1000.0)
    set orn_t[orn_n] = CreateUnit(Player(owner), 'hkni', orn_x - 900.0 + far, y, 180.0)
    call UnitRemoveAbility(orn_t[orn_n], 'Aatk')
    call UnitRemoveAbility(orn_t[orn_n], 'Amov')
    call SetUnitUserData(orn_u[orn_n], orn_n)
    call SetUnitUserData(orn_t[orn_n], orn_n)
    call TriggerRegisterUnitEvent(t, orn_t[orn_n], EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function ORN_D)
    set orn_name[orn_n] = name
    set orn_buff[orn_n] = buff
    set orn_log[orn_n] = ""
endfunction

function ORN_Rows takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > orn_n
        call Preload("PROBE arrow " + orn_name[i] + " |" + orn_log[i] + " | buff " + I2S(GetUnitAbilityLevel(orn_t[i], orn_buff[i])) + " order " + I2S(GetUnitCurrentOrder(orn_u[i])))
        set i = i + 1
    endloop
    call ORN_End()
endfunction

function ORN_Arrows takes nothing returns nothing
    call TimerStart(orn_clock, 100.0, false, null)
    set orn_log[1] = " " + ORN_B(IssueTargetOrder(orn_u[1], "poisonarrowstarg", orn_t[1]))
    set orn_log[2] = " " + ORN_B(IssueTargetOrder(orn_u[2], "poisonarrowstarg", orn_t[2]))
    set orn_log[3] = " " + ORN_B(IssueTargetOrder(orn_u[3], "flamingarrowstarg", orn_t[3]))
    set orn_log[4] = " " + ORN_B(IssueTargetOrder(orn_u[4], "coldarrowstarg", orn_t[4]))
    set orn_log[5] = " " + ORN_B(IssueTargetOrder(orn_u[5], "poisonarrowstarg", orn_u[5]))
    call TimerStart(CreateTimer(), 3.0, false, function ORN_Rows)
endfunction

function ORN_Next takes nothing returns nothing
    set orn_case = orn_case + 1
    if orn_case > orn_cases then
        call PauseTimer(GetExpiredTimer())
        call TimerStart(CreateTimer(), 0.5, false, function ORN_Arrows)
        return
    endif
    call ORN_Try(orn_case)
endfunction

function ORN_Both takes integer abil, string raw, string order returns nothing
    call ORN_Case(0, "none", order)
    call ORN_Case(abil, raw, order)
endfunction

function ORN_Run takes nothing returns nothing
    set orn_clock = CreateTimer()
    set orn_x = GetStartLocationX(0)
    set orn_y = GetStartLocationY(0) - 300.0
    call ORN_Hear(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function ORN_H)
    call ORN_Hear(EVENT_PLAYER_UNIT_SPELL_CAST, function ORN_C)
    call ORN_Hear(EVENT_PLAYER_UNIT_SPELL_EFFECT, function ORN_E)
    call ORN_Hear(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function ORN_N)
    set orn_foe = CreateUnit(Player(1), 'hfoo', orn_x + 300.0, orn_y, 180.0)
    call UnitRemoveAbility(orn_foe, 'Aatk')
    call UnitRemoveAbility(orn_foe, 'Amov')
    set orn_own = CreateUnit(Player(0), 'hfoo', orn_x, orn_y + 300.0, 180.0)
    call SetWidgetLife(orn_own, 200.0)
    call ORN_Both('ANrc', "ANrc", "rainofchaos")
    call ORN_Both('ANr3', "ANr3", "rainofchaos")
    call ORN_Both('ANpr', "ANpr", "preservation")
    call ORN_Both('ANsa', "ANsa", "sanctuary")
    call ORN_Both('Ashs', "Ashs", "shadowsight")
    call ORN_Case('Acoa', "Acoa", "coupletarget")
    call ORN_Case('Acoh', "Acoh", "coupletarget")
    call ORN_Both('Adch', "Adch", "disenchant")
    call ORN_Case('Ache', "Ache", "disenchant")
    call ORN_Case('Adcn', "Adcn", "disenchant")
    call ORN_Both('AHdr', "AHdr", "drain")
    call ORN_Case('ACdr', "ACdr", "drain")
    call ORN_Case('ACsm', "ACsm", "drain")
    call ORN_Case('AHdr', "AHdr", "siphonmana")
    call ORN_Case('ANdr', "ANdr", "drain")
    call ORN_Case('Asod', "Asod", "animatedead")
    call ORN_Case('Asod', "Asod", "raisedead")
    call ORN_Case('Assp', "Assp", "spawn")
    call ORN_Case('ANfd', "ANfd", "fingerofdeath")
    call ORN_Arrow("poison at an enemy", 'AEpa', 'BEpa', 1, 90.0)
    call ORN_Arrow("poison at a unit of one's own", 'AEpa', 'BEpa', 0, 90.0)
    call ORN_Arrow("fire at an enemy 400 off", 'AHfa', 'BHfa', 1, 400.0)
    call ORN_Arrow("cold at an enemy", 'AHca', 'BHca', 1, 90.0)
    call ORN_Arrow("poison at itself", 'AEpa', 'BEpa', 1, 90.0)
    call TimerStart(CreateTimer(), 0.1, true, function ORN_Next)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function ORN_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function ORN_Run)
endfunction

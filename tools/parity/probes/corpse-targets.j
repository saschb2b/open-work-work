// PROBE (#3292): which unit the events of a spell name that picks a corpse by itself, and when it begins.
// Each caster of Player 0 stands 150 from a Footman's corpse (a) with a Grunt's (b) 300 further. Rows: the case, the order's
// answer, then per event (H channel, C cast, E effect, F finish, N endcast) the seconds since the order and what
// GetSpellTargetUnit names: me, a, b, null or another; for the first and the last event also the spell's point from the
// caster and the current order.
// Run: tools/oww.py parity corpse-targets --ensure --timeout 200
//
// globals
//     timer cpt_clock = null
//     unit array cpt_u
//     unit array cpt_a
//     unit array cpt_b
//     item array cpt_item
//     string array cpt_name
//     string array cpt_log
//     integer cpt_n = 0
// endglobals

function CPT_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function CPT_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function CPT_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("corpse-targets.txt")
endfunction

function CPT_Who takes integer i, unit u returns string
    if u == null then
        return "null"
    elseif u == cpt_u[i] then
        return "me"
    elseif u == cpt_a[i] then
        return "a"
    elseif u == cpt_b[i] then
        return "b"
    endif
    return UnitId2String(GetUnitTypeId(u))
endfunction

function CPT_Log takes string what, boolean more returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if i > 0 then
        set cpt_log[i] = cpt_log[i] + " " + R2SW(TimerGetElapsed(cpt_clock), 1, 2) + what + "=" + CPT_Who(i, GetSpellTargetUnit())
        if more then
            set cpt_log[i] = cpt_log[i] + "(" + R2SW(GetSpellTargetX() - GetUnitX(cpt_u[i]), 1, 0) + "," + R2SW(GetSpellTargetY() - GetUnitY(cpt_u[i]), 1, 0) + ")o" + I2S(GetUnitCurrentOrder(cpt_u[i]))
        endif
    endif
endfunction

function CPT_H takes nothing returns nothing
    call CPT_Log("H", true)
endfunction
function CPT_C takes nothing returns nothing
    call CPT_Log("C", false)
endfunction
function CPT_E takes nothing returns nothing
    call CPT_Log("E", false)
endfunction
function CPT_F takes nothing returns nothing
    call CPT_Log("F", false)
endfunction
function CPT_N takes nothing returns nothing
    call CPT_Log("N", true)
endfunction

function CPT_Hear takes playerunitevent what, code run returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), what, null)
    call TriggerAddAction(t, run)
endfunction

function CPT_Put takes string name, integer id, integer abil returns nothing
    local real x
    local real y
    set cpt_n = cpt_n + 1
    set x = GetStartLocationX(0) - 1500.0 + 1000.0 * ModuloInteger(cpt_n, 3)
    set y = GetStartLocationY(0) - 200.0 - 700.0 * (cpt_n / 3)
    set cpt_u[cpt_n] = CreateUnit(Player(0), id, x, y, 0.0)
    call UnitRemoveAbility(cpt_u[cpt_n], 'Aatk')
    if IsUnitType(cpt_u[cpt_n], UNIT_TYPE_HERO) then
        call SetHeroLevel(cpt_u[cpt_n], 6, false)
        call SelectHeroSkill(cpt_u[cpt_n], abil)
    elseif abil == 'item' then
        call UnitAddAbility(cpt_u[cpt_n], 'AInv')
        set cpt_item[cpt_n] = UnitAddItemById(cpt_u[cpt_n], 'rnec')
    elseif abil != 0 then
        call UnitAddAbility(cpt_u[cpt_n], abil)
    endif
    call BlzSetUnitMaxMana(cpt_u[cpt_n], 1000)
    call SetUnitState(cpt_u[cpt_n], UNIT_STATE_MANA, 1000.0)
    call SetWidgetLife(cpt_u[cpt_n], 100.0)
    set cpt_a[cpt_n] = CreateUnit(Player(1), 'hfoo', x + 150.0, y, 180.0)
    set cpt_b[cpt_n] = CreateUnit(Player(1), 'ogru', x + 450.0, y, 180.0)
    call KillUnit(cpt_a[cpt_n])
    call KillUnit(cpt_b[cpt_n])
    call SetUnitUserData(cpt_u[cpt_n], cpt_n)
    set cpt_name[cpt_n] = name
    set cpt_log[cpt_n] = ""
endfunction

function CPT_Rows takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > cpt_n
        call Preload("PROBE " + cpt_name[i] + " |" + cpt_log[i])
        set i = i + 1
    endloop
    call CPT_End()
endfunction

function CPT_Stop takes nothing returns nothing
    call IssueImmediateOrder(cpt_u[2], "stop")
endfunction

function CPT_Go takes nothing returns nothing
    call TimerStart(cpt_clock, 100.0, false, null)
    set cpt_log[1] = " " + CPT_B(IssueImmediateOrder(cpt_u[1], "raisedeadon"))
    set cpt_log[2] = " " + CPT_B(IssueImmediateOrder(cpt_u[2], "cannibalize"))
    set cpt_log[3] = " " + CPT_B(IssueImmediateOrder(cpt_u[3], "cannibalize"))
    set cpt_log[4] = " " + CPT_B(UnitUseItem(cpt_u[4], cpt_item[4]))
    set cpt_log[5] = " " + CPT_B(IssueImmediateOrder(cpt_u[5], "carrionscarabson"))
    set cpt_log[6] = " " + CPT_B(IssueImmediateOrder(cpt_u[6], "resurrection"))
    set cpt_log[7] = " " + CPT_B(IssueImmediateOrder(cpt_u[7], "animatedead"))
    set cpt_log[8] = " " + CPT_B(IssueImmediateOrder(cpt_u[8], "raisedead")) + CPT_B(IssueImmediateOrder(cpt_u[8], "instant"))
    call TimerStart(CreateTimer(), 4.0, false, function CPT_Stop)
    call TimerStart(CreateTimer(), 9.0, false, function CPT_Rows)
endfunction

function CPT_Run takes nothing returns nothing
    set cpt_clock = CreateTimer()
    call CPT_Hear(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function CPT_H)
    call CPT_Hear(EVENT_PLAYER_UNIT_SPELL_CAST, function CPT_C)
    call CPT_Hear(EVENT_PLAYER_UNIT_SPELL_EFFECT, function CPT_E)
    call CPT_Hear(EVENT_PLAYER_UNIT_SPELL_FINISH, function CPT_F)
    call CPT_Hear(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function CPT_N)
    call CPT_Put("raise dead", 'unec', 0)
    call CPT_Put("cannibalize, stopped", 'uabo', 'Acan')
    call CPT_Put("cannibalize", 'hfoo', 'Acan')
    call CPT_Put("rod of necromancy", 'hfoo', 'item')
    call CPT_Put("carrion beetles", 'Ucrl', 'AUcb')
    call CPT_Put("resurrection", 'Hpal', 'AHre')
    call CPT_Put("animate dead", 'Udea', 'AUan')
    call CPT_Put("raise dead by name", 'hfoo', 'Arai')
    call TimerStart(CreateTimer(), 4.0, false, function CPT_Go)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function CPT_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function CPT_Run)
endfunction

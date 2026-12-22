// PROBE (#3346): how soon after UnitResetCooldown an order for the spell is taken. own-buff-recast.j saw one in the same
// moment refused. Each unit casts at 1 s; from 3 s its cooldown is reset and the spell ordered again after a delay.
// Spells: stomp (Awrs, no target), roar (Aroa), slow (ACsw, a unit), silence (ACsi, a point). Ways: reset
// (UnitResetCooldown), end (BlzEndUnitAbilityCooldown), swap (UnitRemoveAbility and UnitAddAbility), and a Potion of Mana.
// Rows: the spell, the way and the delay ("same" is in the same function, "zero" a timer of 0 s), the first order's answer,
// the second order's, the cooldown left in the moment of the reset, then the effects the second order had by 2 s later.
// Run: tools/oww.py parity cooldown-moment --ensure --timeout 200
//
// globals
//     timer cdm_clock = null
//     unit array cdm_u
//     unit array cdm_foe
//     item array cdm_item
//     string array cdm_name
//     string array cdm_way
//     integer array cdm_abil
//     real array cdm_delay
//     real array cdm_left
//     boolean array cdm_first
//     boolean array cdm_said
//     integer array cdm_effects
//     integer cdm_n = 0
//     integer cdm_next = 0
//     hashtable cdm_table = null
// endglobals

function CDM_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function CDM_Effect takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if i > 0 then
        set cdm_effects[i] = cdm_effects[i] + 1
    endif
endfunction

function CDM_Order takes integer i returns boolean
    call SetUnitState(cdm_u[i], UNIT_STATE_MANA, 1000.0)
    if cdm_abil[i] == 'Awrs' then
        return IssueImmediateOrder(cdm_u[i], "stomp")
    elseif cdm_abil[i] == 'Aroa' then
        return IssueImmediateOrder(cdm_u[i], "roar")
    elseif cdm_abil[i] == 'ACsw' then
        return IssueTargetOrder(cdm_u[i], "slow", cdm_foe[i])
    elseif cdm_abil[i] == 'ACsi' then
        return IssuePointOrder(cdm_u[i], "silence", GetUnitX(cdm_foe[i]), GetUnitY(cdm_foe[i]))
    endif
    return UnitUseItem(cdm_u[i], cdm_item[i])
endfunction

function CDM_Unit takes integer abil, string name, string way, real delay returns nothing
    local real x
    local real y
    set cdm_n = cdm_n + 1
    set x = GetStartLocationX(0) - 1000.0 + 200.0 * ModuloInteger(cdm_n, 8)
    set y = GetStartLocationY(0) - 1200.0 + 500.0 * (cdm_n / 8)
    set cdm_u[cdm_n] = CreateUnit(Player(0), 'hsor', x, y, 90.0)
    set cdm_foe[cdm_n] = CreateUnit(Player(1), 'hfoo', x, y + 250.0, 270.0)
    call PauseUnit(cdm_foe[cdm_n], true)
    call SetUnitInvulnerable(cdm_foe[cdm_n], false)
    call UnitRemoveAbility(cdm_u[cdm_n], 'Aatk')
    call BlzSetUnitMaxMana(cdm_u[cdm_n], 1000)
    call SetUnitUserData(cdm_u[cdm_n], cdm_n)
    if abil == 0 then
        call UnitAddAbility(cdm_u[cdm_n], 'AInv')
        set cdm_item[cdm_n] = UnitAddItemById(cdm_u[cdm_n], 'pman')
        call SetItemCharges(cdm_item[cdm_n], 5)
    else
        call UnitAddAbility(cdm_u[cdm_n], abil)
    endif
    set cdm_abil[cdm_n] = abil
    set cdm_name[cdm_n] = name
    set cdm_way[cdm_n] = way
    set cdm_delay[cdm_n] = delay
endfunction

function CDM_Kind takes integer abil, string name returns nothing
    call CDM_Unit(abil, name, "none", -1.0)
    call CDM_Unit(abil, name, "reset", -1.0)
    call CDM_Unit(abil, name, "reset", 0.0)
    call CDM_Unit(abil, name, "reset", 0.01)
    call CDM_Unit(abil, name, "reset", 0.03)
    call CDM_Unit(abil, name, "reset", 0.06)
    if abil != 0 then
        call CDM_Unit(abil, name, "end", -1.0)
        call CDM_Unit(abil, name, "end", 0.0)
        call CDM_Unit(abil, name, "swap", -1.0)
        call CDM_Unit(abil, name, "swap", 0.0)
    endif
endfunction

function CDM_Late takes nothing returns nothing
    local integer i = LoadInteger(cdm_table, GetHandleId(GetExpiredTimer()), 0)
    set cdm_said[i] = CDM_Order(i)
endfunction

function CDM_Second takes integer i returns nothing
    local timer t
    set cdm_effects[i] = 0
    if cdm_way[i] == "reset" then
        call UnitResetCooldown(cdm_u[i])
    elseif cdm_way[i] == "end" then
        call BlzEndUnitAbilityCooldown(cdm_u[i], cdm_abil[i])
    elseif cdm_way[i] == "swap" then
        call UnitRemoveAbility(cdm_u[i], cdm_abil[i])
        call UnitAddAbility(cdm_u[i], cdm_abil[i])
    endif
    if cdm_abil[i] != 0 then
        set cdm_left[i] = BlzGetUnitAbilityCooldownRemaining(cdm_u[i], cdm_abil[i])
    endif
    if cdm_delay[i] < 0.0 then
        set cdm_said[i] = CDM_Order(i)
    else
        set t = CreateTimer()
        call SaveInteger(cdm_table, GetHandleId(t), 0, i)
        call TimerStart(t, cdm_delay[i], false, function CDM_Late)
    endif
endfunction

function CDM_Bool takes boolean b returns string
    if b then
        return " true"
    endif
    return " false"
endfunction

function CDM_Rows takes nothing returns nothing
    local integer i = 1
    local string s
    loop
        exitwhen i > cdm_n
        set s = "PROBE " + cdm_name[i] + " " + cdm_way[i]
        if cdm_delay[i] < 0.0 then
            set s = s + " same"
        elseif cdm_delay[i] == 0.0 then
            set s = s + " zero"
        else
            set s = s + " " + R2SW(cdm_delay[i], 1, 2)
        endif
        call Preload(s + CDM_Bool(cdm_first[i]) + CDM_Bool(cdm_said[i]) + " left " + R2SW(cdm_left[i], 1, 1) + " effects " + I2S(cdm_effects[i]))
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("cooldown-moment.txt")
endfunction

function CDM_Seconds takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > cdm_n
        call CDM_Second(i)
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 2.0, false, function CDM_Rows)
endfunction

function CDM_Firsts takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > cdm_n
        set cdm_first[i] = CDM_Order(i)
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 2.0, false, function CDM_Seconds)
endfunction

function CDM_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    set cdm_table = InitHashtable()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function CDM_Effect)
    call CDM_Kind('Awrs', "stomp")
    call CDM_Kind('Aroa', "roar")
    call CDM_Kind('ACsw', "slow")
    call CDM_Kind('ACsi', "silence")
    call CDM_Kind(0, "potion")
    call TimerStart(CreateTimer(), 1.0, false, function CDM_Firsts)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function CDM_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function CDM_Run)
endfunction

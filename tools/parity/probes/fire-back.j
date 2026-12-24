// PROBE (#3216): when a permanent fire that a script put out comes back.
// Each holder stands beside a Knight who cannot act. 2.0 s after it was made, and then 0.3 s and 0.6 s later in the fire's
// second, its buff is taken away by UnitRemoveBuffs ("buffs") or UnitRemoveAbility ("ability"). Rows: the case, then the
// seconds since the removal at which the buff went (-) and came (+), looked at every 0.02 s, and at which the Knight was hurt
// (h), for 5 s; n is an order the holder heard.
// Run: tools/oww.py parity fire-back --ensure --timeout 200 --stock <flat map>
//
// globals
//     timer frb_clock = null
//     unit array frb_u
//     unit array frb_t
//     string array frb_name
//     string array frb_log
//     integer array frb_buff
//     boolean array frb_has
//     real array frb_zero
//     integer frb_n = 0
// endglobals

function FRB_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function FRB_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function FRB_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("fire-back.txt")
endfunction

function FRB_Say takes integer i, string s returns nothing
    if TimerGetElapsed(frb_clock) > frb_zero[i] - 1.2 and TimerGetElapsed(frb_clock) < frb_zero[i] + 5.0 then
        set frb_log[i] = frb_log[i] + " " + s + R2SW(TimerGetElapsed(frb_clock) - frb_zero[i], 1, 2)
    endif
endfunction

function FRB_Hit takes nothing returns nothing
    call FRB_Say(GetUnitUserData(GetTriggerUnit()), "h")
endfunction

function FRB_Order takes nothing returns nothing
    call FRB_Say(GetUnitUserData(GetTriggerUnit()), "n" + I2S(GetIssuedOrderId()) + "frb_")
endfunction

function FRB_Look takes nothing returns nothing
    local integer i = 1
    local boolean b
    loop
        exitwhen i > frb_n
        set b = GetUnitAbilityLevel(frb_u[i], frb_buff[i]) > 0
        if b != frb_has[i] then
            set frb_has[i] = b
            if b then
                call FRB_Say(i, "+")
            else
                call FRB_Say(i, "-")
            endif
        endif
        set i = i + 1
    endloop
endfunction

function FRB_Put takes string name, integer id, integer buff, real zero returns nothing
    local trigger t = CreateTrigger()
    local trigger o = CreateTrigger()
    local real x
    local real y
    set frb_n = frb_n + 1
    set x = -2200.0 + 700.0 * ModuloInteger(frb_n - 1, 7)
    set y = 1800.0 - 900.0 * ((frb_n - 1) / 7)
    set frb_u[frb_n] = CreateUnit(Player(0), id, x, y, 0.0)
    call UnitRemoveAbility(frb_u[frb_n], 'Aatk')
    if id == 'Hpal' then
        call UnitAddItemById(frb_u[frb_n], 'clfm')
    elseif id == 'Edem' then
        call SelectHeroSkill(frb_u[frb_n], 'AEim')
        call SetUnitState(frb_u[frb_n], UNIT_STATE_MANA, 300.0)
    endif
    call SetUnitUserData(frb_u[frb_n], frb_n)
    set frb_t[frb_n] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hkni', x + 110.0, y, 180.0)
    call UnitRemoveAbility(frb_t[frb_n], 'Aatk')
    call UnitRemoveAbility(frb_t[frb_n], 'Amov')
    call SetUnitUserData(frb_t[frb_n], frb_n)
    call TriggerRegisterUnitEvent(t, frb_t[frb_n], EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function FRB_Hit)
    call TriggerRegisterUnitEvent(o, frb_u[frb_n], EVENT_UNIT_ISSUED_ORDER)
    call TriggerAddAction(o, function FRB_Order)
    set frb_name[frb_n] = name
    set frb_buff[frb_n] = buff
    set frb_zero[frb_n] = zero
    set frb_log[frb_n] = ""
    set frb_has[frb_n] = false
endfunction

function FRB_Out takes nothing returns nothing
    local integer i = 1
    local real now = TimerGetElapsed(frb_clock)
    loop
        exitwhen i > frb_n
        if now > frb_zero[i] - 0.05 and now < frb_zero[i] + 0.05 then
            if SubString(frb_name[i], 0, 1) == "b" then
                call UnitRemoveBuffs(frb_u[i], true, true)
            elseif SubString(frb_name[i], 0, 1) == "a" then
                call UnitRemoveAbility(frb_u[i], frb_buff[i])
            endif
        endif
        set i = i + 1
    endloop
endfunction

function FRB_Light takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > frb_n
        if GetUnitTypeId(frb_u[i]) == 'Edem' then
            call IssueImmediateOrder(frb_u[i], "immolation")
        endif
        set i = i + 1
    endloop
endfunction

function FRB_Rows takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > frb_n
        call Preload("PROBE " + frb_name[i] + " |" + frb_log[i])
        set i = i + 1
    endloop
    call FRB_End()
endfunction

function FRB_Run takes nothing returns nothing
    set frb_clock = CreateTimer()
    call TimerStart(frb_clock, 100.0, false, null)
    call FRB_Put("buffs panda 0.0", 'npn1', 'Bpig', 2.0)
    call FRB_Put("buffs panda 0.3", 'npn1', 'Bpig', 2.3)
    call FRB_Put("buffs panda 0.6", 'npn1', 'Bpig', 2.6)
    call FRB_Put("ability panda 0.0", 'npn1', 'Bpig', 2.0)
    call FRB_Put("ability panda 0.3", 'npn1', 'Bpig', 2.3)
    call FRB_Put("ability panda 0.6", 'npn1', 'Bpig', 2.6)
    call FRB_Put("nothing panda", 'npn1', 'Bpig', 2.0)
    call FRB_Put("buffs infernal 0.0", 'ninf', 'BNpi', 2.0)
    call FRB_Put("buffs infernal 0.3", 'ninf', 'BNpi', 2.3)
    call FRB_Put("ability infernal 0.6", 'ninf', 'BNpi', 2.6)
    call FRB_Put("buffs cloak 0.0", 'Hpal', 'BIcf', 2.0)
    call FRB_Put("buffs cloak 0.3", 'Hpal', 'BIcf', 2.3)
    call FRB_Put("ability cloak 0.6", 'Hpal', 'BIcf', 2.6)
    call FRB_Put("buffs hunter 0.0", 'Edem', 'BEim', 2.0)
    call FRB_Put("buffs hunter 0.3", 'Edem', 'BEim', 2.3)
    call FRB_Put("ability hunter 0.6", 'Edem', 'BEim', 2.6)
    call TimerStart(CreateTimer(), 0.1, false, function FRB_Light)
    call TimerStart(CreateTimer(), 0.02, true, function FRB_Look)
    call TimerStart(CreateTimer(), 2.0, false, function FRB_Out)
    call TimerStart(CreateTimer(), 2.3, false, function FRB_Out)
    call TimerStart(CreateTimer(), 2.6, false, function FRB_Out)
    call TimerStart(CreateTimer(), 8.0, false, function FRB_Rows)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function FRB_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function FRB_Run)
endfunction

// PROBE (#3216): what gives a unit back the permanent fire a script put out.
// Each case has a player of its own, whose Fire Pandaren ("cloak" cases: whose Paladin with a Cloak of Flames) loses the
// fire's buff by UnitRemoveBuffs 1.0 s after the start. The case's deed follows at 2.0 s. Rows: the case, then whether the buff
// is there (1) or not (0) before and after the removal, before and right after the deed, and 0.1, 1 and 3 s later.
// Run: tools/oww.py parity fire-return --ensure --timeout 200 --stock <flat map>
//
// globals
//     unit array frr_u
//     unit array frr_k
//     unit array frr_f
//     string array frr_name
//     string array frr_log
//     integer array frr_buff
//     integer frr_n = 0
// endglobals

function FRR_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function FRR_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function FRR_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("fire-return.txt")
endfunction

function FRR_Note takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= frr_n
        set frr_log[i] = frr_log[i] + " " + I2S(GetUnitAbilityLevel(frr_u[i], frr_buff[i]))
        set i = i + 1
    endloop
endfunction

function FRR_Put takes string name, integer id, integer buff returns nothing
    local integer i = frr_n
    local real x = -2100.0 + 800.0 * ModuloInteger(i, 6)
    local real y = 1500.0 - 1400.0 * (i / 6)
    set frr_u[i] = CreateUnit(Player(i), id, x, y, 0.0)
    call UnitRemoveAbility(frr_u[i], 'Aatk')
    if id == 'Hpal' then
        call UnitAddItemById(frr_u[i], 'clfm')
    endif
    set frr_f[i] = CreateUnit(Player(i), 'hfoo', x, y - 500.0, 0.0)
    call UnitRemoveAbility(frr_f[i], 'Aatk')
    set frr_name[i] = name
    set frr_buff[i] = buff
    set frr_log[i] = ""
    set frr_n = frr_n + 1
endfunction

function FRR_Out takes nothing returns nothing
    local integer i = 0
    call FRR_Note()
    loop
        exitwhen i >= frr_n
        call UnitRemoveBuffs(frr_u[i], true, true)
        set i = i + 1
    endloop
    call FRR_Note()
endfunction

function FRR_Deed takes integer i returns nothing
    local string s = frr_name[i]
    local item it
    if s == "unit made" then
        call CreateUnit(Player(i), 'hrif', GetUnitX(frr_f[i]), GetUnitY(frr_f[i]) - 200.0, 0.0)
    elseif s == "unit killed" then
        call KillUnit(frr_f[i])
    elseif s == "unit removed" then
        call RemoveUnit(frr_f[i])
    elseif s == "unit given away" then
        call SetUnitOwner(frr_f[i], Player(PLAYER_NEUTRAL_PASSIVE), true)
    elseif s == "ability anew" then
        call UnitRemoveAbility(frr_u[i], 'Apig')
        call UnitAddAbility(frr_u[i], 'Apig')
    elseif s == "hidden and shown" then
        call ShowUnit(frr_u[i], false)
        call ShowUnit(frr_u[i], true)
    elseif s == "paused" then
        call PauseUnit(frr_u[i], true)
        call PauseUnit(frr_u[i], false)
    elseif s == "own owner anew" then
        call SetUnitOwner(frr_u[i], Player(PLAYER_NEUTRAL_PASSIVE), true)
        call SetUnitOwner(frr_u[i], Player(i), true)
    elseif s == "tech" then
        call SetPlayerTechResearched(Player(i), 'Rhme', 1)
    elseif s == "cloak anew" then
        set it = UnitItemInSlot(frr_u[i], 0)
        call UnitRemoveItem(frr_u[i], it)
        call UnitAddItem(frr_u[i], it)
    elseif s == "cloak revived" then
        call KillUnit(frr_u[i])
        call ReviveHero(frr_u[i], GetUnitX(frr_u[i]), GetUnitY(frr_u[i]), false)
    endif
endfunction

function FRR_Deeds takes nothing returns nothing
    local integer i = 0
    call FRR_Note()
    loop
        exitwhen i >= frr_n
        call FRR_Deed(i)
        set i = i + 1
    endloop
    call FRR_Note()
endfunction

function FRR_Rows takes nothing returns nothing
    local integer i = 0
    call FRR_Note()
    loop
        exitwhen i >= frr_n
        call Preload("PROBE " + frr_name[i] + " |" + frr_log[i])
        set i = i + 1
    endloop
    call FRR_End()
endfunction

function FRR_Run takes nothing returns nothing
    call FRR_Put("nothing", 'npn1', 'Bpig')
    call FRR_Put("unit made", 'npn1', 'Bpig')
    call FRR_Put("unit killed", 'npn1', 'Bpig')
    call FRR_Put("unit removed", 'npn1', 'Bpig')
    call FRR_Put("unit given away", 'npn1', 'Bpig')
    call FRR_Put("ability anew", 'npn1', 'Bpig')
    call FRR_Put("hidden and shown", 'npn1', 'Bpig')
    call FRR_Put("paused", 'npn1', 'Bpig')
    call FRR_Put("own owner anew", 'npn1', 'Bpig')
    call FRR_Put("tech", 'npn1', 'Bpig')
    call FRR_Put("cloak anew", 'Hpal', 'BIcf')
    call FRR_Put("cloak revived", 'Hpal', 'BIcf')
    call TimerStart(CreateTimer(), 1.0, false, function FRR_Out)
    call TimerStart(CreateTimer(), 2.0, false, function FRR_Deeds)
    call TimerStart(CreateTimer(), 2.1, false, function FRR_Note)
    call TimerStart(CreateTimer(), 3.0, false, function FRR_Note)
    call TimerStart(CreateTimer(), 5.0, false, function FRR_Rows)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function FRR_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function FRR_Run)
endfunction

// PROBE (#3216, #3202): when a fire burns first, and whether a permanent one that a script put out comes back.
// A Footman who cannot act stands beside each holder. Rows "hits": the seconds since the holder's first order at which the
// Footman was hurt, with the amount: lit once; lit, put out at 1.3 and lit at 1.5; a second Demon Hunter of rank 3 beside a
// first of rank 1, lit 0.35 s and 2.35 s later (its hits marked v).
// Rows "again": the buff of a permanent fire put out by UnitRemoveBuffs at 0.5 s, whether it is there 0.1 s later, after what
// is done at 1 s, and at 3 s, with the hits the Footman took from 1 s on.
// Run: tools/oww.py parity fire-again --ensure --timeout 200
//
// globals
//     timer fra_clock = null
//     unit array fra_u
//     unit array fra_v
//     unit array fra_t
//     string array fra_name
//     string array fra_log
//     string array fra_was
//     integer array fra_buff
//     integer array fra_hits
//     integer fra_n = 0
//     integer fra_first = 0
// endglobals

function FRA_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function FRA_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function FRA_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("fire-again.txt")
endfunction

function FRA_Hit takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    local string s = ""
    if GetEventDamageSource() == fra_v[i] and fra_v[i] != null then
        set s = "v"
    endif
    if i <= fra_first then
        set fra_log[i] = fra_log[i] + " " + R2SW(TimerGetElapsed(fra_clock), 1, 2) + "=" + R2SW(GetEventDamage(), 1, 0) + s
    elseif TimerGetElapsed(fra_clock) > 1.0 then
        set fra_hits[i] = fra_hits[i] + 1
    endif
endfunction

function FRA_Put takes string name, integer id, integer buff returns nothing
    local trigger t = CreateTrigger()
    local real x
    local real y
    set fra_n = fra_n + 1
    set x = GetStartLocationX(0) - 1500.0 + 650.0 * ModuloInteger(fra_n, 5)
    set y = GetStartLocationY(0) - 200.0 - 600.0 * (fra_n / 5)
    set fra_u[fra_n] = CreateUnit(Player(0), id, x, y, 0.0)
    call UnitRemoveAbility(fra_u[fra_n], 'Aatk')
    if id == 'Edem' then
        call SelectHeroSkill(fra_u[fra_n], 'AEim')
    elseif id == 'Hpal' then
        call UnitAddItemById(fra_u[fra_n], 'clfm')
    endif
    call SetUnitState(fra_u[fra_n], UNIT_STATE_MANA, 300.0)
    set fra_t[fra_n] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hkni', x + 110.0, y, 180.0)
    call UnitRemoveAbility(fra_t[fra_n], 'Aatk')
    call UnitRemoveAbility(fra_t[fra_n], 'Amov')
    call SetUnitUserData(fra_t[fra_n], fra_n)
    call TriggerRegisterUnitEvent(t, fra_t[fra_n], EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function FRA_Hit)
    set fra_name[fra_n] = name
    set fra_buff[fra_n] = buff
    set fra_log[fra_n] = ""
    set fra_was[fra_n] = ""
endfunction

function FRA_Note takes nothing returns nothing
    local integer i = fra_first + 1
    loop
        exitwhen i > fra_n
        set fra_was[i] = fra_was[i] + " " + I2S(GetUnitAbilityLevel(fra_u[i], fra_buff[i]))
        set i = i + 1
    endloop
endfunction

function FRA_Rows takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > fra_n
        if i <= fra_first then
            call Preload("PROBE hits " + fra_name[i] + " |" + fra_log[i])
        else
            call Preload("PROBE again " + fra_name[i] + " |" + fra_was[i] + " | hits " + I2S(fra_hits[i]))
        endif
        set i = i + 1
    endloop
    call FRA_End()
endfunction

function FRA_Out takes nothing returns nothing
    local integer i = fra_first + 1
    call FRA_Note()
    loop
        exitwhen i > fra_n
        if fra_name[i] != "nothing" then
            call UnitRemoveBuffs(fra_u[i], true, true)
        endif
        set i = i + 1
    endloop
    call FRA_Note()
endfunction

function FRA_Owner takes integer i returns nothing
    call SetUnitOwner(fra_u[i], Player(2), true)
    call SetUnitOwner(fra_u[i], Player(0), true)
endfunction

function FRA_Deeds takes nothing returns nothing
    local integer i = fra_first + 1
    local item it
    call FRA_Note()
    loop
        exitwhen i > fra_n
        if fra_name[i] == "ability anew" then
            call UnitRemoveAbility(fra_u[i], 'Apig')
            call UnitAddAbility(fra_u[i], 'Apig')
        elseif fra_name[i] == "hidden and shown" then
            call ShowUnit(fra_u[i], false)
            call ShowUnit(fra_u[i], true)
        elseif fra_name[i] == "paused" then
            call PauseUnit(fra_u[i], true)
            call PauseUnit(fra_u[i], false)
        elseif fra_name[i] == "owner" then
            call FRA_Owner(i)
        elseif fra_name[i] == "cloak anew" then
            set it = UnitItemInSlot(fra_u[i], 0)
            call UnitRemoveItem(fra_u[i], it)
            call UnitAddItem(fra_u[i], it)
        elseif fra_name[i] == "revived" then
            call KillUnit(fra_u[i])
            call ReviveHero(fra_u[i], GetUnitX(fra_u[i]), GetUnitY(fra_u[i]), false)
        endif
        set i = i + 1
    endloop
    call FRA_Note()
endfunction

function FRA_Later takes nothing returns nothing
    call FRA_Note()
    call TimerStart(CreateTimer(), 3.0, false, function FRA_Rows)
endfunction

function FRA_Light2 takes nothing returns nothing
    call IssueImmediateOrder(fra_v[4], "immolation")
endfunction
function FRA_Light1 takes nothing returns nothing
    call IssueImmediateOrder(fra_v[3], "immolation")
endfunction
function FRA_Off takes nothing returns nothing
    call IssueImmediateOrder(fra_u[2], "unimmolation")
endfunction
function FRA_On takes nothing returns nothing
    call IssueImmediateOrder(fra_u[2], "immolation")
endfunction

function FRA_Go takes nothing returns nothing
    local integer i = 1
    call TimerStart(fra_clock, 100.0, false, null)
    loop
        exitwhen i > fra_first
        call IssueImmediateOrder(fra_u[i], "immolation")
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.35, false, function FRA_Light1)
    call TimerStart(CreateTimer(), 0.5, false, function FRA_Out)
    call TimerStart(CreateTimer(), 1.0, false, function FRA_Deeds)
    call TimerStart(CreateTimer(), 1.3, false, function FRA_Off)
    call TimerStart(CreateTimer(), 1.5, false, function FRA_On)
    call TimerStart(CreateTimer(), 2.35, false, function FRA_Light2)
    call TimerStart(CreateTimer(), 3.0, false, function FRA_Later)
endfunction

function FRA_Second takes integer i returns nothing
    set fra_v[i] = CreateUnit(Player(0), 'Edem', GetUnitX(fra_t[i]) + 110.0, GetUnitY(fra_t[i]), 180.0)
    call SetHeroLevel(fra_v[i], 5, false)
    call SelectHeroSkill(fra_v[i], 'AEim')
    call SelectHeroSkill(fra_v[i], 'AEim')
    call SelectHeroSkill(fra_v[i], 'AEim')
    call UnitRemoveAbility(fra_v[i], 'Aatk')
    call SetUnitState(fra_v[i], UNIT_STATE_MANA, 300.0)
endfunction

function FRA_Run takes nothing returns nothing
    set fra_clock = CreateTimer()
    call SetPlayerAlliance(Player(0), Player(2), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(2), Player(0), ALLIANCE_PASSIVE, true)
    call FRA_Put("lit once", 'Edem', 'BEim')
    call FRA_Put("out and lit again", 'Edem', 'BEim')
    call FRA_Put("a stronger one 0.35 later", 'Edem', 'BEim')
    call FRA_Second(3)
    call FRA_Put("a stronger one 2.35 later", 'Edem', 'BEim')
    call FRA_Second(4)
    set fra_first = fra_n
    call FRA_Put("nothing", 'npn1', 'Bpig')
    call FRA_Put("put out", 'npn1', 'Bpig')
    call FRA_Put("ability anew", 'npn1', 'Bpig')
    call FRA_Put("hidden and shown", 'npn1', 'Bpig')
    call FRA_Put("paused", 'npn1', 'Bpig')
    call FRA_Put("owner", 'npn1', 'Bpig')
    call FRA_Put("cloak put out", 'Hpal', 'BIcf')
    call FRA_Put("cloak anew", 'Hpal', 'BIcf')
    call FRA_Put("revived", 'Hpal', 'BIcf')
    call FRA_Put("infernal put out", 'ninf', 'BNpi')
    call TimerStart(CreateTimer(), 0.5, false, function FRA_Go)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function FRA_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function FRA_Run)
endfunction

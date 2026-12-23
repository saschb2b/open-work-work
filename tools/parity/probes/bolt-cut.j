// PROBE (#3185): a bolt's target or caster is gone before the bolt lands, 0.25 s after it left.
// Healing Wave of rank 1 at three own Knights in a row, Mana Burn at an enemy Sorceress of 200 mana, Chain
// Lightning at three enemy Knights, one case after the other at the same place. The cut comes a set time
// after the EFFECT: kill, remove, hide or invulnerable, of the caster (c) or target 1, 2 or 3.
// Rows: the case, then for each target the seconds after the EFFECT at which its life, or its mana, moved, with the sum.
// Run: tools/oww.py parity bolt-cut --ensure --timeout 200
//
// globals
//     timer blc_clock = null
//     unit array blc_u
//     unit array blc_t
//     string array blc_name
//     string array blc_what
//     integer array blc_who
//     integer array blc_kind
//     real array blc_cut
//     real array blc_life
//     real array blc_sum
//     real array blc_when
//     real array blc_effect
//     boolean array blc_done
//     integer blc_n = 0
//     integer blc_at = 0
//     timer blc_second = null
// endglobals

function BLC_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function BLC_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function BLC_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("bolt-cut.txt")
endfunction

function BLC_Effect takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if i > 0 then
        set blc_effect[i] = TimerGetElapsed(blc_clock)
    endif
endfunction

function BLC_Value takes integer i, integer k returns real
    if blc_kind[i] == 2 then
        return GetUnitState(blc_t[4 * i + k], UNIT_STATE_MANA)
    endif
    return GetWidgetLife(blc_t[4 * i + k])
endfunction

function BLC_Look takes nothing returns nothing
    local integer i = blc_at
    local integer k
    local integer c
    local unit u
    local real v
    local real now = TimerGetElapsed(blc_clock)
    loop
        exitwhen i == 0 or i > blc_n or i != blc_at
        set k = 1
        loop
            exitwhen k > 3
            set c = 4 * i + k
            if blc_t[c] != null and not (blc_done[i] and blc_who[i] == k and blc_what[i] != "invulnerable" and blc_what[i] != "hide") then
                set v = BLC_Value(i, k)
                if RAbsBJ(v - blc_life[c]) > 5.0 then
                    set blc_sum[c] = blc_sum[c] + v - blc_life[c]
                    if blc_when[c] < 0.0 then
                        set blc_when[c] = now - blc_effect[i]
                    endif
                endif
                set blc_life[c] = v
            endif
            set k = k + 1
        endloop
        if blc_effect[i] >= 0.0 and not blc_done[i] and blc_cut[i] > 0.0 and now - blc_effect[i] >= blc_cut[i] then
            set blc_done[i] = true
            set u = blc_t[4 * i + blc_who[i]]
            if blc_who[i] == 0 then
                set u = blc_u[i]
            endif
            if blc_what[i] == "kill" then
                call KillUnit(u)
            elseif blc_what[i] == "remove" then
                call RemoveUnit(u)
            elseif blc_what[i] == "hide" then
                call ShowUnit(u, false)
            elseif blc_what[i] == "invulnerable" then
                call SetUnitInvulnerable(u, true)
            endif
        endif
        set i = i + 1
    endloop
endfunction

function BLC_Rows takes nothing returns nothing
    local integer i = 1
    local integer k
    local string s
    loop
        exitwhen i > blc_n
        set s = "PROBE " + blc_name[i] + " " + blc_what[i]
        if blc_cut[i] > 0.0 then
            set s = s + " " + I2S(blc_who[i]) + " at " + R2SW(blc_cut[i], 1, 2)
        endif
        set k = 1
        loop
            exitwhen k > 3
            if blc_t[4 * i + k] != null then
                if blc_when[4 * i + k] < 0.0 then
                    set s = s + " | -"
                else
                    set s = s + " | " + R2SW(blc_when[4 * i + k], 1, 1) + "=" + I2S(R2I(blc_sum[4 * i + k]))
                endif
            endif
            set k = k + 1
        endloop
        call Preload(s)
        set i = i + 1
    endloop
    call BLC_End()
endfunction

function BLC_Case takes integer kind, string what, integer who, real cut returns nothing
    set blc_n = blc_n + 1
    set blc_kind[blc_n] = kind
    set blc_what[blc_n] = what
    set blc_who[blc_n] = who
    set blc_cut[blc_n] = cut
    set blc_effect[blc_n] = -1.0
    if kind == 1 then
        set blc_name[blc_n] = "wave"
    elseif kind == 2 then
        set blc_name[blc_n] = "mana burn"
    else
        set blc_name[blc_n] = "chain"
    endif
endfunction

function BLC_Order takes nothing returns nothing
    if blc_kind[blc_at] == 1 then
        call IssueTargetOrder(blc_u[blc_at], "healingwave", blc_t[4 * blc_at + 1])
    elseif blc_kind[blc_at] == 2 then
        call IssueTargetOrder(blc_u[blc_at], "manaburn", blc_t[4 * blc_at + 1])
    else
        call IssueTargetOrder(blc_u[blc_at], "chainlightning", blc_t[4 * blc_at + 1])
    endif
endfunction

function BLC_Next takes nothing returns nothing
    local real x = GetStartLocationX(0) - 600.0
    local real y = GetStartLocationY(0) - 700.0
    local integer k = 0
    local integer last = 3
    local integer owner = 1
    loop
        exitwhen k > 3 or blc_at == 0
        if k == 0 then
            call RemoveUnit(blc_u[blc_at])
        elseif blc_t[4 * blc_at + k] != null then
            call RemoveUnit(blc_t[4 * blc_at + k])
        endif
        set k = k + 1
    endloop
    set blc_at = blc_at + 1
    if blc_at > blc_n then
        call PauseTimer(GetExpiredTimer())
        call BLC_Rows()
        return
    endif
    if blc_kind[blc_at] == 1 then
        set blc_u[blc_at] = CreateUnit(Player(0), 'Oshd', x, y, 0.0)
        call SelectHeroSkill(blc_u[blc_at], 'AOhw')
        set owner = 0
    elseif blc_kind[blc_at] == 2 then
        set blc_u[blc_at] = CreateUnit(Player(0), 'Edem', x, y, 0.0)
        call SelectHeroSkill(blc_u[blc_at], 'AEmb')
        set last = 1
    else
        set blc_u[blc_at] = CreateUnit(Player(0), 'Ofar', x, y, 0.0)
        call SelectHeroSkill(blc_u[blc_at], 'AOcl')
    endif
    call UnitRemoveAbility(blc_u[blc_at], 'Aatk')
    call SetUnitState(blc_u[blc_at], UNIT_STATE_MANA, 1000.0)
    call SetUnitUserData(blc_u[blc_at], blc_at)
    set k = 1
    loop
        exitwhen k > last
        if blc_kind[blc_at] == 2 then
            set blc_t[4 * blc_at + k] = CreateUnit(Player(owner), 'hsor', x + 200.0, y, 180.0)
            call SetUnitState(blc_t[4 * blc_at + k], UNIT_STATE_MANA, 190.0)
        else
            set blc_t[4 * blc_at + k] = CreateUnit(Player(owner), 'hkni', x + 150.0 + 200.0 * k, y, 180.0)
            if blc_kind[blc_at] == 1 then
                call SetWidgetLife(blc_t[4 * blc_at + k], 100.0 * k)
            endif
        endif
        call UnitRemoveAbility(blc_t[4 * blc_at + k], 'Aatk')
        call SetUnitAcquireRange(blc_t[4 * blc_at + k], 50.0)
        set blc_when[4 * blc_at + k] = -1.0
        set blc_life[4 * blc_at + k] = BLC_Value(blc_at, k)
        set k = k + 1
    endloop
    call TimerStart(blc_second, 0.3, false, function BLC_Order)
endfunction

function BLC_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    set blc_clock = CreateTimer()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function BLC_Effect)
    call BLC_Case(1, "whole", 0, 0.0)
    call BLC_Case(1, "kill", 1, 0.1)
    call BLC_Case(1, "remove", 1, 0.1)
    call BLC_Case(1, "kill", 2, 0.35)
    call BLC_Case(1, "invulnerable", 2, 0.35)
    call BLC_Case(1, "hide", 2, 0.35)
    call BLC_Case(1, "kill", 0, 0.1)
    call BLC_Case(1, "remove", 0, 0.35)
    call BLC_Case(2, "whole", 0, 0.0)
    call BLC_Case(2, "kill", 0, 0.1)
    call BLC_Case(2, "remove", 0, 0.1)
    call BLC_Case(2, "invulnerable", 1, 0.1)
    call BLC_Case(3, "whole", 0, 0.0)
    call BLC_Case(3, "kill", 1, 0.1)
    call BLC_Case(3, "remove", 1, 0.1)
    call BLC_Case(3, "invulnerable", 1, 0.1)
    call BLC_Case(3, "kill", 2, 0.1)
    call BLC_Case(3, "remove", 2, 0.1)
    call BLC_Case(3, "invulnerable", 2, 0.1)
    call BLC_Case(3, "kill", 0, 0.1)
    call BLC_Case(3, "remove", 0, 0.1)
    set blc_second = CreateTimer()
    call TimerStart(blc_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.02, true, function BLC_Look)
    call TimerStart(CreateTimer(), 3.0, true, function BLC_Next)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function BLC_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function BLC_Run)
endfunction

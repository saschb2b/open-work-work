//===========================================================================
// PROBE (#3114): do two sources of the same repeated area damage both hit a unit, or does the buff the first hit leaves
// on it keep the second away?
// Needs open flat ground of 9000 by 7000 around the middle: run it on an empty map (docs/retail-measurement.md, "A probe
// map") with --stock. Twelve cells at once. Source a starts at 0 s, source b a set delay later.
// Rows: effects, delay of b | hits by a, by b, by another within 8 s of b's start, life lost | the first ten hits from
// b's start on, as seconds = amount and source | the known buffs on source a 0.5 s after b's start.
// globals
//     unit array ps_target
//     unit array ps_a
//     unit array ps_b
//     string array ps_name
//     string array ps_log
//     string array ps_buffs
//     integer array ps_kind
//     integer array ps_hita
//     integer array ps_hitb
//     integer array ps_other
//     real array ps_delay
//     real array ps_start
//     real array ps_sum
//     timer ps_clock = null
//     trigger ps_hits = null
// endglobals
//===========================================================================
function PS_Now takes nothing returns real
    return TimerGetElapsed(ps_clock)
endfunction

function PS_X takes integer i returns real
    return -3600.0 + 2400.0 * I2R(ModuloInteger(i, 4))
endfunction

function PS_Y takes integer i returns real
    return -2400.0 + 2400.0 * I2R(i / 4)
endfunction

function PS_Hit takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local unit s = GetEventDamageSource()
    local integer i = 0
    local string by = "?"
    loop
        exitwhen i > 11 or u == ps_target[i]
        set i = i + 1
    endloop
    if i < 12 and ps_start[i] > 0.0 and PS_Now() - ps_start[i] < 8.0 and GetEventDamage() > 0.0 then
        if s == ps_a[i] then
            set ps_hita[i] = ps_hita[i] + 1
            set by = "a"
        elseif s == ps_b[i] then
            set ps_hitb[i] = ps_hitb[i] + 1
            set by = "b"
        else
            set ps_other[i] = ps_other[i] + 1
        endif
        set ps_sum[i] = ps_sum[i] + GetEventDamage()
        if ps_hita[i] + ps_hitb[i] + ps_other[i] <= 10 then
            set ps_log[i] = ps_log[i] + " " + R2SW(PS_Now() - ps_start[i], 1, 2) + "=" + R2SW(GetEventDamage(), 1, 0) + by
        endif
    endif
    set u = null
    set s = null
endfunction

function PS_Aim takes integer i, unit u, string order returns nothing
    if not IssuePointOrder(u, order, PS_X(i), PS_Y(i)) then
        set ps_name[i] = ps_name[i] + " (refused, mana " + R2SW(GetUnitState(u, UNIT_STATE_MANA), 1, 0) + ")"
    endif
endfunction

function PS_Hero takes integer i, integer id, real dx, real dy, integer skill, integer rank returns unit
    local unit u = CreateUnit(Player(0), id, PS_X(i) + dx, PS_Y(i) + dy, 180.0)
    local integer k = 0
    call UnitAddAbility(u, 'Abun')
    call SetUnitAcquireRange(u, 0.0)
    if IsUnitType(u, UNIT_TYPE_HERO) and skill != 0 then
        call SetHeroLevel(u, 10, false)
        loop
            exitwhen k >= rank
            call SelectHeroSkill(u, skill)
            set k = k + 1
        endloop
    elseif skill != 0 then
        call UnitAddAbility(u, skill)
    endif
    call SetUnitState(u, UNIT_STATE_MANA, 1000.0)
    set ps_a[11] = u
    set u = null
    return ps_a[11]
endfunction

// A unit that carries a Lightning Shield cast by a Shaman behind it.
function PS_Shield takes integer i, real dx, real dy returns unit
    local unit u = CreateUnit(Player(0), 'hfoo', PS_X(i) + dx, PS_Y(i) + dy, 180.0)
    local unit c = PS_Hero(i, 'hsor', dx * 4.0, dy * 4.0, 'ACls', 1)
    call UnitAddAbility(u, 'Abun')
    call IssueImmediateOrder(u, "holdposition")
    call IssueTargetOrder(c, "lightningshield", u)
    set ps_a[11] = u
    set u = null
    set c = null
    return ps_a[11]
endfunction

// Source of kind `k` in cell `i`, on the side `d` (1 or -1) of the target.
function PS_Source takes integer i, integer k, real d returns unit
    local unit u = null
    if k == 0 or k == 10 then
        if k == 10 and d < 0.0 then
            set u = PS_Hero(i, 'Edem', 130.0 * d, 0.0, 'AEim', 3)
        else
            set u = PS_Hero(i, 'Edem', 130.0 * d, 0.0, 'AEim', 1)
        endif
        call IssueImmediateOrder(u, "immolation")
    elseif k == 1 then
        set u = PS_Hero(i, 'hfoo', 130.0 * d, 0.0, 'ANpi', 1)
    elseif k == 2 then
        set u = PS_Hero(i, 'Hpal', 100.0 * d, 0.0, 0, 0)
        call UnitAddItemById(u, 'clfm')
    elseif k == 3 then
        set u = PS_Hero(i, 'Hamg', 0.0, 600.0 * d, 'AHbz', 1)
        call PS_Aim(i, u, "blizzard")
    elseif k == 4 then
        set u = PS_Hero(i, 'Hblm', 0.0, 600.0 * d, 'AHfs', 1)
        call PS_Aim(i, u, "flamestrike")
    elseif k == 5 then
        set u = PS_Hero(i, 'Nplh', 600.0 * d, 0.0, 'ANrf', 1)
        call PS_Aim(i, u, "rainoffire")
    elseif k == 6 then
        set u = PS_Hero(i, 'Obla', 120.0 * d, 0.0, 'AOww', 1)
        call IssueImmediateOrder(u, "whirlwind")
    elseif k == 7 then
        set u = PS_Shield(i, 110.0 * d, 0.0)
    elseif k == 8 then
        set u = PS_Hero(i, 'Ofar', 0.0, 600.0 * d, 'AOeq', 1)
        call PS_Aim(i, u, "earthquake")
    elseif k == 9 then
        set u = PS_Hero(i, 'Ulic', 600.0 * d, 0.0, 'AUdd', 1)
        call PS_Aim(i, u, "deathanddecay")
    endif
    set ps_a[11] = u
    set u = null
    return ps_a[11]
endfunction

function PS_Cell takes integer i, string name, integer ka, integer kb, real delay, integer id returns nothing
    set ps_name[i] = name
    set ps_log[i] = ""
    set ps_buffs[i] = ""
    set ps_start[i] = 0.0
    set ps_kind[i] = kb
    set ps_delay[i] = delay
    set ps_target[i] = CreateUnit(Player(1), id, PS_X(i), PS_Y(i), 270.0)
    if not IsUnitType(ps_target[i], UNIT_TYPE_STRUCTURE) then
        call UnitAddAbility(ps_target[i], 'Abun')
        call SetUnitAcquireRange(ps_target[i], 0.0)
        call IssueImmediateOrder(ps_target[i], "holdposition")
    endif
    call TriggerRegisterUnitEvent(ps_hits, ps_target[i], EVENT_UNIT_DAMAGED)
    set ps_a[i] = PS_Source(i, ka, 1.0)
endfunction

function PS_Buff takes integer i, integer id, string name returns nothing
    if GetUnitAbilityLevel(ps_a[i], id) > 0 then
        set ps_buffs[i] = ps_buffs[i] + " " + name
    endif
endfunction

function PS_Poll takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 10
        if ps_start[i] == 0.0 and PS_Now() >= ps_delay[i] then
            set ps_start[i] = PS_Now()
            if ps_kind[i] >= 0 then
                set ps_b[i] = PS_Source(i, ps_kind[i], -1.0)
            endif
        elseif ps_start[i] > 0.0 and ps_buffs[i] == "" and PS_Now() >= ps_start[i] + 2.5 then
            set ps_buffs[i] = " :"
            call PS_Buff(i, 'BEim', "BEim")
            call PS_Buff(i, 'BEia', "BEia")
            call PS_Buff(i, 'BNpi', "BNpi")
            call PS_Buff(i, 'BIcf', "BIcf")
            call PS_Buff(i, 'BOww', "BOww")
            call PS_Buff(i, 'BOwd', "BOwd")
            call PS_Buff(i, 'Blsh', "Blsh")
            call PS_Buff(i, 'Blsa', "Blsa")
        endif
        set i = i + 1
    endloop
endfunction

function PS_End takes nothing returns nothing
    local integer i = 0
    call DestroyTimer(GetExpiredTimer())
    loop
        exitwhen i > 10
        call Preload("PROBE " + ps_name[i] + " +" + R2SW(ps_delay[i], 1, 2) + " | a " + I2S(ps_hita[i]) + " b " + I2S(ps_hitb[i]) + " ? " + I2S(ps_other[i]) + " sum " + R2SW(ps_sum[i], 1, 0) + " |" + ps_log[i] + " |" + ps_buffs[i])
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("pulse-stack.txt")
endfunction

function PS_Begin takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call TimerStart(ps_clock, 1000.0, false, null)
    call PS_Cell(0, "Immolation twice", 0, 0, 2.4, 'hkni')
    call PS_Cell(1, "Immolation and a permanent one", 0, 1, 2.4, 'hkni')
    call PS_Cell(2, "Immolation and a Cloak of Flames", 0, 2, 2.4, 'hkni')
    call PS_Cell(3, "Blizzard twice", 3, 3, 0.4, 'hkni')
    call PS_Cell(4, "Flame Strike twice", 4, 4, 0.15, 'hkni')
    call PS_Cell(5, "Rain of Fire twice", 5, 5, 0.4, 'hkni')
    call PS_Cell(6, "Bladestorm twice", 6, 6, 0.1, 'hkni')
    call PS_Cell(7, "Lightning Shield twice", 7, 7, 1.2, 'hkni')
    call PS_Cell(8, "Earthquake twice", 8, 8, 0.4, 'hhou')
    call PS_Cell(9, "Death and Decay twice", 9, 9, 0.4, 'hkni')
    call PS_Cell(10, "Immolation 10 and 20", 10, 10, 2.4, 'hkni')
    call TimerStart(CreateTimer(), 0.01, true, function PS_Poll)
    call TimerStart(CreateTimer(), 13.0, false, function PS_End)
endfunction

function Probe_Start takes nothing returns nothing
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call PreloadGenClear()
    call PreloadGenStart()
    set ps_clock = CreateTimer()
    set ps_hits = CreateTrigger()
    call TriggerAddAction(ps_hits, function PS_Hit)
    call TimerStart(CreateTimer(), 1.0, false, function PS_Begin)
endfunction

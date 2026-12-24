// PROBE (#3202): which of two sources of the same repeated area damage a unit takes when the second is stronger or weaker.
// Each cell has a target that cannot act, source a at once and source b a set delay later. "1 3" are the ranks of a and b.
// Rows: the case | hits by a and by b within 12 s of b's start, life lost | the first twelve hits from b's start on, as
// seconds, amount and source.
// Run: tools/oww.py parity pulse-ranks --ensure --timeout 200 --stock <flat map>
//
// globals
//     timer prk_clock = null
//     unit array prk_t
//     unit array prk_a
//     unit array prk_b
//     string array prk_name
//     string array prk_log
//     integer array prk_kind
//     integer array prk_rank
//     integer array prk_na
//     integer array prk_nb
//     real array prk_delay
//     real array prk_start
//     real array prk_sum
//     integer prk_n = 0
// endglobals

function PRK_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function PRK_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function PRK_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("pulse-ranks.txt")
endfunction

function PRK_X takes integer i returns real
    return -2250.0 + 1500.0 * ModuloInteger(i, 4)
endfunction

function PRK_Y takes integer i returns real
    return 1500.0 - 1500.0 * (i / 4)
endfunction

function PRK_Hit takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    local string by = "?"
    if prk_start[i] < 0.0 or GetEventDamage() <= 0.0 or TimerGetElapsed(prk_clock) - prk_start[i] > 12.0 then
        return
    endif
    if GetEventDamageSource() == prk_a[i] then
        set by = "a"
        set prk_na[i] = prk_na[i] + 1
    elseif GetEventDamageSource() == prk_b[i] then
        set by = "b"
        set prk_nb[i] = prk_nb[i] + 1
    endif
    set prk_sum[i] = prk_sum[i] + GetEventDamage()
    if prk_na[i] + prk_nb[i] <= 12 then
        set prk_log[i] = prk_log[i] + " " + R2SW(TimerGetElapsed(prk_clock) - prk_start[i], 1, 2) + "=" + R2SW(GetEventDamage(), 1, 0) + by
    endif
endfunction

function PRK_Hero takes integer i, integer id, real dx, real dy, integer skill, integer rank returns unit
    local unit u = CreateUnit(Player(0), id, PRK_X(i) + dx, PRK_Y(i) + dy, 0.0)
    local integer k = 0
    call UnitRemoveAbility(u, 'Aatk')
    call SetHeroLevel(u, 10, false)
    loop
        exitwhen k >= rank
        call SelectHeroSkill(u, skill)
        set k = k + 1
    endloop
    call SetUnitState(u, UNIT_STATE_MANA, 1000.0)
    return u
endfunction

function PRK_Source takes integer i, integer k, integer rank, real d returns unit
    local unit u = null
    if k == 0 then
        set u = PRK_Hero(i, 'Edem', 130.0 * d, 0.0, 'AEim', rank)
        call IssueImmediateOrder(u, "immolation")
    elseif k == 1 then
        set u = PRK_Hero(i, 'Hamg', 0.0, 550.0 * d, 'AHbz', rank)
        call IssuePointOrder(u, "blizzard", PRK_X(i), PRK_Y(i))
    elseif k == 2 then
        set u = PRK_Hero(i, 'Hblm', 0.0, 550.0 * d, 'AHfs', rank)
        call IssuePointOrder(u, "flamestrike", PRK_X(i), PRK_Y(i))
    elseif k == 3 then
        set u = PRK_Hero(i, 'Nplh', 0.0, 550.0 * d, 'ANrf', rank)
        call IssuePointOrder(u, "rainoffire", PRK_X(i), PRK_Y(i))
    elseif k == 4 then
        set u = PRK_Hero(i, 'Ofar', 0.0, 600.0 * d, 'AOeq', rank)
        call IssuePointOrder(u, "earthquake", PRK_X(i), PRK_Y(i))
    elseif k == 5 then
        set u = PRK_Hero(i, 'Emoo', 0.0, 300.0 * d, 'AEsf', rank)
        call IssueImmediateOrder(u, "starfall")
    elseif k == 6 then
        set u = PRK_Hero(i, 'Nfir', 0.0, 550.0 * d, 'ANvc', rank)
        call IssuePointOrder(u, "volcano", PRK_X(i), PRK_Y(i))
    endif
    return u
endfunction

function PRK_Cell takes string name, integer k, integer ra, integer rb, real delay, integer id returns nothing
    local trigger t = CreateTrigger()
    local integer i = prk_n
    set prk_n = prk_n + 1
    set prk_t[i] = CreateUnit(Player(1), id, PRK_X(i), PRK_Y(i), 270.0)
    call UnitRemoveAbility(prk_t[i], 'Aatk')
    call UnitRemoveAbility(prk_t[i], 'Amov')
    call SetUnitUserData(prk_t[i], i)
    call TriggerRegisterUnitEvent(t, prk_t[i], EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function PRK_Hit)
    set prk_name[i] = name + " " + I2S(ra) + " " + I2S(rb)
    set prk_log[i] = ""
    set prk_kind[i] = k
    set prk_rank[i] = rb
    set prk_delay[i] = delay
    set prk_start[i] = -1.0
    set prk_a[i] = PRK_Source(i, k, ra, 1.0)
endfunction

function PRK_Poll takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= prk_n
        if prk_start[i] < 0.0 and TimerGetElapsed(prk_clock) >= prk_delay[i] then
            set prk_start[i] = TimerGetElapsed(prk_clock)
            set prk_b[i] = PRK_Source(i, prk_kind[i], prk_rank[i], -1.0)
        endif
        set i = i + 1
    endloop
endfunction

function PRK_Rows takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= prk_n
        call Preload("PROBE " + prk_name[i] + " | a " + I2S(prk_na[i]) + " b " + I2S(prk_nb[i]) + " sum " + R2SW(prk_sum[i], 1, 0) + " |" + prk_log[i])
        set i = i + 1
    endloop
    call PRK_End()
endfunction

function PRK_Run takes nothing returns nothing
    set prk_clock = CreateTimer()
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, false)
    call TimerStart(prk_clock, 100.0, false, null)
    call PRK_Cell("immolation", 0, 3, 1, 2.4, 'hkni')
    call PRK_Cell("blizzard", 1, 1, 3, 1.7, 'hkni')
    call PRK_Cell("blizzard", 1, 3, 1, 1.7, 'hkni')
    call PRK_Cell("flamestrike", 2, 1, 3, 0.4, 'hkni')
    call PRK_Cell("rainoffire", 3, 1, 3, 1.7, 'hkni')
    call PRK_Cell("rainoffire", 3, 3, 1, 1.7, 'hkni')
    call PRK_Cell("earthquake", 4, 1, 1, 1.4, 'hbar')
    call PRK_Cell("starfall", 5, 1, 1, 0.7, 'hkni')
    call PRK_Cell("volcano", 6, 1, 1, 0.7, 'hkni')
    call TimerStart(CreateTimer(), 0.05, true, function PRK_Poll)
    call TimerStart(CreateTimer(), 20.0, false, function PRK_Rows)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function PRK_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function PRK_Run)
endfunction

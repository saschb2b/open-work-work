//===========================================================================
// PROBE (#3129): whom Tranquility heals, how fast with other data, and what happens at the edge of its area and at its
// end. Lost Temple without its creeps. Scenes of 7 s: a caster is ordered at 0 s, every target is read each 0.02 s.
// Needs three abilities of code AEtq (5 s unless given): XTqa DataA 100, DataB 0.5, DataC 0.5, 3 s;
// XTqb DataA 40, DataB 2, DataC 0.25; XTqc DataA 40, DataB 1, DataC 0, 2 s.
// Run with --import war3map.w3a=FILE holding the three.
// Rows: scene, target | + healing starts, - healing stops, B its buff AEtr comes, b it goes, each with its time |
// life gained in all.
// globals
//     unit ta_caster = null
//     unit ta_second = null
//     unit array ta_unit
//     string array ta_name
//     string array ta_log
//     boolean array ta_on
//     boolean array ta_buff
//     real array ta_life
//     real array ta_first
//     integer ta_count = 0
//     integer ta_at = 0
//     integer ta_step = 0
//     integer ta_put = 0
//     timer ta_late = null
//     string ta_scene = ""
//     timer ta_clock = null
// endglobals
//===========================================================================
function TA_Time takes nothing returns string
    return R2SW(TimerGetElapsed(ta_clock), 1, 2)
endfunction

function TA_Poll takes nothing returns nothing
    local integer i = 0
    local real now
    local boolean on
    loop
        exitwhen i >= ta_count
        set now = GetWidgetLife(ta_unit[i])
        set on = now - ta_life[i] > 0.1
        if on != ta_on[i] then
            set ta_on[i] = on
            if on then
                set ta_log[i] = ta_log[i] + " +" + TA_Time()
            else
                set ta_log[i] = ta_log[i] + " -" + TA_Time()
            endif
        endif
        set ta_life[i] = now
        set on = GetUnitAbilityLevel(ta_unit[i], 'AEtr') > 0
        if on != ta_buff[i] then
            set ta_buff[i] = on
            if on then
                set ta_log[i] = ta_log[i] + " B" + TA_Time()
            else
                set ta_log[i] = ta_log[i] + " b" + TA_Time()
            endif
        endif
        set i = i + 1
    endloop
endfunction

function TA_Track takes string name, unit u returns unit
    call SetUnitState(u, UNIT_STATE_LIFE, GetUnitState(u, UNIT_STATE_MAX_LIFE) * 0.2)
    set ta_unit[ta_count] = u
    set ta_name[ta_count] = name
    set ta_log[ta_count] = ""
    set ta_on[ta_count] = false
    set ta_buff[ta_count] = false
    set ta_life[ta_count] = GetWidgetLife(u)
    set ta_first[ta_count] = ta_life[ta_count]
    set ta_count = ta_count + 1
    return u
endfunction

function TA_Add takes string name, integer owner, integer id, real dx, real dy returns unit
    local unit u = CreateUnit(Player(owner), id, -2700.0 + dx, -3000.0 + dy, 0.0)
    call UnitAddAbility(u, 'Abun')
    return TA_Track(name, u)
endfunction

function TA_Cast takes string name, integer skill returns unit
    local unit u
    set ta_scene = name
    if skill == 'AEtq' then
        set u = CreateUnit(Player(0), 'Ekee', -2700.0, -3000.0, 180.0)
        call SetHeroLevel(u, 6, false)
        call SelectHeroSkill(u, skill)
    else
        set u = CreateUnit(Player(0), 'hsor', -2700.0, -3000.0, 180.0)
        call UnitAddAbility(u, skill)
    endif
    call UnitAddAbility(u, 'Abun')
    call SetUnitState(u, UNIT_STATE_MANA, 1000.0)
    call IssueImmediateOrder(u, "tranquility")
    set ta_caster = u
    return u
endfunction

function TA_Kinds takes nothing returns nothing
    call TA_Add("Knight", 0, 'hkni', 200.0, 0.0)
    call TA_Add("Farm", 0, 'hhou', -320.0, 320.0)
    call TA_Add("Siege Engine", 0, 'hmtt', 0.0, 250.0)
    call TA_Add("Ghoul", 0, 'ugho', 0.0, -200.0)
    call TA_Add("Faerie Dragon", 0, 'efdr', 250.0, 250.0)
    call TA_Add("Healing Ward", 0, 'ohwd', 250.0, -250.0)
    call TA_Add("Gryphon Rider", 0, 'hgry', -250.0, -250.0)
endfunction

// The four Knights of scene 11 go into the area a quarter second apart.
function TA_PutIn takes nothing returns nothing
    call SetUnitX(ta_unit[ta_put], -2500.0)
    set ta_put = ta_put + 1
    if ta_put < 4 then
        call TimerStart(ta_late, 0.25, false, function TA_PutIn)
    endif
endfunction

function TA_Start takes integer n returns boolean
    local unit u
    if n == 1 then
        call TA_Kinds()
        call TA_Cast("stock", 'AEtq')
        call TA_Track("the caster", ta_caster)
    elseif n == 2 then
        call TA_Add("Knight of a passive player", 2, 'hkni', 200.0, 0.0)
        call TA_Add("Knight of an enemy", 1, 'hkni', 0.0, 250.0)
        call TA_Add("Knight of Neutral Passive", PLAYER_NEUTRAL_PASSIVE, 'hkni', 0.0, -200.0)
        set u = TA_Add("hidden Knight", 0, 'hkni', 250.0, 250.0)
        call ShowUnit(u, false)
        set u = TA_Add("invulnerable Knight", 0, 'hkni', -250.0, -250.0)
        call SetUnitInvulnerable(u, true)
        set u = TA_Add("paused Knight", 0, 'hkni', 300.0, 0.0)
        call PauseUnit(u, true)
        call TA_Cast("stock", 'AEtq')
    elseif n == 3 then
        call TA_Add("Knight", 0, 'hkni', 200.0, 0.0)
        call TA_Add("Farm", 0, 'hhou', -320.0, 320.0)
        call TA_Cast("100, 0.5, 0.5, 3 s", 'XTqa')
    elseif n == 4 then
        call TA_Add("Knight", 0, 'hkni', 200.0, 0.0)
        call TA_Add("Farm", 0, 'hhou', -320.0, 320.0)
        call TA_Cast("40, 2, 0.25, 5 s", 'XTqb')
    elseif n == 5 then
        call TA_Add("Knight", 0, 'hkni', 200.0, 0.0)
        call TA_Add("Farm", 0, 'hhou', -320.0, 320.0)
        call TA_Cast("40, 1, 0, 2 s", 'XTqc')
    elseif n == 6 then
        call TA_Add("Knight", 0, 'hkni', 200.0, 0.0)
        set ta_second = TA_Cast("", 'AEtq')
        call TA_Cast("two stock", 'AEtq')
    elseif n == 7 then
        call TA_Add("Knight put in at 2 and out at 4", 0, 'hkni', 1500.0, 0.0)
        call TA_Add("Knight put out at 2 and in at 4", 0, 'hkni', 200.0, 0.0)
        call TA_Cast("stock", 'AEtq')
    elseif n == 8 then
        call TA_Add("Knight, caster stopped at 4", 0, 'hkni', 200.0, 0.0)
        call TA_Cast("stock", 'AEtq')
    elseif n == 9 then
        call TA_Add("Knight, caster killed at 4", 0, 'hkni', 200.0, 0.0)
        call TA_Cast("stock", 'AEtq')
    elseif n == 10 then
        call TA_Add("Knight at 880", 0, 'hkni', 880.0, 0.0)
        call TA_Add("Knight at 910", 0, 'hkni', 0.0, 910.0)
        call TA_Add("Knight at 925", 0, 'hkni', 0.0, -925.0)
        call TA_Add("Knight at 950", 0, 'hkni', -950.0, 0.0)
        call TA_Cast("stock", 'AEtq')
    elseif n == 11 then
        call TA_Add("Knight put in at 1.05", 0, 'hkni', 1500.0, 0.0)
        call TA_Add("Knight put in at 1.30", 0, 'hkni', 1500.0, 200.0)
        call TA_Add("Knight put in at 1.55", 0, 'hkni', 1500.0, -200.0)
        call TA_Add("Knight put in at 1.80", 0, 'hkni', 1500.0, 400.0)
        call TimerStart(ta_late, 1.05, false, function TA_PutIn)
        call TA_Cast("stock", 'AEtq')
    elseif n == 12 then
        call TA_Add("Knight, a second cast ordered at 2, the first stopped at 4", 0, 'hkni', 200.0, 0.0)
        call TA_Cast("two stock", 'AEtq')
    elseif n == 13 then
        call TA_Add("Knight, a second cast ordered at 2 and stopped at 4", 0, 'hkni', 200.0, 0.0)
        call TA_Cast("two stock", 'AEtq')
    elseif n == 14 then
        call TA_Add("banished Knight", 0, 'hkni', 200.0, 0.0)
        call TA_Add("Knight, buffs removed at 4", 0, 'hkni', 0.0, 250.0)
        call TA_Add("Knight, AEtr removed at 4", 0, 'hkni', 0.0, -250.0)
        set ta_second = CreateUnit(Player(0), 'hsor', -2200.0, -3000.0, 180.0)
        call UnitAddAbility(ta_second, 'ACbn')
        call SetUnitState(ta_second, UNIT_STATE_MANA, 200.0)
        call IssueTargetOrder(ta_second, "banish", ta_unit[0])
        call TA_Cast("stock", 'AEtq')
    else
        return false
    endif
    set u = null
    return true
endfunction

function TA_Beat takes nothing returns nothing
    local integer i = 0
    set ta_step = ta_step + 1
    if ta_step == 2 and ta_at == 7 then
        call SetUnitX(ta_unit[0], -2400.0)
        call SetUnitX(ta_unit[1], -1200.0)
    elseif ta_step == 4 and ta_at == 7 then
        call SetUnitX(ta_unit[0], -1200.0)
        call SetUnitX(ta_unit[1], -2400.0)
    elseif ta_step == 4 and ta_at == 8 then
        call IssueImmediateOrder(ta_caster, "stop")
    elseif ta_step == 4 and ta_at == 9 then
        call KillUnit(ta_caster)
    endif
    if ta_step == 2 and (ta_at == 12 or ta_at == 13) then
        set ta_second = ta_caster
        call TA_Cast("two stock", 'AEtq')
    elseif ta_step == 4 and ta_at == 12 then
        call IssueImmediateOrder(ta_second, "stop")
    elseif ta_step == 4 and ta_at == 13 then
        call IssueImmediateOrder(ta_caster, "stop")
    elseif ta_step == 4 and ta_at == 14 then
        call UnitRemoveBuffs(ta_unit[1], true, true)
        call UnitRemoveAbility(ta_unit[2], 'AEtr')
    endif
    if ta_step < 7 and ta_at > 0 then
        return
    endif
    loop
        exitwhen i >= ta_count
        call Preload("PROBE " + ta_scene + ", " + ta_name[i] + " |" + ta_log[i] + " | " + R2SW(ta_life[i] - ta_first[i], 1, 1))
        call RemoveUnit(ta_unit[i])
        set i = i + 1
    endloop
    if ta_caster != null then
        call RemoveUnit(ta_caster)
        set ta_caster = null
    endif
    if ta_second != null then
        call RemoveUnit(ta_second)
        set ta_second = null
    endif
    set ta_count = 0
    set ta_step = 0
    set ta_at = ta_at + 1
    call TimerStart(ta_clock, 100.0, false, null)
    if not TA_Start(ta_at) then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("tranquility-area.txt")
    endif
endfunction

function TA_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function TA_Remove)
    call DestroyGroup(g)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(0), Player(2), bj_ALLIANCE_ALLIED)
    call SetPlayerAllianceStateBJ(Player(2), Player(0), bj_ALLIANCE_ALLIED)
    set ta_clock = CreateTimer()
    set ta_late = CreateTimer()
    call TimerStart(ta_clock, 100.0, false, null)
    call TimerStart(CreateTimer(), 0.02, true, function TA_Poll)
    call TimerStart(CreateTimer(), 1.0, true, function TA_Beat)
    set g = null
endfunction

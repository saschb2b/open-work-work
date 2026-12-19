//===========================================================================
// PROBE (#3114): where a held beat goes on after the unpause: the rest of its interval, or a whole one?
// Needs open flat ground of 7000 by 5000 around the middle: run it on an empty map (docs/retail-measurement.md, "A probe
// map") with --stock. Twelve cells at once; each target is paused a set time after the first hit of its buff.
// Rows: spell, pause begins and ends (seconds after the first hit) | the hits from the first to the pause | the hits while
// it is paused | the hits after it, as seconds from the unpause | when the buff ended, from the unpause.
// globals
//     unit array hp_target
//     unit array hp_caster
//     string array hp_name
//     string array hp_order
//     string array hp_log0
//     string array hp_log1
//     string array hp_log2
//     integer array hp_buff
//     integer array hp_state
//     integer array hp_count
//     real array hp_first
//     real array hp_from
//     real array hp_len
//     real array hp_off
//     timer hp_clock = null
// endglobals
//===========================================================================
function HP_Now takes nothing returns real
    return TimerGetElapsed(hp_clock)
endfunction

function HP_Hit takes nothing returns nothing
    local integer i = 0
    local real t
    loop
        exitwhen i > 11 or GetTriggerUnit() == hp_target[i]
        set i = i + 1
    endloop
    if i > 11 or GetEventDamage() <= 0.0 then
        return
    endif
    if hp_first[i] == 0.0 then
        set hp_first[i] = HP_Now()
    endif
    set t = HP_Now() - hp_first[i]
    if hp_state[i] == 0 then
        set hp_log0[i] = hp_log0[i] + " " + R2SW(t, 1, 2)
    elseif hp_state[i] == 1 then
        set hp_log1[i] = hp_log1[i] + " " + R2SW(t, 1, 2)
    elseif hp_count[i] < 6 then
        set hp_count[i] = hp_count[i] + 1
        set hp_log2[i] = hp_log2[i] + " " + R2SW(t - hp_from[i] - hp_len[i], 1, 2)
    endif
endfunction

function HP_Poll takes nothing returns nothing
    local integer i = 0
    local real t
    loop
        exitwhen i > 11
        set t = HP_Now() - hp_first[i]
        if hp_first[i] > 0.0 then
            if hp_state[i] == 0 and t >= hp_from[i] then
                set hp_state[i] = 1
                call PauseUnit(hp_target[i], true)
            elseif hp_state[i] == 1 and t >= hp_from[i] + hp_len[i] then
                set hp_state[i] = 2
                call PauseUnit(hp_target[i], false)
            elseif hp_state[i] == 2 and hp_off[i] == 0.0 and GetUnitAbilityLevel(hp_target[i], hp_buff[i]) == 0 then
                set hp_off[i] = t - hp_from[i] - hp_len[i]
            endif
        endif
        set i = i + 1
    endloop
endfunction

function HP_Scene takes integer i, string name, integer id, integer skill, integer buff, string order, real from, real len returns nothing
    local trigger t = CreateTrigger()
    local real x = -3000.0 + 2000.0 * I2R(ModuloInteger(i, 4))
    local real y = -2000.0 + 2000.0 * I2R(i / 4)
    set hp_name[i] = name
    set hp_order[i] = order
    set hp_buff[i] = buff
    set hp_from[i] = from
    set hp_len[i] = len
    set hp_log0[i] = ""
    set hp_log1[i] = ""
    set hp_log2[i] = ""
    set hp_target[i] = CreateUnit(Player(1), 'hkni', x, y, 270.0)
    call UnitAddAbility(hp_target[i], 'Abun')
    call SetUnitAcquireRange(hp_target[i], 0.0)
    call IssueImmediateOrder(hp_target[i], "holdposition")
    call TriggerRegisterUnitEvent(t, hp_target[i], EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function HP_Hit)
    set hp_caster[i] = CreateUnit(Player(0), id, x + 300.0, y, 180.0)
    call UnitAddAbility(hp_caster[i], 'Abun')
    if IsUnitType(hp_caster[i], UNIT_TYPE_HERO) then
        call SetHeroLevel(hp_caster[i], 10, false)
        call SelectHeroSkill(hp_caster[i], skill)
    else
        call UnitAddAbility(hp_caster[i], skill)
    endif
    call SetUnitState(hp_caster[i], UNIT_STATE_MANA, 1000.0)
    set t = null
endfunction

function HP_End takes nothing returns nothing
    local integer i = 0
    call DestroyTimer(GetExpiredTimer())
    loop
        exitwhen i > 11
        call Preload("PROBE " + hp_name[i] + " " + R2SW(hp_from[i], 1, 2) + "-" + R2SW(hp_from[i] + hp_len[i], 1, 2) + " |" + hp_log0[i] + " |" + hp_log1[i] + " |" + hp_log2[i] + " | " + R2SW(hp_off[i], 1, 2))
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("held-phase.txt")
endfunction

function HP_Begin takes nothing returns nothing
    local integer i = 0
    call DestroyTimer(GetExpiredTimer())
    call TimerStart(hp_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.01, true, function HP_Poll)
    loop
        exitwhen i > 11
        if not IssueTargetOrder(hp_caster[i], hp_order[i], hp_target[i]) then
            set hp_name[i] = hp_name[i] + " (refused)"
        endif
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 22.0, false, function HP_End)
endfunction

function Probe_Start takes nothing returns nothing
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    set hp_clock = CreateTimer()
    call PreloadGenClear()
    call PreloadGenStart()
    call HP_Scene(0, "Unholy Frenzy", 'hsor', 'ACuf', 'BUhf', "unholyfrenzy", 2.2, 2.25)
    call HP_Scene(1, "Unholy Frenzy", 'hsor', 'ACuf', 'BUhf', "unholyfrenzy", 2.5, 2.25)
    call HP_Scene(2, "Unholy Frenzy", 'hsor', 'ACuf', 'BUhf', "unholyfrenzy", 2.8, 2.25)
    call HP_Scene(3, "Unholy Frenzy", 'hsor', 'ACuf', 'BUhf', "unholyfrenzy", 2.1, 0.3)
    call HP_Scene(4, "Unholy Frenzy", 'hsor', 'ACuf', 'BUhf', "unholyfrenzy", 2.85, 0.3)
    call HP_Scene(5, "Unholy Frenzy", 'hsor', 'ACuf', 'BUhf', "unholyfrenzy", 2.5, 1.25)
    call HP_Scene(6, "Shadow Strike", 'Ewar', 'AEsh', 'BEsh', "shadowstrike", 4.0, 1.0)
    call HP_Scene(7, "Shadow Strike", 'Ewar', 'AEsh', 'BEsh', "shadowstrike", 5.5, 1.0)
    call HP_Scene(8, "Acid Bomb", 'Nalc', 'ANab', 'BNab', "acidbomb", 2.5, 2.25)
    call HP_Scene(9, "Acid Bomb", 'Nalc', 'ANab', 'BNab', "acidbomb", 2.1, 0.3)
    call HP_Scene(10, "Entangling Roots", 'Ekee', 'AEer', 'BEer', "entanglingroots", 2.5, 2.25)
    call HP_Scene(11, "Doom", 'Nplh', 'ANdo', 'BNdo', "doom", 2.5, 2.25)
    call TimerStart(CreateTimer(), 2.0, false, function HP_Begin)
endfunction

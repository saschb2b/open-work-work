//===========================================================================
// PROBE (#3114, #3115): damage, healing and mana over time on a unit that is paused, stunned, invulnerable or hidden.
// Needs open flat ground of 10000 by 9000 around the middle: run it on an empty map (docs/retail-measurement.md, "A probe
// map") with --stock. Twelve cells at a time, 13 s each: an effect starts at 0 s on a Knight (a Sorceress where mana is
// watched), the state begins at 3 s and ends at 7 s.
// Rows: effect, state | life (or mana) each second from 2 s to 12 s, * while the effect's buff is on | damage events before,
// during and after the state, and the last one's amount and source (c the caster, t the target itself, 0 nobody, ? other).
// globals
//     unit array ht_target
//     unit array ht_caster
//     unit array ht_helper
//     string array ht_row
//     string array ht_name
//     string array ht_last
//     integer array ht_buff
//     integer array ht_before
//     integer array ht_during
//     integer array ht_after
//     boolean array ht_mana
//     integer ht_at = 0
//     integer ht_sec = 0
//     integer ht_used = 0
//     integer ht_state = 0
//     trigger ht_hits = null
//     unit ht_new = null
// endglobals
//===========================================================================
function HT_X takes integer i returns real
    return -4100.0 + 2500.0 * I2R(ModuloInteger(i, 4))
endfunction

function HT_Y takes integer i returns real
    return -3400.0 + 2900.0 * I2R(i / 4)
endfunction

function HT_Hit takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local unit s = GetEventDamageSource()
    local integer i = 0
    local string by = "?"
    loop
        exitwhen i > 11 or u == ht_target[i]
        set i = i + 1
    endloop
    if ht_sec < 3 then
        set ht_before[i] = ht_before[i] + 1
    elseif ht_sec < 7 then
        set ht_during[i] = ht_during[i] + 1
    else
        set ht_after[i] = ht_after[i] + 1
    endif
    if s == null then
        set by = "0"
    elseif s == ht_caster[i] then
        set by = "c"
    elseif s == u then
        set by = "t"
    endif
    set ht_last[i] = R2SW(GetEventDamage(), 1, 1) + by
    set u = null
    set s = null
endfunction

function HT_Target takes integer i, integer owner, integer id returns nothing
    set ht_target[i] = CreateUnit(Player(owner), id, HT_X(i), HT_Y(i), 270.0)
    call UnitAddAbility(ht_target[i], 'Abun')
    call SetUnitAcquireRange(ht_target[i], 0.0)
    call IssueImmediateOrder(ht_target[i], "holdposition")
    call TriggerRegisterUnitEvent(ht_hits, ht_target[i], EVENT_UNIT_DAMAGED)
endfunction

function HT_Caster takes integer i, integer id, real gap, integer skill returns unit
    local unit u = CreateUnit(Player(0), id, HT_X(i) + gap, HT_Y(i), 180.0)
    set ht_caster[i] = u
    call UnitAddAbility(u, 'Abun')
    if IsUnitType(u, UNIT_TYPE_HERO) then
        call SetHeroLevel(u, 6, false)
        call SelectHeroSkill(u, skill)
    elseif skill != 0 then
        call UnitAddAbility(u, skill)
    endif
    call SetUnitState(u, UNIT_STATE_MANA, 1000.0)
    set ht_new = u
    set u = null
    return ht_new
endfunction

function HT_At takes integer i, integer id, integer skill, string order returns nothing
    call IssueTargetOrder(HT_Caster(i, id, 300.0, skill), order, ht_target[i])
endfunction

function HT_Point takes integer i, integer id, integer skill, string order returns nothing
    call IssuePointOrder(HT_Caster(i, id, 500.0, skill), order, HT_X(i), HT_Y(i))
endfunction

// Starts effect `n` in cell `i`; its name.
function HT_Start takes integer i, integer n returns string
    if n >= 18 then
        call HT_Target(i, 0, 'hkni')
        call SetWidgetLife(ht_target[i], 300.0)
    elseif n == 12 then
        call HT_Target(i, 1, 'hsor')
        set ht_mana[i] = true
    else
        call HT_Target(i, 1, 'hkni')
    endif
    if n == 0 then
        call IssueImmediateOrder(HT_Caster(i, 'Edem', 130.0, 'AEim'), "immolation")
        return "Immolation"
    elseif n == 1 then
        set ht_buff[i] = 'BNrd'
        call HT_Point(i, 'Nplh', 'ANrf', "rainoffire")
        return "Rain of Fire"
    elseif n == 2 then
        call HT_Point(i, 'Hblm', 'AHfs', "flamestrike")
        return "Flame Strike"
    elseif n == 3 then
        call HT_Point(i, 'Hamg', 'AHbz', "blizzard")
        return "Blizzard"
    elseif n == 4 then
        set ht_buff[i] = 'Bspo'
        call UnitRemoveAbility(HT_Caster(i, 'edry', 300.0, 0), 'Abun')
        call IssueTargetOrder(ht_caster[i], "attack", ht_target[i])
        return "Slow Poison"
    elseif n == 5 then
        set ht_buff[i] = 'Bpoi'
        call UnitRemoveAbility(HT_Caster(i, 'owyv', 300.0, 0), 'Abun')
        call IssueTargetOrder(ht_caster[i], "attack", ht_target[i])
        return "Envenomed Spears"
    elseif n == 6 then
        set ht_buff[i] = 'BEsh'
        call HT_At(i, 'Ewar', 'AEsh', "shadowstrike")
        return "Shadow Strike"
    elseif n == 7 then
        set ht_buff[i] = 'BEer'
        call HT_At(i, 'Ekee', 'AEer', "entanglingroots")
        return "Entangling Roots"
    elseif n == 8 then
        set ht_buff[i] = 'BNab'
        call HT_At(i, 'Nalc', 'ANab', "acidbomb")
        return "Acid Bomb"
    elseif n == 9 then
        set ht_buff[i] = 'BNpa'
        call HT_At(i, 'hsor', 'ACpa', "parasite")
        return "Parasite"
    elseif n == 10 then
        set ht_buff[i] = 'Bapl'
        call HT_Caster(i, 'uabo', 130.0, 0)
        return "Disease Cloud"
    elseif n == 11 then
        call HT_At(i, 'Nbrn', 'ANdr', "drain")
        return "Life Drain"
    elseif n == 12 then
        call HT_At(i, 'Hblm', 'AHdr', "drain")
        return "Siphon Mana"
    elseif n == 13 then
        call HT_Point(i, 'Ulic', 'AUdd', "deathanddecay")
        return "Death and Decay"
    elseif n == 14 then
        set ht_buff[i] = 'BNdo'
        call HT_At(i, 'Nplh', 'ANdo', "doom")
        return "Doom"
    elseif n == 15 then
        set ht_buff[i] = 'BUhf'
        call HT_At(i, 'hsor', 'ACuf', "unholyfrenzy")
        return "Unholy Frenzy"
    elseif n == 16 then
        set ht_buff[i] = 'Bpxf'
        call HT_Caster(i, 'hphx', 300.0, 0)
        return "Phoenix Fire"
    elseif n == 17 then
        set ht_buff[i] = 'BNso'
        call HT_At(i, 'Nfir', 'ANso', "soulburn")
        return "Soul Burn"
    elseif n == 18 then
        set ht_buff[i] = 'Brej'
        call HT_At(i, 'hsor', 'ACrj', "rejuvination")
        return "Rejuvenation"
    elseif n == 19 then
        call IssueImmediateOrder(HT_Caster(i, 'Ekee', 300.0, 'AEtq'), "tranquility")
        return "Tranquility"
    elseif n == 20 then
        call HT_Caster(i, 'ohwd', 200.0, 0)
        return "Healing Ward"
    elseif n == 21 then
        call HT_Caster(i, 'Udea', 300.0, 'AUau')
        return "Unholy Aura"
    elseif n == 22 then
        call HT_Caster(i, 'nfoh', 300.0, 0)
        return "Fountain of Health"
    elseif n == 23 then
        call HT_Caster(i, 'Hpal', 100.0, 0)
        set ht_buff[i] = 'BIrl'
        call UnitUseItemTarget(ht_caster[i], UnitAddItemById(ht_caster[i], 'hslv'), ht_target[i])
        return "Healing Salve"
    elseif n == 24 then
        call RemoveUnit(ht_target[i])
        call HT_Target(i, 0, 'hphx')
        return "Phoenix's drain"
    elseif n == 25 then
        call RemoveUnit(ht_target[i])
        call HT_Target(i, 0, 'hsor')
        call SetUnitState(ht_target[i], UNIT_STATE_MANA, 20.0)
        set ht_mana[i] = true
        call HT_Caster(i, 'Hamg', 300.0, 'AHab')
        return "Brilliance Aura"
    endif
    call RemoveUnit(ht_target[i])
    call HT_Target(i, 0, 'hkni')
    call SetWidgetLife(ht_target[i], 300.0)
    call UnitAddAbility(ht_target[i], 'Arel')
    return "Ring of Regeneration"
endfunction

function HT_State takes integer i, boolean on returns nothing
    local unit u = ht_target[i]
    if ht_state == 1 then
        call PauseUnit(u, on)
    elseif ht_state == 2 and on then
        set ht_helper[i] = CreateUnit(Player(2), 'hsor', HT_X(i), HT_Y(i) + 300.0, 270.0)
        call UnitAddAbility(ht_helper[i], 'Abun')
        call UnitAddAbility(ht_helper[i], 'ACtb')
        call IssueTargetOrder(ht_helper[i], "creepthunderbolt", u)
    elseif ht_state == 3 then
        call SetUnitInvulnerable(u, on)
    elseif ht_state == 4 then
        call ShowUnit(u, not on)
    endif
    set u = null
endfunction

function HT_Wave takes nothing returns nothing
    local integer i = 0
    set ht_hits = CreateTrigger()
    call TriggerAddAction(ht_hits, function HT_Hit)
    set ht_used = 0
    loop
        exitwhen i > 11 or ht_at + i > 26
        set ht_buff[i] = 0
        set ht_mana[i] = false
        set ht_row[i] = ""
        set ht_last[i] = "-"
        set ht_before[i] = 0
        set ht_during[i] = 0
        set ht_after[i] = 0
        set ht_caster[i] = null
        set ht_name[i] = HT_Start(i, ht_at + i)
        set ht_used = i + 1
        set i = i + 1
    endloop
    set ht_sec = 0
endfunction

function HT_Sample takes integer i returns nothing
    local real v = GetUnitState(ht_target[i], UNIT_STATE_LIFE)
    if ht_mana[i] then
        set v = GetUnitState(ht_target[i], UNIT_STATE_MANA)
    endif
    set ht_row[i] = ht_row[i] + " " + R2SW(v, 1, 0)
    if ht_buff[i] != 0 and GetUnitAbilityLevel(ht_target[i], ht_buff[i]) > 0 then
        set ht_row[i] = ht_row[i] + "*"
    endif
endfunction

function HT_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function HT_Clear takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function HT_Remove)
    call DestroyGroup(g)
    set g = null
endfunction

function HT_StateName takes nothing returns string
    if ht_state == 1 then
        return " paused"
    elseif ht_state == 2 then
        return " stunned"
    elseif ht_state == 3 then
        return " invulnerable"
    elseif ht_state == 4 then
        return " hidden"
    endif
    return " free"
endfunction

function HT_Second takes nothing returns nothing
    local integer i = 0
    set ht_sec = ht_sec + 1
    loop
        exitwhen i >= ht_used
        if ht_sec >= 2 then
            call HT_Sample(i)
        endif
        if ht_sec == 2 and (ht_name[i] == "Slow Poison" or ht_name[i] == "Envenomed Spears") then
            call UnitAddAbility(ht_caster[i], 'Abun')
        endif
        if ht_sec == 3 then
            call HT_State(i, true)
        elseif ht_sec == 7 then
            call HT_State(i, false)
        elseif ht_sec == 12 then
            call Preload("PROBE " + ht_name[i] + HT_StateName() + " |" + ht_row[i] + " | " + I2S(ht_before[i]) + " " + I2S(ht_during[i]) + " " + I2S(ht_after[i]) + " " + ht_last[i])
        endif
        set i = i + 1
    endloop
    if ht_sec < 12 then
        return
    endif
    call DestroyTrigger(ht_hits)
    call HT_Clear()
    set ht_at = ht_at + 12
    if ht_at > 26 then
        set ht_at = 0
        set ht_state = ht_state + 1
    endif
    if ht_state > 4 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("held-ticks.txt")
        return
    endif
    call HT_Wave()
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(0), Player(2), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(2), Player(0), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(2), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerTechResearched(Player(0), 'Resi', 1)
    call SetPlayerTechResearched(Player(0), 'Rovs', 1)
    call SetPlayerTechResearched(Player(0), 'Rupc', 1)
    call HT_Clear()
    call HT_Wave()
    call TimerStart(CreateTimer(), 1.0, true, function HT_Second)
endfunction

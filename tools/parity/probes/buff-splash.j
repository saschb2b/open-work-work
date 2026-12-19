//===========================================================================
// PROBE (#3103): which of the units an area spell that only lays a buff reaches get the zero-damage event, and when.
// Lost Temple without its creeps. One scene each 4 s in the open south-west: an enemy ('Abun') casts once at a Footman of
// Player 0 or the ground under it, a second Footman stands 70 north of it and a third, of a player who is only passive
// (Player 3), 70 south. All are disarmed ('Abun').
// Rows: name, the order's answer | each event: amount, b = buff already there, 2 second, 3 third Footman | then the buff's
// level on each of the three. Run with --import war3map.w3a=FILE, where FILE holds 'XNcl', a Channel ('ANcl') without a
// hero level that takes a unit (aran 800, Ncl1 0, Ncl2 1, Ncl3 1, Ncl6 "channel"), and 'YNcl', the same with Ncl2 3.
// globals
//     unit array bp_at
//     unit bp_caster = null
//     unit bp_priest = null
//     unit bp_heir = null
//     string bp_order = ""
//     integer bp_row = 0
//     integer bp_buff = 0
//     integer bp_events = 0
//     integer bp_target = 'hfoo'
//     boolean bp_bless = false
//     boolean bp_ok = false
//     string bp_name = ""
//     string bp_log = ""
//     trigger bp_trigger = null
// endglobals
//===========================================================================
function BP_Damaged takes nothing returns nothing
    local unit u = GetTriggerUnit()
    set bp_events = bp_events + 1
    if bp_events < 10 then
        set bp_log = bp_log + " " + R2SW(GetEventDamage(), 1, 1)
        if GetUnitAbilityLevel(u, bp_buff) > 0 then
            set bp_log = bp_log + "b"
        endif
        if u == bp_at[1] then
            set bp_log = bp_log + "(2)"
        elseif u == bp_at[2] then
            set bp_log = bp_log + "(3)"
        endif
    endif
    set u = null
endfunction

function BP_Spent takes nothing returns nothing
    if GetTriggerUnit() == bp_caster then
        call SetUnitState(bp_caster, UNIT_STATE_MANA, 0.0)
    endif
endfunction

function BP_Late takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    set bp_ok = IssueTargetOrder(bp_caster, bp_order, bp_at[0])
    call RemoveUnit(bp_priest)
    set bp_priest = null
endfunction

// kind: 1 at the unit, 2 at its place, 3 without a target
function BP_Cast takes string name, integer caster, integer skill, integer buff, string order, integer kind returns nothing
    local integer i = 0
    set bp_name = name
    set bp_buff = buff
    set bp_at[0] = CreateUnit(Player(0), bp_target, -2700.0, -3000.0, 0.0)
    if bp_target == 'hwat' then
        call UnitAddType(bp_at[0], UNIT_TYPE_SUMMONED)
        call SetWidgetLife(bp_at[0], 50.0)
    endif
    set bp_at[1] = CreateUnit(Player(0), 'hfoo', -2700.0, -2930.0, 0.0)
    set bp_at[2] = CreateUnit(Player(3), 'hfoo', -2700.0, -3070.0, 0.0)
    set bp_trigger = CreateTrigger()
    loop
        exitwhen i > 2
        call UnitAddAbility(bp_at[i], 'Abun')
        call TriggerRegisterUnitEvent(bp_trigger, bp_at[i], EVENT_UNIT_DAMAGED)
        set i = i + 1
    endloop
    call TriggerAddAction(bp_trigger, function BP_Damaged)
    set bp_caster = CreateUnit(Player(1), caster, -2450.0, -3000.0, 180.0)
    if skill != 'Adev' then
        call UnitAddAbility(bp_caster, 'Abun')
    endif
    if IsUnitType(bp_caster, UNIT_TYPE_HERO) then
        call SetHeroLevel(bp_caster, 6, false)
        call SelectHeroSkill(bp_caster, skill)
    else
        call UnitAddAbility(bp_caster, skill)
    endif
    call SetUnitState(bp_caster, UNIT_STATE_MANA, 1000.0)
    if bp_bless then
        // a Priest of the target's player gives it Inner Fire; the theft, for the Footman beside the thief, comes 1.5 s later
        set bp_heir = CreateUnit(Player(1), 'hfoo', -2400.0, -3100.0, 180.0)
        call UnitAddAbility(bp_heir, 'Abun')
        set bp_priest = CreateUnit(Player(0), 'hmpr', -2800.0, -3000.0, 0.0)
        call UnitAddAbility(bp_priest, 'Abun')
        call UnitAddAbility(bp_priest, 'ACif')
        call IssueTargetOrder(bp_priest, "innerfire", bp_at[0])
        set bp_order = order
        call TimerStart(CreateTimer(), 1.5, false, function BP_Late)
        return
    endif
    if kind == 1 then
        set bp_ok = IssueTargetOrder(bp_caster, order, bp_at[0])
    elseif kind == 2 then
        set bp_ok = IssuePointOrder(bp_caster, order, -2700.0, -3000.0)
    else
        set bp_ok = IssueImmediateOrder(bp_caster, order)
    endif
endfunction

function BP_Next takes nothing returns nothing
    local integer i = 0
    if bp_row > 0 then
        if bp_ok then
            set bp_name = bp_name + " ok"
        else
            set bp_name = bp_name + " no"
        endif
        set bp_log = bp_log + " |"
        loop
            exitwhen i > 2
            set bp_log = bp_log + " " + I2S(GetUnitAbilityLevel(bp_at[i], bp_buff))
            set i = i + 1
        endloop
        call Preload("PROBE " + bp_name + " | " + I2S(bp_events) + bp_log)
        set i = 0
        loop
            exitwhen i > 2
            call RemoveUnit(bp_at[i])
            set i = i + 1
        endloop
        call RemoveUnit(bp_caster)
        call RemoveUnit(bp_heir)
        call DestroyTrigger(bp_trigger)
    endif
    set bp_row = bp_row + 1
    set bp_log = ""
    set bp_events = 0
    if bp_row == 1 then
        call BP_Cast("Acid Bomb", 'Nalc', 'ANab', 'BNab', "acidbomb", 1)
    elseif bp_row == 2 then
        call BP_Cast("Drunken Haze", 'Npbm', 'ANdh', 'BNdh', "drunkenhaze", 1)
    elseif bp_row == 3 then
        call BP_Cast("Howl of Terror", 'Nplh', 'ANht', 'BNht', "howlofterror", 3)
    elseif bp_row == 4 then
        call BP_Cast("Silence", 'Nbrn', 'ANsi', 'BNsi', "silence", 2)
    elseif bp_row == 5 then
        call BP_Cast("Frost Nova", 'Ulic', 'AUfn', 'Bfro', "frostnova", 1)
    elseif bp_row == 6 then
        call BP_Cast("Thunder Clap", 'Hmkg', 'AHtc', 'BHtc', "thunderclap", 3)
    elseif bp_row == 7 then
        call BP_Cast("Earthquake", 'Ofar', 'AOeq', 'BOeq', "earthquake", 2)
    elseif bp_row == 8 then
        call BP_Cast("Taunt", 'hsor', 'Atau', 'Btau', "taunt", 3)
    elseif bp_row == 9 then
        call BP_Cast("Breath of Fire", 'Npbm', 'ANbf', 'BNbf', "breathoffire", 2)
    elseif bp_row == 10 then
        call BP_Cast("Chain Lightning", 'Ofar', 'AOcl', 0, "chainlightning", 1)
    elseif bp_row == 11 then
        call BP_Cast("Dispel Magic", 'hsor', 'ACdm', 0, "dispel", 2)
    elseif bp_row == 12 then
        call BP_Cast("Slow", 'hsor', 'ACsw', 'Bslo', "slow", 1)
    elseif bp_row == 13 then
        call BP_Cast("Forked Lightning", 'Hvsh', 'ANfl', 0, "forkedlightning", 1)
    elseif bp_row == 14 then
        call BP_Cast("Shockwave at the unit", 'Otch', 'AOsh', 0, "shockwave", 1)
    elseif bp_row == 15 then
        call BP_Cast("Carrion Swarm at the unit", 'Udre', 'AUcs', 0, "carrionswarm", 1)
    elseif bp_row == 16 then
        call BP_Cast("Dispel Magic at the unit", 'hmpr', 'Adis', 0, "dispel", 1)
    elseif bp_row == 17 then
        call BP_Cast("Devour", 'okod', 'Adev', 'Bdvv', "devour", 1)
    elseif bp_row == 18 then
        set bp_target = 'hwat'
        call BP_Cast("Control Magic", 'hspt', 'Acmg', 0, "controlmagic", 1)
        set bp_target = 'hfoo'
    elseif bp_row == 19 then
        set bp_bless = true
        call BP_Cast("Spell Steal", 'hspt', 'Asps', 'Binf', "spellsteal", 1)
        set bp_bless = false
    elseif bp_row == 20 then
        call BP_Cast("Channel (XNcl of channel.w3a)", 'hsor', 'XNcl', 0, "channel", 1)
    elseif bp_row == 21 then
        call BP_Cast("Channel at a unit or a point (YNcl)", 'hsor', 'YNcl', 0, "channel", 1)
    elseif bp_row == 22 then
        call BP_Cast("Breath of Frost", 'hsor', 'ACbf', 'Bfro', "breathoffrost", 1)
    elseif bp_row == 23 then
        call BP_Cast("Frost Nova of a creep", 'hsor', 'ACfn', 'Bfro', "frostnova", 1)
    elseif bp_row == 24 then
        call BP_Cast("Anti-magic Shell", 'hsor', 'ACam', 'Bams', "antimagicshell", 1)
    elseif bp_row == 25 then
        call BP_Cast("Parasite", 'hsor', 'ACpa', 'BNpa', "parasite", 1)
    elseif bp_row == 26 then
        call BP_Cast("Purge", 'hsor', 'ACpu', 'Bprg', "purge", 1)
    elseif bp_row == 27 then
        set bp_target = 'hgry'
        call BP_Cast("Web", 'hsor', 'ACwb', 'Bwea', "web", 1)
    elseif bp_row == 28 then
        call BP_Cast("Ensnare in the air", 'hsor', 'ACen', 'Bena', "ensnare", 1)
        set bp_target = 'hfoo'
    else
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("buff-splash.txt")
    endif
endfunction

function BP_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(3), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(3), bj_ALLIANCE_UNALLIED)
    call SetPlayerAlliance(Player(1), Player(3), ALLIANCE_PASSIVE, true)
    call SetPlayerTechResearched(Player(1), 'Rhss', 1)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function BP_Spent)
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function BP_Remove)
    call DestroyGroup(g)
    call TimerStart(CreateTimer(), 4.0, true, function BP_Next)
    set g = null
    set t = null
endfunction

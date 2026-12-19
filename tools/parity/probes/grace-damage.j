//===========================================================================
// PROBE (#3084): what Elune's Grace ('Aegr', code 'AIdd': 65 % of piercing, 80 % of magic) and its relatives take off a
// script's damage, an attack and a spell. Lost Temple without its creeps, in the open south-west.
// "script" rows: 20 by UnitDamageTarget of the seven attack types in order (normal = spells, melee, pierce, siege, magic,
// chaos, hero), as GetEventDamage reads it. n, m, u: DAMAGE_TYPE_NORMAL, MAGIC, UNIVERSAL; a: the attack flag set.
// "real" rows: 100 from one attacker or caster at an Archer with Elune's Grace and at one without it, 3 s each.
// globals
//     unit gd_target = null
//     unit gd_bare = null
//     unit gd_source = null
//     unit gd_second = null
//     real gd_amount = 0.0
//     string gd_with = ""
//     string gd_without = ""
//     string gd_name = ""
//     integer gd_at = 0
//     trigger gd_hit = null
// endglobals
//===========================================================================
function GD_Hit takes nothing returns nothing
    set gd_amount = GetEventDamage()
    if GetTriggerUnit() == gd_bare then
        set gd_without = gd_without + " " + R2SW(gd_amount, 1, 2)
    else
        set gd_with = gd_with + " " + R2SW(gd_amount, 1, 2)
    endif
endfunction

function GD_Listen takes unit u returns nothing
    call TriggerRegisterUnitEvent(gd_hit, u, EVENT_UNIT_DAMAGED)
endfunction

function GD_Row takes string name, damagetype d, boolean attack returns nothing
    local integer i = 0
    local string row = ""
    loop
        exitwhen i > 6
        set gd_amount = -1.0
        call SetWidgetLife(gd_target, 1000.0)
        call UnitDamageTarget(gd_source, gd_target, 20.0, attack, false, ConvertAttackType(i), d, WEAPON_TYPE_WHOKNOWS)
        set row = row + " " + R2SW(gd_amount, 1, 2)
        set i = i + 1
    endloop
    call Preload("PROBE script " + name + " |" + row)
endfunction

function GD_Script takes string name, integer id, integer add, integer remove, string order returns nothing
    set gd_target = CreateUnit(Player(1), id, -2700.0, -3000.0, 0.0)
    if add != 0 then
        call UnitAddAbility(gd_target, add)
    endif
    if remove != 0 then
        call UnitRemoveAbility(gd_target, remove)
    endif
    if order != "" then
        call IssueImmediateOrder(gd_target, order)
    endif
    call PauseUnit(gd_target, true)
    call GD_Listen(gd_target)
    call GD_Row(name + " n", DAMAGE_TYPE_NORMAL, false)
    call GD_Row(name + " na", DAMAGE_TYPE_NORMAL, true)
    call GD_Row(name + " m", DAMAGE_TYPE_MAGIC, false)
    call GD_Row(name + " ma", DAMAGE_TYPE_MAGIC, true)
    call GD_Row(name + " u", DAMAGE_TYPE_UNIVERSAL, false)
    call RemoveUnit(gd_target)
endfunction

function GD_Source takes string name, integer id, integer skill returns nothing
    set gd_name = name
    set gd_source = CreateUnit(Player(0), id, -2250.0, -3000.0, 180.0)
    set gd_second = CreateUnit(Player(0), id, -2250.0, -2000.0, 180.0)
    if IsUnitType(gd_source, UNIT_TYPE_HERO) then
        call SetHeroLevel(gd_source, 6, false)
        call SetHeroLevel(gd_second, 6, false)
        call SelectHeroSkill(gd_source, skill)
        call SelectHeroSkill(gd_second, skill)
    elseif skill != 0 then
        call UnitAddAbility(gd_source, skill)
        call UnitAddAbility(gd_second, skill)
    endif
    if skill == 0 then
        call BlzSetUnitBaseDamage(gd_source, 99, 0)
        call BlzSetUnitBaseDamage(gd_second, 99, 0)
        call BlzSetUnitDiceNumber(gd_source, 1, 0)
        call BlzSetUnitDiceNumber(gd_second, 1, 0)
        call BlzSetUnitDiceSides(gd_source, 1, 0)
        call BlzSetUnitDiceSides(gd_second, 1, 0)
    else
        call UnitAddAbility(gd_source, 'Abun')
        call UnitAddAbility(gd_second, 'Abun')
    endif
    call SetUnitState(gd_source, UNIT_STATE_MANA, 1000.0)
    call SetUnitState(gd_second, UNIT_STATE_MANA, 1000.0)
endfunction

function GD_Order takes string order returns nothing
    call IssueTargetOrder(gd_source, order, gd_target)
    call IssueTargetOrder(gd_second, order, gd_bare)
endfunction

function GD_Point takes string order returns nothing
    call IssuePointOrder(gd_source, order, -2700.0, -3000.0)
    call IssuePointOrder(gd_second, order, -2700.0, -2000.0)
endfunction

function GD_Real takes integer n returns boolean
    if n == 1 then
        call GD_Source("an Archer's arrow", 'earc', 0)
        call GD_Order("attack")
    elseif n == 2 then
        call GD_Source("a Sorceress's shot", 'hsor', 0)
        call GD_Order("attack")
    elseif n == 3 then
        call GD_Source("a Footman's blow", 'hfoo', 0)
        call GD_Order("attack")
    elseif n == 4 then
        call GD_Source("a Mortar Team's shell", 'hmtm', 0)
        call GD_Order("attack")
    elseif n == 5 then
        call GD_Source("Thunder Bolt of a creep", 'hsor', 'ACtb')
        call GD_Order("creepthunderbolt")
    elseif n == 6 then
        call GD_Source("Storm Bolt", 'Hmkg', 'AHtb')
        call GD_Order("thunderbolt")
    elseif n == 7 then
        call GD_Source("Blizzard", 'Hamg', 'AHbz')
        call GD_Point("blizzard")
    elseif n == 8 then
        call GD_Source("Soul Burn", 'Nfir', 'ANso')
        call GD_Order("soulburn")
    elseif n == 9 then
        call GD_Source("Chain Lightning", 'Ofar', 'AOcl')
        call GD_Order("chainlightning")
    elseif n == 10 then
        call GD_Source("Entangling Roots", 'Ekee', 'AEer')
        call GD_Order("entanglingroots")
    elseif n == 11 then
        call GD_Source("Life Drain", 'Nbrn', 'ANdr')
        call GD_Order("drain")
    elseif n == 12 then
        call GD_Source("Finger of Death", 'hsor', 'Afod')
        call GD_Order("fingerofdeath")
    else
        return false
    endif
    return true
endfunction

function GD_Next takes nothing returns nothing
    if gd_at > 0 then
        call Preload("PROBE real " + gd_name + " |" + gd_with + " |" + gd_without)
        call RemoveUnit(gd_target)
        call RemoveUnit(gd_bare)
        call RemoveUnit(gd_source)
        call RemoveUnit(gd_second)
    endif
    set gd_at = gd_at + 1
    set gd_with = ""
    set gd_without = ""
    set gd_target = CreateUnit(Player(1), 'earc', -2700.0, -3000.0, 0.0)
    set gd_bare = CreateUnit(Player(1), 'earc', -2700.0, -2000.0, 0.0)
    call UnitRemoveAbility(gd_bare, 'Aegr')
    call PauseUnit(gd_target, true)
    call PauseUnit(gd_bare, true)
    call DestroyTrigger(gd_hit)
    set gd_hit = CreateTrigger()
    call TriggerAddAction(gd_hit, function GD_Hit)
    call GD_Listen(gd_target)
    call GD_Listen(gd_bare)
    if not GD_Real(gd_at) then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("grace-damage.txt")
    endif
endfunction

function GD_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function GD_Begin takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    set gd_source = CreateUnit(Player(0), 'hfoo', -2000.0, -3000.0, 180.0)
    call PauseUnit(gd_source, true)
    set gd_hit = CreateTrigger()
    call TriggerAddAction(gd_hit, function GD_Hit)
    call GD_Script("Archer", 'earc', 0, 0, "")
    call GD_Script("Archer without it", 'earc', 0, 'Aegr', "")
    call GD_Script("Footman", 'hfoo', 0, 0, "")
    call GD_Script("Footman with Aegr", 'hfoo', 'Aegr', 0, "")
    call GD_Script("Footman with AIdd", 'hfoo', 'AIdd', 0, "")
    call GD_Script("Knight with Amdf", 'hkni', 'Amdf', 0, "magicdefense")
    call GD_Script("Knight with Adef", 'hkni', 'Adef', 0, "defend")
    call GD_Script("Knight with Aegr", 'hkni', 'Aegr', 0, "")
    call GD_Script("Paladin with Aegr", 'Hpal', 'Aegr', 0, "")
    call RemoveUnit(gd_source)
    set gd_source = null
    call TimerStart(CreateTimer(), 4.0, true, function GD_Next)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call SetPlayerTechResearched(Player(1), 'Rhde', 1)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function GD_Remove)
    call DestroyGroup(g)
    call TimerStart(CreateTimer(), 1.0, false, function GD_Begin)
endfunction

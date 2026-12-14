// What BlzSetUnitArmor sets in 1.29.2 (#2187): the unit's whole armor, or its base under what abilities, buffs, auras,
// upgrades and items add. For each unit, BlzGetUnitArmor and the damage a 100-point Chaos/Normal script hit does
// (UnitDamageTarget, Chaos is 1.0 against every type, so only armor counts) are read three times: as it is, after
// BlzSetUnitArmor(u, 0) and after BlzSetUnitArmor(u, 10), and once more after each bonus's source is taken away
// (Spiked Carapace removed, Inner Fire's buff removed, the Paladin removed, the ring dropped and removed).
//   plain     a Footman (armor 2)
//   spiked    a level-5 Crypt Lord with Spiked Carapace 3 (AUts: DataC, +7 armor)
//   inner     a Footman with Inner Fire (Ainf from a Priest, Rhpt 2 researched)
//   devotion  a Footman beside a level-5 Paladin with Devotion Aura 3 (AHad)
//   plated    a Footman of player 2, Iron Plating 2 researched (Rhar)
//   ring      a level-1 Archmage carrying a Ring of Protection +2 (rde1)
// Lines:
//   a <name> <phase> <armor>     BlzGetUnitArmor; phase 0 as it is, 1 after setting 0, 2 after setting 10,
//                                3 after the bonuses' sources are gone
//   d <name> <phase> <damage>    the life the 100-point hit took
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/set-armor.j
// globals
//     unit array sa_u
//     string array sa_name
//     integer sa_n = 0
//     unit sa_src = null
//     unit sa_pal = null
// endglobals

function SA_Read takes integer phase returns nothing
    local integer i = 0
    local real life
    loop
        exitwhen i >= sa_n
        call Preload("PROBE a " + sa_name[i] + " " + I2S(phase) + " " + R2S(BlzGetUnitArmor(sa_u[i])))
        set life = GetUnitState(sa_u[i], UNIT_STATE_LIFE)
        call UnitDamageTarget(sa_src, sa_u[i], 100.0, false, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
        call Preload("PROBE d " + sa_name[i] + " " + I2S(phase) + " " + R2S(life - GetUnitState(sa_u[i], UNIT_STATE_LIFE)))
        call SetUnitState(sa_u[i], UNIT_STATE_LIFE, GetUnitState(sa_u[i], UNIT_STATE_MAX_LIFE))
        set i = i + 1
    endloop
endfunction

function SA_SetAll takes real armor returns nothing
    local integer i = 0
    loop
        exitwhen i >= sa_n
        call BlzSetUnitArmor(sa_u[i], armor)
        set i = i + 1
    endloop
endfunction

function SA_Add takes unit u, string name returns nothing
    call BlzSetUnitMaxHP(u, 100000)
    call SetUnitState(u, UNIT_STATE_LIFE, 100000.0)
    call UnitRemoveAbility(u, 'Aatk')
    call PauseUnit(u, true)
    set sa_u[sa_n] = u
    set sa_name[sa_n] = name
    set sa_n = sa_n + 1
endfunction

function SA_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("set-armor.txt")
endfunction

function SA_Gone takes nothing returns nothing
    call SA_Read(3)
    call SA_End()
endfunction

function SA_Ten takes nothing returns nothing
    call SA_SetAll(10.0)
    call SA_Read(2)
    call UnitRemoveAbility(sa_u[1], 'AUts')
    call UnitRemoveAbility(sa_u[2], 'Binf')
    call RemoveUnit(sa_pal)
    call RemoveItem(UnitItemInSlot(sa_u[5], 0))
    call TimerStart(GetExpiredTimer(), 1.0, false, function SA_Gone)
endfunction

function SA_Zero takes nothing returns nothing
    call SA_SetAll(0.0)
    call SA_Read(1)
    call TimerStart(GetExpiredTimer(), 0.5, false, function SA_Ten)
endfunction

function SA_First takes nothing returns nothing
    call SA_Read(0)
    call TimerStart(GetExpiredTimer(), 0.5, false, function SA_Zero)
endfunction

function SA_Go takes nothing returns nothing
    local unit u
    local unit p
    set sa_src = CreateUnit(Player(0), 'hfoo', -4400.0, -4900.0, 0.0)
    call PauseUnit(sa_src, true)
    call SA_Add(CreateUnit(Player(1), 'hfoo', -4400.0, -2500.0, 270.0), "plain")
    set u = CreateUnit(Player(1), 'Ucrl', -3600.0, -2500.0, 270.0)
    call SetHeroLevel(u, 5, false)
    call SelectHeroSkill(u, 'AUts')
    call SelectHeroSkill(u, 'AUts')
    call SelectHeroSkill(u, 'AUts')
    call SA_Add(u, "spiked")
    set u = CreateUnit(Player(1), 'hfoo', -2800.0, -2500.0, 270.0)
    set p = CreateUnit(Player(1), 'hmpr', -2800.0, -2600.0, 90.0)
    call SetUnitState(p, UNIT_STATE_MANA, GetUnitState(p, UNIT_STATE_MAX_MANA))
    call IssueTargetOrder(p, "innerfire", u)
    call SA_Add(u, "inner")
    set u = CreateUnit(Player(1), 'hfoo', -2000.0, -2500.0, 270.0)
    set p = CreateUnit(Player(1), 'Hpal', -2000.0, -2600.0, 90.0)
    set sa_pal = p
    call SetHeroLevel(p, 5, false)
    call SelectHeroSkill(p, 'AHad')
    call SelectHeroSkill(p, 'AHad')
    call SelectHeroSkill(p, 'AHad')
    call PauseUnit(p, true)
    call SA_Add(u, "devotion")
    call SA_Add(CreateUnit(Player(2), 'hfoo', -1200.0, -2500.0, 270.0), "plated")
    set u = CreateUnit(Player(1), 'Hamg', -400.0, -2500.0, 270.0)
    call UnitAddItemById(u, 'rde1')
    call SA_Add(u, "ring")
    call TimerStart(CreateTimer(), 3.0, false, function SA_First)
    set u = null
    set p = null
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set u = null
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerTechResearched(Player(1), 'Rhpt', 2)
    call SetPlayerTechResearched(Player(2), 'Rhar', 2)
    call TimerStart(CreateTimer(), 1.0, false, function SA_Go)
endfunction

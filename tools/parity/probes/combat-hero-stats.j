// Combat math: hero attributes to stats, level-up attribute gains, hero XP thresholds, and life and mana
// regeneration of heroes and of units by regeneration type, in 1.29.2. Every melee and Tavern hero is made at level
// 1 and logged ("stat"), then given level 2, 5 and 10 by SetHeroLevel, then +10 of each attribute by SetHeroStr/
// Agi/Int. Then each hero's life and mana are set to 1 and read again 10 s later ("regen"), with a Footman, a Ghoul
// on and off Blight and an Archer, by day and by night ("uregen"). Lines:
//   stat <hero> <step> lvl=<n> xp=<GetHeroXP> s/a/i=<base>/<with bonuses> hp=<max> mp=<max> arm=<BlzGetUnitArmor>
//        dmg=<BlzGetUnitBaseDamage>+<dice>d<sides> cd=<BlzGetUnitAttackCooldown>
//   regen <hero> hp=<life 10 s after 1> mp=<mana 10 s after 1>
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/combat-hero-stats.j
// globals
//     unit array chs_unit
//     string array chs_name
//     integer chs_n = 0
//     unit array chs_reg
//     string array chs_rname
//     integer chs_rn = 0
//     integer chs_phase = 0
// endglobals

function CHS_Stat takes integer i, string step returns nothing
    local unit u = chs_unit[i]
    call Preload("PROBE stat " + chs_name[i] + " " + step + " lvl=" + I2S(GetHeroLevel(u)) + " xp=" + I2S(GetHeroXP(u)) + " s/a/i=" + I2S(GetHeroStr(u, false)) + "/" + I2S(GetHeroStr(u, true)) + " " + I2S(GetHeroAgi(u, false)) + "/" + I2S(GetHeroAgi(u, true)) + " " + I2S(GetHeroInt(u, false)) + "/" + I2S(GetHeroInt(u, true)) + " hp=" + R2S(GetUnitState(u, UNIT_STATE_MAX_LIFE)) + " mp=" + R2S(GetUnitState(u, UNIT_STATE_MAX_MANA)) + " arm=" + R2S(BlzGetUnitArmor(u)) + " dmg=" + I2S(BlzGetUnitBaseDamage(u, 0)) + "+" + I2S(BlzGetUnitDiceNumber(u, 0)) + "d" + I2S(BlzGetUnitDiceSides(u, 0)) + " cd=" + R2S(BlzGetUnitAttackCooldown(u, 0)))
    set u = null
endfunction

function CHS_Hero takes integer id, string name returns nothing
    local unit u = CreateUnit(Player(0), id, -4400.0 + 260.0 * ModuloInteger(chs_n, 12), -2600.0 - 300.0 * (chs_n / 12), 270.0)
    call PauseUnit(u, true)
    set chs_unit[chs_n] = u
    set chs_name[chs_n] = name
    set chs_n = chs_n + 1
    set u = null
endfunction

function CHS_Reg takes integer id, string name, real x, real y returns nothing
    local unit u = CreateUnit(Player(0), id, x, y, 270.0)
    call PauseUnit(u, true)
    set chs_reg[chs_rn] = u
    set chs_rname[chs_rn] = name
    set chs_rn = chs_rn + 1
    set u = null
endfunction

function CHS_Drain takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= chs_n
        call SetUnitState(chs_unit[i], UNIT_STATE_LIFE, 1.0)
        call SetUnitState(chs_unit[i], UNIT_STATE_MANA, 1.0)
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i >= chs_rn
        call SetUnitState(chs_reg[i], UNIT_STATE_LIFE, 1.0)
        set i = i + 1
    endloop
endfunction

function CHS_Read takes string tod returns nothing
    local integer i = 0
    loop
        exitwhen i >= chs_n
        call Preload("PROBE regen " + tod + " " + chs_name[i] + " hp=" + R2S(GetUnitState(chs_unit[i], UNIT_STATE_LIFE)) + " mp=" + R2S(GetUnitState(chs_unit[i], UNIT_STATE_MANA)))
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i >= chs_rn
        call Preload("PROBE uregen " + tod + " " + chs_rname[i] + " hp=" + R2S(GetUnitState(chs_reg[i], UNIT_STATE_LIFE)))
        set i = i + 1
    endloop
endfunction

function CHS_Step takes nothing returns nothing
    set chs_phase = chs_phase + 1
    if chs_phase == 1 then
        call CHS_Read("day")
        call SetTimeOfDay(0.0)
        call CHS_Drain()
    else
        call CHS_Read("night")
        call Preload("PROBE done S end")
        call PreloadGenEnd("combat-hero-stats.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function CHS_Levels takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= chs_n
        call CHS_Stat(i, "l1")
        call SetHeroLevel(chs_unit[i], 2, false)
        call CHS_Stat(i, "l2")
        call SetHeroLevel(chs_unit[i], 5, false)
        call CHS_Stat(i, "l5")
        call SetHeroLevel(chs_unit[i], 10, false)
        call CHS_Stat(i, "l10")
        call SetHeroStr(chs_unit[i], GetHeroStr(chs_unit[i], false) + 10, true)
        call CHS_Stat(i, "str10")
        call SetHeroAgi(chs_unit[i], GetHeroAgi(chs_unit[i], false) + 10, true)
        call CHS_Stat(i, "agi10")
        call SetHeroInt(chs_unit[i], GetHeroInt(chs_unit[i], false) + 10, true)
        call CHS_Stat(i, "int10")
        set i = i + 1
    endloop
    call SetTimeOfDay(12.0)
    call SetBlight(Player(0), 1200.0, -3500.0, 500.0, true)
    call CHS_Drain()
    call TimerStart(CreateTimer(), 10.0, true, function CHS_Step)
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
    call CHS_Hero('Hamg', "archmage")
    call CHS_Hero('Hmkg', "mountainking")
    call CHS_Hero('Hpal', "paladin")
    call CHS_Hero('Hblm', "bloodmage")
    call CHS_Hero('Obla', "blademaster")
    call CHS_Hero('Ofar', "farseer")
    call CHS_Hero('Otch', "tauren")
    call CHS_Hero('Oshd', "shadowhunter")
    call CHS_Hero('Udea', "deathknight")
    call CHS_Hero('Ulic', "lich")
    call CHS_Hero('Udre', "dreadlord")
    call CHS_Hero('Ucrl', "cryptlord")
    call CHS_Hero('Ekee', "keeper")
    call CHS_Hero('Emoo', "priestess")
    call CHS_Hero('Edem', "demonhunter")
    call CHS_Hero('Ewar', "warden")
    call CHS_Hero('Nalc', "alchemist")
    call CHS_Hero('Nngs', "naga")
    call CHS_Hero('Nbrn', "ranger")
    call CHS_Hero('Npbm', "brewmaster")
    call CHS_Hero('Nbst', "beastmaster")
    call CHS_Hero('Ntin', "tinker")
    call CHS_Hero('Nplh', "pitlord")
    call CHS_Hero('Nfir', "firelord")
    call CHS_Reg('hfoo', "footman", -1200.0, -3500.0)
    call CHS_Reg('ugho', "ghoul", -1000.0, -3500.0)
    call CHS_Reg('ugho', "ghoulblight", 1200.0, -3500.0)
    call CHS_Reg('earc', "archer", -800.0, -3500.0)
    call CHS_Reg('edry', "dryad", -600.0, -3500.0)
    call CHS_Reg('ogru', "grunt", -400.0, -3500.0)
    call CHS_Reg('hpea', "peasant", -200.0, -3500.0)
    call CHS_Reg('ewsp', "wisp", 0.0, -3500.0)
    call CHS_Reg('uaco', "acolyte", 200.0, -3500.0)
    call CHS_Reg('uaco', "acolyteblight", 1300.0, -3500.0)
    call CHS_Reg('nfrl', "furbolg", 400.0, -3500.0)
    call TimerStart(CreateTimer(), 1.0, false, function CHS_Levels)
endfunction

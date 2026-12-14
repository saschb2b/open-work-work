//===========================================================================
// PROBE: unit abilities that change damage taken. Victims are player 0's; damage comes from UnitDamageTarget by a
// Footman of player 1 far away. At 1 s: a Spirit Walker links four Footmen, a Banshee shields a Footman with
// Anti-magic Shell, a Footman turns Defend on, a Troll Berserker goes Berserk, a Witch Doctor drops a Healing Ward
// among three half-life Footmen (150, 450 and 650 away). At 3 s: 100 chaos damage to one linked Footman; four times
// 100 magic spell damage to the shielded Footman; 100 pierce attack damage to the defending and to a plain Footman;
// 20 and 10 normal attack damage to a Mountain Giant (Hardened Skin researched) and a Footman; 100 normal attack
// damage to the berserk and a plain Troll Berserker; 100 magic spell damage to a Dryad. Each victim's life lost is
// logged; the warded Footmen's life every second from 2 to 8 s. A Spell Breaker attacks a 100000-life Priest of
// player 1 from 1 s; the Priest's mana is logged at each of the first five hits. The map's creeps are removed.
// `python3 tools/oww.py parity tools/parity/probes/unit-damage-abilities.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array uh_v
//     string array uh_name
//     real array uh_l0
//     integer uh_n = 0
//     integer uh_tick = 0
//     unit uh_src = null
//     unit array uh_link
//     unit uh_spw = null
//     unit uh_ban = null
//     unit uh_ams = null
//     unit uh_def = null
//     unit uh_bsk = null
//     unit uh_wd = null
//     unit array uh_ward
//     unit uh_brk = null
//     unit uh_pri = null
//     integer uh_hits = 0
// endglobals
//===========================================================================
function UH_Victim takes string name, integer ut, real x, real y returns unit
    local unit u = CreateUnit(Player(0), ut, x, y, 0.0)
    call SetUnitAcquireRange(u, 0.0)
    set uh_v[uh_n] = u
    set uh_name[uh_n] = name
    set uh_n = uh_n + 1
    return u
endfunction

function UH_Hit takes unit u, real d, attacktype a, damagetype t, boolean atk, string label returns nothing
    local real l = GetWidgetLife(u)
    call UnitDamageTarget(uh_src, u, d, atk, false, a, t, WEAPON_TYPE_WHOKNOWS)
    call Preload("PROBE " + label + " lost=" + R2SW(l - GetWidgetLife(u), 1, 1))
endfunction

function UH_Priest takes nothing returns nothing
    set uh_hits = uh_hits + 1
    if uh_hits <= 5 then
        call Preload("PROBE feedback hit=" + I2S(uh_hits) + " mana=" + R2SW(GetUnitState(uh_pri, UNIT_STATE_MANA), 1, 1))
    endif
endfunction

function UH_Tick takes nothing returns nothing
    local integer i = 0
    set uh_tick = uh_tick + 1
    if uh_tick == 10 then
        call IssueTargetOrder(uh_spw, "spiritlink", uh_link[0])
        call IssueTargetOrder(uh_ban, "antimagicshell", uh_ams)
        call IssueImmediateOrder(uh_def, "defend")
        call IssueImmediateOrder(uh_bsk, "berserk")
        call IssuePointOrder(uh_wd, "healingward", GetUnitX(uh_ward[0]) - 150.0, GetUnitY(uh_ward[0]))
        call IssueTargetOrder(uh_brk, "attack", uh_pri)
    elseif uh_tick == 30 then
        call Preload("PROBE link buffs=" + I2S(GetUnitAbilityLevel(uh_link[0], 'Bspl')) + I2S(GetUnitAbilityLevel(uh_link[1], 'Bspl')) + I2S(GetUnitAbilityLevel(uh_link[2], 'Bspl')) + I2S(GetUnitAbilityLevel(uh_link[3], 'Bspl')))
        loop
            exitwhen i >= 4
            set uh_l0[i] = GetWidgetLife(uh_link[i])
            set i = i + 1
        endloop
        call UnitDamageTarget(uh_src, uh_link[0], 100.0, false, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
        call Preload("PROBE link lost=" + R2SW(uh_l0[0] - GetWidgetLife(uh_link[0]), 1, 1) + "," + R2SW(uh_l0[1] - GetWidgetLife(uh_link[1]), 1, 1) + "," + R2SW(uh_l0[2] - GetWidgetLife(uh_link[2]), 1, 1) + "," + R2SW(uh_l0[3] - GetWidgetLife(uh_link[3]), 1, 1))
        call Preload("PROBE ams buff=" + I2S(GetUnitAbilityLevel(uh_ams, 'Bams')) + I2S(GetUnitAbilityLevel(uh_ams, 'Bam2')))
        call UH_Hit(uh_ams, 100.0, ATTACK_TYPE_MAGIC, DAMAGE_TYPE_MAGIC, false, "ams-1")
        call UH_Hit(uh_ams, 100.0, ATTACK_TYPE_MAGIC, DAMAGE_TYPE_MAGIC, false, "ams-2")
        call UH_Hit(uh_ams, 100.0, ATTACK_TYPE_MAGIC, DAMAGE_TYPE_MAGIC, false, "ams-3")
        call UH_Hit(uh_ams, 100.0, ATTACK_TYPE_MAGIC, DAMAGE_TYPE_MAGIC, false, "ams-4")
        call Preload("PROBE ams after buff=" + I2S(GetUnitAbilityLevel(uh_ams, 'Bams')) + I2S(GetUnitAbilityLevel(uh_ams, 'Bam2')))
        call UH_Hit(uh_def, 100.0, ATTACK_TYPE_PIERCE, DAMAGE_TYPE_NORMAL, true, "defend-pierce")
        call UH_Hit(uh_v[0], 100.0, ATTACK_TYPE_PIERCE, DAMAGE_TYPE_NORMAL, true, "plain-pierce")
        call UH_Hit(uh_v[1], 20.0, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, true, "giant-20")
        call UH_Hit(uh_v[1], 10.0, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, true, "giant-10")
        call UH_Hit(uh_v[2], 20.0, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, true, "foot-20")
        call UH_Hit(uh_bsk, 100.0, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, true, "berserk-100")
        call UH_Hit(uh_v[3], 100.0, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, true, "troll-100")
        call UH_Hit(uh_v[4], 100.0, ATTACK_TYPE_MAGIC, DAMAGE_TYPE_MAGIC, false, "dryad-magic")
        call UH_Hit(uh_v[5], 100.0, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, true, "dryad-normal")
    elseif uh_tick >= 20 and uh_tick <= 80 and ModuloInteger(uh_tick, 10) == 0 then
        call Preload("PROBE ward t=" + I2S(uh_tick) + " life=" + I2S(R2I(GetWidgetLife(uh_ward[0]))) + "," + I2S(R2I(GetWidgetLife(uh_ward[1]))) + "," + I2S(R2I(GetWidgetLife(uh_ward[2]))))
    elseif uh_tick >= 120 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-damage-abilities.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function UH_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local integer i = 0
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function UH_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call SetPlayerTechResearched(Player(0), 'Rowt', 2)
    call SetPlayerTechResearched(Player(0), 'Ruba', 2)
    call SetPlayerTechResearched(Player(0), 'Rhde', 1)
    call SetPlayerTechResearched(Player(0), 'Robk', 1)
    call SetPlayerTechResearched(Player(0), 'Rowd', 2)
    call SetPlayerTechResearched(Player(0), 'Rehs', 1)
    set uh_src = CreateUnit(Player(1), 'hfoo', 3500.0, 3500.0, 0.0)
    call SetUnitAcquireRange(uh_src, 0.0)
    call UH_Victim("plain", 'hfoo', -3000.0, -2400.0)
    call UH_Victim("giant", 'emtg', -2400.0, -2400.0)
    call UH_Victim("foot", 'hfoo', -1800.0, -2400.0)
    call UH_Victim("troll", 'otbk', -1200.0, -2400.0)
    call UH_Victim("dryad", 'edry', -600.0, -2400.0)
    call UH_Victim("dryad2", 'edry', 0.0, -2400.0)
    set uh_def = UH_Victim("defend", 'hfoo', 600.0, -2400.0)
    set uh_bsk = UH_Victim("berserk", 'otbk', 1200.0, -2400.0)
    loop
        exitwhen i >= 4
        set uh_link[i] = UH_Victim("link", 'hfoo', -3000.0 + I2R(i) * 90.0, -1200.0)
        set i = i + 1
    endloop
    set uh_spw = CreateUnit(Player(0), 'ospw', -2850.0, -1450.0, 90.0)
    set uh_ams = UH_Victim("ams", 'hfoo', -1500.0, -1200.0)
    set uh_ban = CreateUnit(Player(0), 'uban', -1500.0, -1450.0, 90.0)
    call SetUnitAcquireRange(uh_ban, 0.0)
    call IssueImmediateOrder(uh_ban, "curseoff")
    set uh_wd = CreateUnit(Player(0), 'odoc', 0.0, -1450.0, 90.0)
    set uh_ward[0] = UH_Victim("ward150", 'hfoo', 300.0, -1200.0)
    set uh_ward[1] = UH_Victim("ward450", 'hfoo', 600.0, -1200.0)
    set uh_ward[2] = UH_Victim("ward650", 'hfoo', 800.0, -1200.0)
    call SetWidgetLife(uh_ward[0], 210.0)
    call SetWidgetLife(uh_ward[1], 210.0)
    call SetWidgetLife(uh_ward[2], 210.0)
    set uh_brk = CreateUnit(Player(0), 'hspt', 1500.0, 0.0, 0.0)
    call IssueImmediateOrder(uh_brk, "spellstealoff")
    set uh_pri = CreateUnit(Player(1), 'hmpr', 1650.0, 0.0, 180.0)
    call SetUnitAcquireRange(uh_pri, 0.0)
    call BlzSetUnitMaxHP(uh_pri, 100000)
    call SetWidgetLife(uh_pri, 100000.0)
    call TriggerRegisterUnitEvent(t, uh_pri, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function UH_Priest)
    call TimerStart(CreateTimer(), 0.1, true, function UH_Tick)
endfunction

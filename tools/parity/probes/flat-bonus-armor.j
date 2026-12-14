// Does 1.29.2 put an attack's flat bonuses under armor, the attack type and Hardened Skin (#2217)? bonus-order.j showed
// Searing Arrows reduced with the roll; this asks it of Claws of Attack on a hero, an orb on a creep, Fragmentation
// Shards and Critical Strike against Hardened Skin. Each bonus row has a plain control against the same defender, so
// the roll range is read from the control: roll + bonus under armor factor f is f x (roll + bonus) when armor takes the
// bonus, f x roll + bonus when it does not. Armor is set with BlzSetUnitArmor; defenders have Aatk removed and 100000
// life, topped up after each hit, and are paused (a paused unit still takes armor) except the Hardened Skin giant,
// which a pause strips of it (#2088), put back on its spot after each hit instead.
//   f0-* / f10-*   a Footman of player 2 (Large), armor 0 / 10
//   gi-*           a Mountain Giant of player 1 (Medium), Hardened Skin researched (Assk: 12 off, at least 3), armor 0
//   cr-*           a Gnoll Brute of Neutral Hostile (Large), armor 10
//   *-pal  Paladin, level 1          *-claw  the same with Claws of Attack +12 (ratc, AItc)
//   *-fire the same with Orb of Fire (ofir, AIfb, +5)
//   *-bm   Blademaster, Critical Strike 3 (x4, 15 %)
//   *-ps   Priestess of the Moon, Searing Arrows 3 (+30) on autocast    *-pn  the same without the autocast
//   *-mt   Mortar Team of player 0          *-ms  Mortar Team of player 3 with Fragmentation Shards (Rhfs)
//   *-pt   Priestess, Trueshot Aura 2 (AEar: +20 %)    *-pst  the same with Searing Arrows 3 on autocast
//   *-wk   Blademaster, Wind Walk 3 (AOwk: backstab 100), cast again whenever it is off     *-bm0  a plain Blademaster
//   *-ba   Dark Ranger, Black Arrow 3 (ANba: +20) on autocast                               *-dr   a plain Dark Ranger
//   *-oa   Paladin with Orb of Annihilation (ANak: +15)
//   *-ca   Priestess with Cold Arrows 3 (AHca: +15) on autocast
// Lines:
//   p <name> <x> <y> <cliff level>   where each defender stands at the start
//   h <t> <name> <damage>            one hit on the group's defender
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/flat-bonus-armor.j
// globals
//     unit array fba_def
//     unit array fba_att
//     integer array fba_kind
//     string array fba_name
//     real array fba_x
//     real array fba_y
//     integer fba_n = 0
//     timer fba_clock = null
//     trigger fba_hit = null
// endglobals

function FBA_OnHit takes nothing returns nothing
    local unit t = GetTriggerUnit()
    local integer i = 0
    loop
        exitwhen i >= fba_n
        if fba_def[i] == t then
            call Preload("PROBE h " + R2S(TimerGetElapsed(fba_clock)) + " " + fba_name[i] + " " + R2S(GetEventDamage()))
            if not IsUnitPaused(t) then
                call SetUnitX(t, fba_x[i])
                call SetUnitY(t, fba_y[i])
            endif
        endif
        set i = i + 1
    endloop
    call SetUnitState(t, UNIT_STATE_LIFE, GetUnitState(t, UNIT_STATE_MAX_LIFE))
    set t = null
endfunction

function FBA_Tough takes unit u returns nothing
    call BlzSetUnitMaxHP(u, 100000)
    call SetUnitState(u, UNIT_STATE_LIFE, 100000.0)
endfunction

// A hero of player 0 at (x, y - 90), level 5, with `skill` learned `n` times and 100000 mana.
function FBA_Hero takes integer id, integer skill, integer n, real x, real y returns unit
    local unit a = CreateUnit(Player(0), id, x, y - 90.0, 90.0)
    local integer i = 0
    call SetHeroLevel(a, 5, false)
    loop
        exitwhen i >= n
        call SelectHeroSkill(a, skill)
        set i = i + 1
    endloop
    call BlzSetUnitMaxMana(a, 100000)
    call SetUnitState(a, UNIT_STATE_MANA, 100000.0)
    return a
endfunction

// An attacker of `kind` for a defender at (x, y): 1 Paladin, 2 Paladin with Claws, 3 Paladin with Orb of Fire,
// 4 Blademaster with Critical Strike, 5 Priestess with Searing Arrows, 6 plain Priestess, 7 Mortar Team, 8 Mortar Team
// with Fragmentation Shards, 9 Priestess with Trueshot, 10 Priestess with Trueshot and Searing Arrows, 11 Blademaster
// with Wind Walk, 12 plain Blademaster, 13 Dark Ranger with Black Arrow, 14 plain Dark Ranger, 15 Paladin with Orb of
// Annihilation, 16 Priestess with Cold Arrows. Mortars stand 500 south (their minimum range is 250), the others 90.
function FBA_Attacker takes integer kind, real x, real y returns unit
    local unit a
    if kind <= 3 then
        set a = CreateUnit(Player(0), 'Hpal', x, y - 90.0, 90.0)
        if kind == 2 then
            call UnitAddItemById(a, 'ratc')
        elseif kind == 3 then
            call UnitAddItemById(a, 'ofir')
        endif
    elseif kind == 4 then
        set a = CreateUnit(Player(0), 'Obla', x, y - 90.0, 90.0)
        call SetHeroLevel(a, 5, false)
        call SelectHeroSkill(a, 'AOcr')
        call SelectHeroSkill(a, 'AOcr')
        call SelectHeroSkill(a, 'AOcr')
    elseif kind <= 6 then
        set a = CreateUnit(Player(0), 'Emoo', x, y - 90.0, 90.0)
        call SetHeroLevel(a, 5, false)
        if kind == 5 then
            call SelectHeroSkill(a, 'AHfa')
            call SelectHeroSkill(a, 'AHfa')
            call SelectHeroSkill(a, 'AHfa')
            call BlzSetUnitMaxMana(a, 100000)
            call SetUnitState(a, UNIT_STATE_MANA, 100000.0)
            call IssueImmediateOrder(a, "flamingarrows")
        endif
    elseif kind == 7 then
        set a = CreateUnit(Player(0), 'hmtm', x, y - 500.0, 90.0)
    elseif kind == 8 then
        set a = CreateUnit(Player(3), 'hmtm', x, y - 500.0, 90.0)
    elseif kind == 9 then
        set a = FBA_Hero('Emoo', 'AEar', 2, x, y)
    elseif kind == 10 then
        set a = FBA_Hero('Emoo', 'AEar', 2, x, y)
        call SelectHeroSkill(a, 'AHfa')
        call SelectHeroSkill(a, 'AHfa')
        call SelectHeroSkill(a, 'AHfa')
        call IssueImmediateOrder(a, "flamingarrows")
    elseif kind == 11 then
        set a = FBA_Hero('Obla', 'AOwk', 3, x, y)
    elseif kind == 12 then
        set a = FBA_Hero('Obla', 0, 0, x, y)
    elseif kind == 13 then
        set a = FBA_Hero('Nbrn', 'ANba', 3, x, y)
        call IssueImmediateOrder(a, "blackarrowon")
    elseif kind == 14 then
        set a = FBA_Hero('Nbrn', 0, 0, x, y)
    elseif kind == 15 then
        set a = CreateUnit(Player(0), 'Hpal', x, y - 90.0, 90.0)
        call UnitAddAbility(a, 'ANak')
    else
        set a = FBA_Hero('Emoo', 0, 0, x, y)
        call UnitAddAbility(a, 'AHca')
        call SetUnitAbilityLevel(a, 'AHca', 3)
        call IssueImmediateOrder(a, "coldarrows")
    endif
    call FBA_Tough(a)
    return a
endfunction

// One group: a defender (`def` 1 Footman, 2 Mountain Giant, 3 Gnoll Brute) with `armor`, attacked by `kind`.
function FBA_Group takes integer def, real armor, integer kind, real x, real y, string name returns nothing
    local unit d
    local unit a
    if def == 1 then
        set d = CreateUnit(Player(2), 'hfoo', x, y, 270.0)
    elseif def == 2 then
        set d = CreateUnit(Player(1), 'emtg', x, y, 270.0)
    else
        set d = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngnb', x, y, 270.0)
    endif
    call UnitRemoveAbility(d, 'Aatk')
    call FBA_Tough(d)
    call BlzSetUnitArmor(d, armor)
    call TriggerRegisterUnitEvent(fba_hit, d, EVENT_UNIT_DAMAGED)
    if def != 2 then
        call PauseUnit(d, true)
    endif
    set fba_def[fba_n] = d
    set fba_name[fba_n] = name
    set fba_x[fba_n] = x
    set fba_y[fba_n] = y
    call Preload("PROBE p " + name + " " + I2S(R2I(x)) + " " + I2S(R2I(y)) + " " + I2S(GetTerrainCliffLevel(x, y)))
    set a = FBA_Attacker(kind, x, y)
    set fba_att[fba_n] = a
    set fba_kind[fba_n] = kind
    set fba_n = fba_n + 1
    if kind != 11 then
        call IssueTargetOrder(a, "attack", d)
    endif
    set d = null
    set a = null
endfunction

// Every 0.25 s: a Wind Walk Blademaster that has lost its Wind Walk casts it again (cooldown ended), and one that is
// walking attacks. Its first hit out of each walk carries the backstab.
function FBA_Walk takes nothing returns nothing
    local integer i = 0
    local unit a
    loop
        exitwhen i >= fba_n
        if fba_kind[i] == 11 then
            set a = fba_att[i]
            if GetUnitAbilityLevel(a, 'BOwk') == 0 then
                call BlzEndUnitAbilityCooldown(a, 'AOwk')
                call IssueImmediateOrder(a, "windwalk")
            elseif GetUnitCurrentOrder(a) != OrderId("attack") then
                call IssueTargetOrder(a, "attack", fba_def[i])
            endif
        endif
        set i = i + 1
    endloop
    set a = null
endfunction

function FBA_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("flat-bonus-armor.txt")
endfunction

function FBA_Go takes nothing returns nothing
    set fba_hit = CreateTrigger()
    call TriggerAddAction(fba_hit, function FBA_OnHit)
    set fba_clock = CreateTimer()
    call TimerStart(fba_clock, 1000.0, false, null)
    call FBA_Group(1, 0.0, 1, -4400.0, -2500.0, "f0-pal")
    call FBA_Group(1, 0.0, 2, -3600.0, -2500.0, "f0-claw")
    call FBA_Group(1, 0.0, 3, -2800.0, -2500.0, "f0-fire")
    call FBA_Group(1, 10.0, 1, -2000.0, -2500.0, "f10-pal")
    call FBA_Group(1, 10.0, 2, -1200.0, -2500.0, "f10-claw")
    call FBA_Group(1, 10.0, 3, -400.0, -2500.0, "f10-fire")
    call FBA_Group(2, 0.0, 1, -4400.0, -3300.0, "gi-pal")
    call FBA_Group(2, 0.0, 2, -3600.0, -3300.0, "gi-claw")
    call FBA_Group(2, 0.0, 3, -2800.0, -3300.0, "gi-fire")
    call FBA_Group(2, 0.0, 4, -2000.0, -3300.0, "gi-bm")
    call FBA_Group(3, 10.0, 1, -1200.0, -3300.0, "cr-pal")
    call FBA_Group(3, 10.0, 3, -400.0, -3300.0, "cr-fire")
    call FBA_Group(1, 10.0, 5, -4400.0, -4100.0, "f10-ps")
    call FBA_Group(1, 10.0, 6, -3600.0, -4100.0, "f10-pn")
    call FBA_Group(1, 0.0, 7, -2800.0, -4100.0, "f0-mt")
    call FBA_Group(1, 0.0, 8, -2000.0, -4100.0, "f0-ms")
    call FBA_Group(1, 10.0, 7, -1200.0, -4100.0, "f10-mt")
    call FBA_Group(1, 10.0, 8, -400.0, -4100.0, "f10-ms")
    call FBA_Group(1, 10.0, 9, -4400.0, -4900.0, "f10-pt")
    call FBA_Group(1, 10.0, 10, -3600.0, -4900.0, "f10-pst")
    call FBA_Group(1, 10.0, 11, -2800.0, -4900.0, "f10-wk")
    call FBA_Group(1, 10.0, 12, -2000.0, -4900.0, "f10-bm0")
    call FBA_Group(1, 10.0, 13, -1200.0, -4900.0, "f10-ba")
    call FBA_Group(1, 10.0, 14, -400.0, -4900.0, "f10-dr")
    call FBA_Group(1, 10.0, 15, 400.0, -4100.0, "f10-oa")
    call FBA_Group(1, 10.0, 16, 400.0, -4900.0, "f10-ca")
    call TimerStart(CreateTimer(), 0.25, true, function FBA_Walk)
    call TimerStart(CreateTimer(), 30.0, false, function FBA_End)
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
    call SetPlayerTechResearched(Player(1), 'Rehs', 1)
    call SetPlayerTechResearched(Player(3), 'Rhfs', 1)
    call TimerStart(CreateTimer(), 1.0, false, function FBA_Go)
endfunction

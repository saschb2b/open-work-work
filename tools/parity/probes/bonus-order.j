// Where 1.29.2 puts Hardened Skin among an attack's bonuses, and whether armor reduces the flat bonuses (#2186).
// Each group is one attacker of player 0 and one defender, 800 apart from the next group; defenders have Aatk removed,
// attackers and defenders 100000 life, topped up after each hit. Heroes have agility 1 and a 1x1 die, so their roll is
// fixed: Blademaster base 8 (roll 10), Priestess base 0 (roll 2).
//   hs-*   a Mountain Giant of player 1, Hardened Skin researched (Assk: 12 off, at least 3), armor 0
//   a0-*   a Footman of player 2, armor 0          a10-*  the same with armor 10
//   *-bm   Blademaster, Critical Strike 3 (x4, 15 %)
//   *-ps   Priestess of the Moon, Searing Arrows 3 (+30) on autocast    *-pn  the same without Searing Arrows
//   *-fc   Footman carrying Claws of Attack +12                         *-fn  a plain Footman
// Lines:
//   p <name> <x> <y> <cliff level>   where each defender stands at the start
//   h <t> <name> <damage>            one hit on the group's defender
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/bonus-order.j
// globals
//     unit array bo_def
//     string array bo_name
//     integer bo_n = 0
//     timer bo_clock = null
//     trigger bo_hit = null
// endglobals

function BO_OnHit takes nothing returns nothing
    local unit t = GetTriggerUnit()
    local integer i = 0
    loop
        exitwhen i >= bo_n
        if bo_def[i] == t then
            call Preload("PROBE h " + R2S(TimerGetElapsed(bo_clock)) + " " + bo_name[i] + " " + R2S(GetEventDamage()))
        endif
        set i = i + 1
    endloop
    call SetUnitState(t, UNIT_STATE_LIFE, GetUnitState(t, UNIT_STATE_MAX_LIFE))
    set t = null
endfunction

function BO_Tough takes unit u returns nothing
    call BlzSetUnitMaxHP(u, 100000)
    call SetUnitState(u, UNIT_STATE_LIFE, 100000.0)
endfunction

// An attacker of kind `kind` at (x, y - 90): 1 Blademaster with Critical Strike, 2 Priestess with Searing Arrows,
// 3 plain Priestess, 4 Footman with Claws of Attack +12, 5 plain Footman.
function BO_Attacker takes integer kind, real x, real y returns unit
    local unit a
    if kind == 1 then
        set a = CreateUnit(Player(0), 'Obla', x, y - 90.0, 90.0)
    elseif kind == 2 or kind == 3 then
        set a = CreateUnit(Player(0), 'Emoo', x, y - 90.0, 90.0)
    else
        set a = CreateUnit(Player(0), 'hfoo', x, y - 90.0, 90.0)
    endif
    if kind <= 3 then
        call SetHeroLevel(a, 5, false)
        call SetHeroAgi(a, 1, true)
        call BlzSetUnitDiceNumber(a, 1, 0)
        call BlzSetUnitDiceSides(a, 1, 0)
        if kind == 1 then
            call BlzSetUnitBaseDamage(a, 8, 0)
            call SelectHeroSkill(a, 'AOcr')
            call SelectHeroSkill(a, 'AOcr')
            call SelectHeroSkill(a, 'AOcr')
        else
            call BlzSetUnitBaseDamage(a, 0, 0)
        endif
        if kind == 2 then
            call SelectHeroSkill(a, 'AHfa')
            call SelectHeroSkill(a, 'AHfa')
            call SelectHeroSkill(a, 'AHfa')
            call BlzSetUnitMaxMana(a, 100000)
            call SetUnitState(a, UNIT_STATE_MANA, 100000.0)
            call IssueImmediateOrder(a, "flamingarrows")
        endif
    elseif kind == 4 then
        call UnitAddItemById(a, 'ratc')
    endif
    call BO_Tough(a)
    return a
endfunction

// One group: a defender (`def` 1 = Hardened Skin giant of player 1, 2 = Footman of player 2) with `armor`, attacked
// by an attacker of `kind`.
function BO_Group takes integer def, real armor, integer kind, real x, real y, string name returns nothing
    local unit d
    local unit a
    if def == 1 then
        set d = CreateUnit(Player(1), 'emtg', x, y, 270.0)
    else
        set d = CreateUnit(Player(2), 'hfoo', x, y, 270.0)
    endif
    call UnitRemoveAbility(d, 'Aatk')
    call BO_Tough(d)
    call BlzSetUnitArmor(d, armor)
    call TriggerRegisterUnitEvent(bo_hit, d, EVENT_UNIT_DAMAGED)
    set bo_def[bo_n] = d
    set bo_name[bo_n] = name
    set bo_n = bo_n + 1
    call Preload("PROBE p " + name + " " + I2S(R2I(x)) + " " + I2S(R2I(y)) + " " + I2S(GetTerrainCliffLevel(x, y)))
    set a = BO_Attacker(kind, x, y)
    call IssueTargetOrder(a, "attack", d)
    set d = null
    set a = null
endfunction

function BO_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("bonus-order.txt")
endfunction

function BO_Go takes nothing returns nothing
    set bo_hit = CreateTrigger()
    call TriggerAddAction(bo_hit, function BO_OnHit)
    set bo_clock = CreateTimer()
    call TimerStart(bo_clock, 1000.0, false, null)
    call BO_Group(1, 0.0, 1, -4400.0, -2500.0, "hs-bm")
    call BO_Group(1, 0.0, 2, -3600.0, -2500.0, "hs-ps")
    call BO_Group(1, 0.0, 3, -2800.0, -2500.0, "hs-pn")
    call BO_Group(1, 0.0, 4, -2000.0, -2500.0, "hs-fc")
    call BO_Group(1, 0.0, 5, -1200.0, -2500.0, "hs-fn")
    call BO_Group(2, 0.0, 2, -4400.0, -3300.0, "a0-ps")
    call BO_Group(2, 0.0, 3, -3600.0, -3300.0, "a0-pn")
    call BO_Group(2, 0.0, 4, -2800.0, -3300.0, "a0-fc")
    call BO_Group(2, 0.0, 5, -2000.0, -3300.0, "a0-fn")
    call BO_Group(2, 10.0, 2, -4400.0, -4100.0, "a10-ps")
    call BO_Group(2, 10.0, 3, -3600.0, -4100.0, "a10-pn")
    call BO_Group(2, 10.0, 4, -2800.0, -4100.0, "a10-fc")
    call BO_Group(2, 10.0, 5, -2000.0, -4100.0, "a10-fn")
    call TimerStart(CreateTimer(), 40.0, false, function BO_End)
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
    call TimerStart(CreateTimer(), 1.0, false, function BO_Go)
endfunction

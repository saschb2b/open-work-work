// Combat math of real attacks in 1.29.2: per attacker type, when each swing starts (EVENT_PLAYER_UNIT_ATTACKED) and
// each hit lands (EVENT_UNIT_DAMAGED, GetEventDamage), for 40 s. Each attacker (Player 0) is ordered to attack a
// paused enemy Footman (Player 1, armor 0, 100000 hit points); columns 380 apart. The Mortar Team, Demolisher and
// Pit Lord (Cleaving Attack 3) targets have neighbours: enemy Footmen 60, 130 and 220 from the target and a Player 0
// Footman 60 from it, to see splash fall-off, cleave and friendly fire. Blademaster has Critical Strike 3, Mountain
// King Bash 3. Lines:
//   a <t> <attacker>                    a swing starts
//   h <t> <attacker> <target> <damage>  a hit lands (target: main, n60, n130, n220, own60)
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/combat-attacks.j
// globals
//     unit array cat_att
//     string array cat_name
//     integer cat_n = 0
//     unit array cat_tgt
//     string array cat_tname
//     integer cat_tn = 0
//     timer cat_clock = null
//     trigger cat_hit = null
// endglobals

function CAT_Idx takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= cat_n
        if cat_att[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function CAT_TName takes unit u returns string
    local integer i = 0
    loop
        exitwhen i >= cat_tn
        if cat_tgt[i] == u then
            return cat_tname[i]
        endif
        set i = i + 1
    endloop
    return "?"
endfunction

function CAT_T takes nothing returns string
    return R2S(TimerGetElapsed(cat_clock))
endfunction

function CAT_OnHit takes nothing returns nothing
    local integer i = CAT_Idx(GetEventDamageSource())
    local unit t = GetTriggerUnit()
    if i >= 0 then
        call Preload("PROBE h " + CAT_T() + " " + cat_name[i] + " " + CAT_TName(t) + " " + R2S(GetEventDamage()))
    endif
    call SetUnitState(t, UNIT_STATE_LIFE, GetUnitState(t, UNIT_STATE_MAX_LIFE))
    set t = null
endfunction

function CAT_OnSwing takes nothing returns nothing
    local integer i = CAT_Idx(GetAttacker())
    if i >= 0 then
        call Preload("PROBE a " + CAT_T() + " " + cat_name[i])
    endif
endfunction

function CAT_Target takes integer owner, real x, real y, string name returns unit
    local unit u = CreateUnit(Player(owner), 'hfoo', x, y, 90.0)
    call PauseUnit(u, true)
    call BlzSetUnitMaxHP(u, 100000)
    call SetUnitState(u, UNIT_STATE_LIFE, 100000.0)
    call BlzSetUnitArmor(u, 0.0)
    call TriggerRegisterUnitEvent(cat_hit, u, EVENT_UNIT_DAMAGED)
    set cat_tgt[cat_tn] = u
    set cat_tname[cat_tn] = name
    set cat_tn = cat_tn + 1
    return u
endfunction

function CAT_Pair takes integer id, string name, real dist, boolean crowd returns unit
    local real x = -4400.0 + 380.0 * ModuloInteger(cat_n, 15)
    local real y = -2600.0 - 900.0 * (cat_n / 15)
    local unit a = CreateUnit(Player(0), id, x, y, 270.0)
    local unit t = CAT_Target(1, x, y - dist, "main")
    if crowd then
        call CAT_Target(1, x + 60.0, y - dist, "n60")
        call CAT_Target(1, x - 130.0, y - dist, "n130")
        call CAT_Target(1, x, y - dist - 220.0, "n220")
        call CAT_Target(0, x, y - dist + 60.0, "own60")
    endif
    set cat_att[cat_n] = a
    set cat_name[cat_n] = name
    set cat_n = cat_n + 1
    call IssueTargetOrder(a, "attack", t)
    set t = null
    return a
endfunction

function CAT_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("combat-attacks.txt")
endfunction

function CAT_Go takes nothing returns nothing
    local unit u
    local trigger tr = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(tr, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerRegisterPlayerUnitEvent(tr, Player(1), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(tr, function CAT_OnSwing)
    set cat_hit = CreateTrigger()
    call TriggerAddAction(cat_hit, function CAT_OnHit)
    set cat_clock = CreateTimer()
    call TimerStart(cat_clock, 1000.0, false, null)
    call CAT_Pair('hfoo', "footman", 120.0, false)
    call CAT_Pair('hrif', "rifleman", 400.0, false)
    call CAT_Pair('hkni', "knight", 120.0, false)
    call CAT_Pair('hsor', "sorceress", 400.0, false)
    call CAT_Pair('ogru', "grunt", 120.0, false)
    call CAT_Pair('ohun', "headhunter", 400.0, false)
    call CAT_Pair('ugho', "ghoul", 120.0, false)
    call CAT_Pair('ucry', "cryptfiend", 400.0, false)
    call CAT_Pair('earc', "archer", 400.0, false)
    call CAT_Pair('esen', "huntress", 120.0, false)
    call CAT_Pair('ninf', "infernal", 120.0, false)
    call CAT_Pair('hgyr', "flyingmachine", 300.0, false)
    call CAT_Pair('ufro', "frostwyrm", 300.0, false)
    call CAT_Pair('Hpal', "paladin", 120.0, false)
    call CAT_Pair('Hamg', "archmage", 400.0, false)
    call CAT_Pair('hmtm', "mortar", 700.0, true)
    call CAT_Pair('ocat', "demolisher", 700.0, true)
    set u = CAT_Pair('Nplh', "pitlord", 120.0, true)
    call SetHeroLevel(u, 5, false)
    call SelectHeroSkill(u, 'ANca')
    call SelectHeroSkill(u, 'ANca')
    call SelectHeroSkill(u, 'ANca')
    set u = CAT_Pair('Obla', "blademaster", 120.0, false)
    call SetHeroLevel(u, 5, false)
    call SelectHeroSkill(u, 'AOcr')
    call SelectHeroSkill(u, 'AOcr')
    call SelectHeroSkill(u, 'AOcr')
    set u = CAT_Pair('Hmkg', "mountainking", 120.0, false)
    call SetHeroLevel(u, 5, false)
    call SelectHeroSkill(u, 'AHbh')
    call SelectHeroSkill(u, 'AHbh')
    call SelectHeroSkill(u, 'AHbh')
    call CAT_Pair('Hdgo', "dkfake", 120.0, false)
    call TimerStart(CreateTimer(), 40.0, false, function CAT_End)
    set u = null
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
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 1.0, false, function CAT_Go)
endfunction

// Combat math, second batch, in 1.29.2: uphill misses, Cleaving Attack and Demolisher splash radii, Endurance and
// Trueshot Aura, weapon upgrades and Marksmanship in real damage, siege and Masonry against buildings. 40 s.
//   uphill: Archers (Improved Bows) and Riflemen (Long Rifles) on cliff level 2 shooting Footmen on level 3 450 away,
//           fog off; "flat" the same on level ground.
//   cleave: a level-5 Pit Lord with Cleaving Attack 3 (Area 200) hits a Footman; enemy Footmen stand c<d> at d from
//           the target. splash: a Demolisher's target with Footmen s<d> at d from it.
//   aura: Footmen beside a Tauren Chieftain with Endurance Aura 3; Archers beside a Priestess with Trueshot Aura 3.
//   upg: Player 2 (Rhme/Rome 3, Remk, Rhra 3) Footmen, Archers, Riflemen.
//   siege: Demolisher, Mortar Team, Footman, Knight against Farms of Player 1 (no Masonry) and Player 3 (Masonry 3).
// Targets are paused, armor 0 for units (buildings keep theirs), 100000 life, topped up after each hit. Lines:
//   a <t> <attacker>    h <t> <attacker> <target> <damage>
// Splice into (4)LostTemple.w3m and run on both engines.
// globals
//     unit array ca2_att
//     string array ca2_name
//     integer ca2_n = 0
//     unit array ca2_tgt
//     string array ca2_tname
//     integer ca2_tn = 0
//     timer ca2_clock = null
//     trigger ca2_hit = null
// endglobals

function CA2_Idx takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= ca2_n
        if ca2_att[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function CA2_TName takes unit u returns string
    local integer i = 0
    loop
        exitwhen i >= ca2_tn
        if ca2_tgt[i] == u then
            return ca2_tname[i]
        endif
        set i = i + 1
    endloop
    return "?"
endfunction

function CA2_OnHit takes nothing returns nothing
    local integer i = CA2_Idx(GetEventDamageSource())
    local unit t = GetTriggerUnit()
    if i >= 0 then
        call Preload("PROBE h " + R2S(TimerGetElapsed(ca2_clock)) + " " + ca2_name[i] + " " + CA2_TName(t) + " " + R2S(GetEventDamage()))
    endif
    call SetUnitState(t, UNIT_STATE_LIFE, GetUnitState(t, UNIT_STATE_MAX_LIFE))
    set t = null
endfunction

function CA2_OnSwing takes nothing returns nothing
    local integer i = CA2_Idx(GetAttacker())
    if i >= 0 then
        call Preload("PROBE a " + R2S(TimerGetElapsed(ca2_clock)) + " " + ca2_name[i])
    endif
endfunction

function CA2_Tgt takes integer owner, integer id, real x, real y, string name returns unit
    local unit u = CreateUnit(Player(owner), id, x, y, 90.0)
    call PauseUnit(u, true)
    call BlzSetUnitMaxHP(u, 100000)
    call SetUnitState(u, UNIT_STATE_LIFE, 100000.0)
    if not IsUnitType(u, UNIT_TYPE_STRUCTURE) then
        call BlzSetUnitArmor(u, 0.0)
    endif
    call TriggerRegisterUnitEvent(ca2_hit, u, EVENT_UNIT_DAMAGED)
    set ca2_tgt[ca2_tn] = u
    set ca2_tname[ca2_tn] = name
    set ca2_tn = ca2_tn + 1
    return u
endfunction

function CA2_Att takes integer owner, integer id, real x, real y, string name, unit t returns unit
    local unit a = CreateUnit(Player(owner), id, x, y, 270.0)
    set ca2_att[ca2_n] = a
    set ca2_name[ca2_n] = name
    set ca2_n = ca2_n + 1
    call IssueTargetOrder(a, "attack", t)
    return a
endfunction

function CA2_Pair takes integer owner, integer id, real x, real y, real dist, string name returns unit
    return CA2_Att(owner, id, x, y, name, CA2_Tgt(1, 'hfoo', x, y - dist, name + "-t"))
endfunction

function CA2_Ring takes real x, real y, string prefix, real d, real ang returns nothing
    call CA2_Tgt(1, 'hfoo', x + d * Cos(ang * bj_DEGTORAD), y + d * Sin(ang * bj_DEGTORAD), prefix + I2S(R2I(d)))
endfunction

function CA2_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("combat-attacks-2.txt")
endfunction

function CA2_Hero takes unit u, integer skill returns nothing
    call SetHeroLevel(u, 5, false)
    call SelectHeroSkill(u, skill)
    call SelectHeroSkill(u, skill)
    call SelectHeroSkill(u, skill)
endfunction

function CA2_Go takes nothing returns nothing
    local unit u
    local unit t
    local integer k = 0
    local real x
    local trigger tr = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(tr, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerRegisterPlayerUnitEvent(tr, Player(1), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerRegisterPlayerUnitEvent(tr, Player(3), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(tr, function CA2_OnSwing)
    set ca2_hit = CreateTrigger()
    call TriggerAddAction(ca2_hit, function CA2_OnHit)
    set ca2_clock = CreateTimer()
    call TimerStart(ca2_clock, 1000.0, false, null)
    // Uphill (targets on level 3 north of the cliff, shooters on level 2) and flat controls.
    loop
        exitwhen k >= 4
        set x = -1800.0 + 130.0 * k
        call CA2_Att(0, 'earc', x, -2250.0, "up-archer" + I2S(k), CA2_Tgt(1, 'hfoo', x, -1800.0, "up-archer" + I2S(k) + "-t"))
        call CA2_Pair(0, 'earc', -4400.0 + 130.0 * k, -2500.0, 450.0, "flat-archer" + I2S(k))
        set k = k + 1
    endloop
    set k = 0
    loop
        exitwhen k >= 4
        set x = -1200.0 + 130.0 * k
        call CA2_Att(0, 'hrif', x, -2250.0, "up-rifle" + I2S(k), CA2_Tgt(1, 'hfoo', x, -1800.0, "up-rifle" + I2S(k) + "-t"))
        call CA2_Pair(0, 'hrif', -3800.0 + 130.0 * k, -2500.0, 450.0, "flat-rifle" + I2S(k))
        set k = k + 1
    endloop
    // Cleave rings round the Pit Lord's target, away from the Pit Lord (south of the target).
    set u = CA2_Pair(0, 'Nplh', -3000.0, -2500.0, 120.0, "pitlord")
    call CA2_Hero(u, 'ANca')
    call CA2_Ring(-3000.0, -2620.0, "c", 180.0, 270.0)
    call CA2_Ring(-3000.0, -2620.0, "c", 195.0, 240.0)
    call CA2_Ring(-3000.0, -2620.0, "c", 205.0, 300.0)
    call CA2_Ring(-3000.0, -2620.0, "c", 215.0, 210.0)
    call CA2_Ring(-3000.0, -2620.0, "c", 225.0, 330.0)
    call CA2_Ring(-3000.0, -2620.0, "c", 240.0, 180.0)
    call CA2_Ring(-3000.0, -2620.0, "c", 260.0, 0.0)
    call CA2_Ring(-3000.0, -2620.0, "c", 290.0, 255.0)
    // Demolisher splash rings.
    call CA2_Pair(0, 'ocat', -2200.0, -2500.0, 700.0, "demolisher")
    call CA2_Ring(-2200.0, -3200.0, "s", 30.0, 270.0)
    call CA2_Ring(-2200.0, -3200.0, "s", 55.0, 0.0)
    call CA2_Ring(-2200.0, -3200.0, "s", 80.0, 180.0)
    call CA2_Ring(-2200.0, -3200.0, "s", 105.0, 300.0)
    call CA2_Ring(-2200.0, -3200.0, "s", 130.0, 225.0)
    call CA2_Ring(-2200.0, -3200.0, "s", 155.0, 45.0)
    call CA2_Ring(-2200.0, -3200.0, "s", 175.0, 135.0)
    call CA2_Ring(-2200.0, -3200.0, "s", 200.0, 340.0)
    // Auras.
    set u = CreateUnit(Player(0), 'Otch', -1000.0, -2900.0, 270.0)
    call CA2_Hero(u, 'AOae')
    call PauseUnit(u, true)
    call CA2_Pair(0, 'hfoo', -1080.0, -2950.0, 120.0, "aura-footman0")
    call CA2_Pair(0, 'hfoo', -920.0, -2950.0, 120.0, "aura-footman1")
    call CA2_Pair(0, 'hfoo', 200.0, -2950.0, 120.0, "ctl-footman")
    set u = CreateUnit(Player(0), 'Emoo', -400.0, -2900.0, 270.0)
    call CA2_Hero(u, 'AEar')
    call PauseUnit(u, true)
    call CA2_Pair(0, 'earc', -480.0, -2950.0, 450.0, "aura-archer0")
    call CA2_Pair(0, 'earc', -320.0, -2950.0, 450.0, "aura-archer1")
    // Upgrades on Player 2.
    call SetPlayerTechResearched(Player(2), 'Rhme', 3)
    call SetPlayerTechResearched(Player(2), 'Rhra', 3)
    call SetPlayerTechResearched(Player(2), 'Remk', 1)
    call SetPlayerTechResearched(Player(2), 'Resm', 3)
    call CA2_Pair(2, 'hfoo', 800.0, -2500.0, 120.0, "upg-footman")
    call CA2_Pair(2, 'earc', 1000.0, -2500.0, 450.0, "upg-archer")
    call CA2_Pair(2, 'hrif', 1200.0, -2500.0, 450.0, "upg-rifle")
    call CA2_Pair(0, 'hfoo', 1400.0, -2500.0, 120.0, "base-footman")
    // Siege against Farms; Player 3 has Masonry 3.
    call SetPlayerTechResearched(Player(3), 'Rhac', 3)
    call CA2_Att(0, 'ocat', -4300.0, -3700.0, "siege-demo-p1", CA2_Tgt(1, 'hhou', -4300.0, -3200.0, "farm1-demo"))
    call CA2_Att(0, 'ocat', -3700.0, -3700.0, "siege-demo-p3", CA2_Tgt(3, 'hhou', -3700.0, -3200.0, "farm3-demo"))
    call CA2_Att(0, 'hmtm', -3100.0, -3800.0, "siege-mortar-p1", CA2_Tgt(1, 'hhou', -3100.0, -3200.0, "farm1-mortar"))
    call CA2_Att(0, 'hfoo', -2500.0, -3330.0, "siege-foot-p1", CA2_Tgt(1, 'hhou', -2500.0, -3200.0, "farm1-foot"))
    call CA2_Att(0, 'hfoo', -1900.0, -3330.0, "siege-foot-p3", CA2_Tgt(3, 'hhou', -1900.0, -3200.0, "farm3-foot"))
    call CA2_Att(0, 'hkni', -1300.0, -3330.0, "siege-knight-p1", CA2_Tgt(1, 'hhou', -1300.0, -3200.0, "farm1-knight"))
    call TimerStart(CreateTimer(), 40.0, false, function CA2_End)
    set u = null
    set t = null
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
    call SetPlayerTechResearched(Player(0), 'Reib', 1)
    call SetPlayerTechResearched(Player(0), 'Rhri', 1)
    call TimerStart(CreateTimer(), 1.0, false, function CA2_Go)
endfunction

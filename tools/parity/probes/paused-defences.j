// Do a paused unit's passive defences work in 1.29.2 (#2088)? A paused unit never evades (#1712); this asks the same
// of Hardened Skin, Thorns Aura and Spiked Carapace. Player 1 owns a paused and an unpaused copy of each defender,
// 1200 apart so no aura reaches another group. Their attack is removed so they cannot strike back. A Footman of
// player 0 attacks each for 40 s. Defenders and Footmen have armor 0 and 100000 life, topped up after each hit.
//   giant    Mountain Giant, Hardened Skin researched (Assk: 12 off a hit, at least 3 left)
//   keeper   Keeper of the Grove at level 5 with Thorns Aura 3 (AEah: a melee attacker takes back a share)
//   crypt    Crypt Lord at level 5 with Spiked Carapace 3 (AUts: armor and a melee attacker takes back a share)
// Lines:
//   p <name> <x> <y> <cliff level>   where each unit stands at the start
//   h <t> <defender> <damage>        a Footman's hit on its defender
//   xy <defender> <x y> <x y> <order>   defender and Footman positions and defender order on each hit (#2188)
//   r <t> <footman> <damage>         damage a Footman takes (the returned share)
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/paused-defences.j
// globals
//     unit array pdf_def
//     unit array pdf_foot
//     string array pdf_name
//     integer pdf_n = 0
//     timer pdf_clock = null
//     trigger pdf_hit = null
// endglobals

function PDF_Idx takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= pdf_n
        if pdf_def[i] == u or pdf_foot[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function PDF_OnHit takes nothing returns nothing
    local unit t = GetTriggerUnit()
    local integer i = PDF_Idx(t)
    if i >= 0 and t == pdf_def[i] then
        call Preload("PROBE h " + R2S(TimerGetElapsed(pdf_clock)) + " " + pdf_name[i] + " " + R2S(GetEventDamage()))
        call Preload("PROBE xy " + pdf_name[i] + " " + I2S(R2I(GetUnitX(t))) + " " + I2S(R2I(GetUnitY(t))) + " " + I2S(R2I(GetUnitX(pdf_foot[i]))) + " " + I2S(R2I(GetUnitY(pdf_foot[i]))) + " " + I2S(GetUnitCurrentOrder(t)))
    elseif i >= 0 then
        call Preload("PROBE r " + R2S(TimerGetElapsed(pdf_clock)) + " " + pdf_name[i] + "-f " + R2S(GetEventDamage()))
    endif
    call SetUnitState(t, UNIT_STATE_LIFE, GetUnitState(t, UNIT_STATE_MAX_LIFE))
    set t = null
endfunction

function PDF_Where takes unit u, string name returns nothing
    call Preload("PROBE p " + name + " " + I2S(R2I(GetUnitX(u))) + " " + I2S(R2I(GetUnitY(u))) + " " + I2S(GetTerrainCliffLevel(GetUnitX(u), GetUnitY(u))))
endfunction

function PDF_Tough takes unit u returns nothing
    call BlzSetUnitMaxHP(u, 100000)
    call SetUnitState(u, UNIT_STATE_LIFE, 100000.0)
    call BlzSetUnitArmor(u, 0.0)
    call TriggerRegisterUnitEvent(pdf_hit, u, EVENT_UNIT_DAMAGED)
endfunction

// A defender of `id` at (x, y), its hero skill learned three times when `skill` is set, paused when `paused`, and a
// Footman 90 south of it ordered to attack it.
function PDF_Group takes integer id, integer skill, boolean paused, real x, real y, string name returns nothing
    local unit d = CreateUnit(Player(1), id, x, y, 270.0)
    local unit f = CreateUnit(Player(0), 'hfoo', x, y - 90.0, 90.0)
    if skill != 0 then
        call SetHeroLevel(d, 5, false)
        call SelectHeroSkill(d, skill)
        call SelectHeroSkill(d, skill)
        call SelectHeroSkill(d, skill)
    endif
    call UnitRemoveAbility(d, 'Aatk')
    call PDF_Tough(d)
    call PDF_Tough(f)
    set pdf_def[pdf_n] = d
    set pdf_foot[pdf_n] = f
    set pdf_name[pdf_n] = name
    set pdf_n = pdf_n + 1
    if paused then
        call PauseUnit(d, true)
    endif
    call PDF_Where(d, name)
    call PDF_Where(f, name + "-f")
    call IssueTargetOrder(f, "attack", d)
    set d = null
    set f = null
endfunction

function PDF_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("paused-defences.txt")
endfunction

function PDF_Go takes nothing returns nothing
    set pdf_hit = CreateTrigger()
    call TriggerAddAction(pdf_hit, function PDF_OnHit)
    set pdf_clock = CreateTimer()
    call TimerStart(pdf_clock, 1000.0, false, null)
    call PDF_Group('emtg', 0, true, -4400.0, -2500.0, "giant-paused")
    call PDF_Group('emtg', 0, false, -3200.0, -2500.0, "giant-free")
    call PDF_Group('Ekee', 'AEah', true, -2000.0, -2500.0, "keeper-paused")
    call PDF_Group('Ekee', 'AEah', false, -800.0, -2500.0, "keeper-free")
    call PDF_Group('Ucrl', 'AUts', true, -4400.0, -3700.0, "crypt-paused")
    call PDF_Group('Ucrl', 'AUts', false, -3200.0, -3700.0, "crypt-free")
    call TimerStart(CreateTimer(), 40.0, false, function PDF_End)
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
    call TimerStart(CreateTimer(), 1.0, false, function PDF_Go)
endfunction

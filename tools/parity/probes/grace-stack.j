//===========================================================================
// PROBE (#3084): how the abilities that lower the damage a unit takes combine: Elune's Grace ('Aegr', 65 % of piercing,
// 80 % of magic and spells), the Arcanite Shield's Defend (item 'arsh', 'AIdd', 70 % of piercing), Defend ('Adef',
// 50 % of piercing while on), Magic Defense ('Amdf', 33 % of magic and spells while on) and the Runed Bracers' spell
// resistance (item 'brac', 'AIsr', 33 % off). Lost Temple without its creeps.
// Rows: damage by UnitDamageTarget of the seven attack types in order (normal = spells, melee, pierce, siege, magic,
// chaos, hero), as GetEventDamage reads it, -1 without an event. n, m, u: DAMAGE_TYPE_NORMAL, MAGIC, UNIVERSAL.
// Behind them: spell-immune or not, and the move speed. A computer's unit puts its Defend up when it is hit.
// giant: piercing hits with the attack flag at a Mountain Giant with Hardened Skin (12 off), DAMAGE_TYPE_NORMAL, MAGIC,
// UNIVERSAL and ENHANCED. shell: hits of 100 at a unit with a fresh Anti-magic Shell (300), by UnitDamageTarget and by creep Thunder
// Bolts, 0.6 s apart.
// globals
//     unit gs_target = null
//     unit gs_source = null
//     real gs_amount = 0.0
//     real gs_hit = 100.0
//     trigger gs_event = null
//     unit gs_foe = null
//     unit gs_ally = null
//     unit gs_giant = null
//     unit gs_grace = null
//     unit array gs_caster
//     integer gs_tick = 0
//     integer gs_id = 0
//     boolean gs_bolts = false
//     string gs_row = ""
// endglobals
//===========================================================================
function GS_Hit takes nothing returns nothing
    set gs_amount = GetEventDamage()
endfunction

function GS_Row takes string name, damagetype d returns string
    local integer i = 0
    local string row = " | " + name
    loop
        exitwhen i > 6
        set gs_amount = -1.0
        call SetWidgetLife(gs_target, 1000.0)
        call UnitDamageTarget(gs_source, gs_target, gs_hit, false, false, ConvertAttackType(i), d, WEAPON_TYPE_WHOKNOWS)
        set row = row + " " + R2SW(gs_amount, 1, 2)
        set i = i + 1
    endloop
    return row
endfunction

// a and b: an ability to add, or an item to hold
function GS_Give takes integer id, boolean held returns nothing
    if id == 0 then
        return
    endif
    if held then
        call UnitAddItemById(gs_target, id)
    else
        call UnitAddAbility(gs_target, id)
    endif
endfunction

function GS_Scene takes string name, integer id, integer a, integer b, boolean held, string order, boolean paused returns nothing
    local string row
    set gs_target = CreateUnit(Player(1), id, -2700.0, -3000.0, 0.0)
    call GS_Give(a, held)
    call GS_Give(b, held and b != 'Aegr')
    if order != "" then
        call IssueImmediateOrder(gs_target, order)
    endif
    call PauseUnit(gs_target, paused)
    set gs_event = CreateTrigger()
    call TriggerAddAction(gs_event, function GS_Hit)
    call TriggerRegisterUnitEvent(gs_event, gs_target, EVENT_UNIT_DAMAGED)
    set row = GS_Row("n", DAMAGE_TYPE_NORMAL) + GS_Row("m", DAMAGE_TYPE_MAGIC) + GS_Row("u", DAMAGE_TYPE_UNIVERSAL)
    if IsUnitType(gs_target, UNIT_TYPE_MAGIC_IMMUNE) then
        set row = row + " | immune"
    else
        set row = row + " | open"
    endif
    call Preload("PROBE " + name + row + " " + I2S(R2I(GetUnitMoveSpeed(gs_target))))
    call DestroyTrigger(gs_event)
    call RemoveUnit(gs_target)
endfunction

function GS_Giant takes unit source, unit u, string name, real hit returns nothing
    local integer i = 0
    local damagetype d = DAMAGE_TYPE_NORMAL
    local string row = ""
    set gs_target = u
    set gs_event = CreateTrigger()
    call TriggerAddAction(gs_event, function GS_Hit)
    call TriggerRegisterUnitEvent(gs_event, gs_target, EVENT_UNIT_DAMAGED)
    loop
        exitwhen i >= 4
        if i == 1 then
            set d = DAMAGE_TYPE_MAGIC
        elseif i == 2 then
            set d = DAMAGE_TYPE_UNIVERSAL
        elseif i == 3 then
            set d = DAMAGE_TYPE_ENHANCED
        endif
        set gs_amount = -1.0
        call UnitDamageTarget(source, gs_target, hit, true, false, ATTACK_TYPE_PIERCE, d, WEAPON_TYPE_WHOKNOWS)
        set row = row + " " + R2SW(gs_amount, 1, 2)
        set i = i + 1
    endloop
    call Preload("PROBE giant" + name + " " + R2SW(hit, 1, 1) + " |" + row)
    call DestroyTrigger(gs_event)
endfunction

function GS_ShellHit takes nothing returns nothing
    if GetEventDamage() != 0.0 or not gs_bolts then
        set gs_row = gs_row + " " + R2SW(GetEventDamage(), 1, 2)
    else
        set gs_row = gs_row + " 0"
    endif
endfunction

function GS_ShellStart takes integer id, boolean bolts returns nothing
    local integer i = 0
    set gs_id = id
    set gs_bolts = bolts
    set gs_row = ""
    set gs_target = CreateUnit(Player(1), id, -3000.0, -4400.0, 0.0)
    set gs_caster[0] = CreateUnit(Player(1), 'uban', -3200.0, -4400.0, 0.0)
    call SetUnitState(gs_caster[0], UNIT_STATE_MANA, 400.0)
    call IssueTargetOrder(gs_caster[0], "antimagicshell", gs_target)
    loop
        exitwhen i >= 6
        set i = i + 1
        set gs_caster[i] = CreateUnit(Player(0), 'hmpr', -2700.0, -4700.0 + 100.0 * i, 180.0)
        call UnitAddAbility(gs_caster[i], 'ACtb')
        call UnitAddAbility(gs_caster[i], 'Abun')
        call SetUnitState(gs_caster[i], UNIT_STATE_MANA, 400.0)
    endloop
endfunction

function GS_ShellTick takes nothing returns nothing
    local integer i = 0
    set gs_tick = gs_tick + 1
    if gs_tick == 6 then
        call RemoveUnit(gs_caster[0])
        call PauseUnit(gs_target, true)
        set gs_event = CreateTrigger()
        call TriggerAddAction(gs_event, function GS_ShellHit)
        call TriggerRegisterUnitEvent(gs_event, gs_target, EVENT_UNIT_DAMAGED)
    endif
    if gs_tick >= 6 and gs_tick <= 11 then
        call SetWidgetLife(gs_target, 900.0)
        if gs_bolts then
            call IssueTargetOrder(gs_caster[gs_tick - 5], "creepthunderbolt", gs_target)
        else
            call UnitDamageTarget(gs_source, gs_target, 100.0, false, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_MAGIC, WEAPON_TYPE_WHOKNOWS)
        endif
    endif
    if gs_tick < 15 then
        return
    endif
    set gs_tick = 0
    if gs_bolts then
        set gs_row = " bolts |" + gs_row
    else
        set gs_row = " script |" + gs_row
    endif
    call Preload("PROBE shell " + GetUnitName(gs_target) + gs_row)
    call DestroyTrigger(gs_event)
    call RemoveUnit(gs_target)
    loop
        exitwhen i > 6
        call RemoveUnit(gs_caster[i])
        set i = i + 1
    endloop
    if gs_id == 'earc' and not gs_bolts then
        call GS_ShellStart('earc', true)
    elseif gs_id == 'earc' then
        call GS_ShellStart('Hpal', false)
    elseif not gs_bolts then
        call GS_ShellStart('Hpal', true)
    else
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("grace-stack.txt")
    endif
endfunction

function GS_Giants takes nothing returns nothing
    call GS_Giant(gs_source, gs_giant, " by its own player", 100.0)
    call GS_Giant(gs_ally, gs_giant, " by an ally", 100.0)
    call GS_Giant(gs_foe, gs_giant, "", 100.0)
    call GS_Giant(gs_foe, gs_grace, ", Aegr", 100.0)
    call GS_Giant(gs_foe, gs_giant, "", 14.0)
    call GS_Giant(gs_foe, gs_grace, ", Aegr", 14.0)
    call GS_Giant(gs_foe, gs_grace, ", Aegr", 20.0)
    call RemoveUnit(gs_giant)
    call RemoveUnit(gs_grace)
    call RemoveUnit(gs_foe)
    call RemoveUnit(gs_ally)
    call GS_ShellStart('earc', false)
    call TimerStart(CreateTimer(), 0.6, true, function GS_ShellTick)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set g = null
    call SetPlayerTechResearched(Player(1), 'Rhde', 1)
    set gs_source = CreateUnit(Player(0), 'hfoo', -2250.0, -3000.0, 180.0)
    call PauseUnit(gs_source, true)
    call GS_Scene("Archer, paused", 'earc', 0, 0, false, "", true)
    call GS_Scene("Archer", 'earc', 0, 0, false, "", false)
    call GS_Scene("Footman, Defend", 'hfoo', 0, 0, false, "defend", false)
    call GS_Scene("Footman, Defend, Aegr", 'hfoo', 'Aegr', 0, false, "defend", false)
    call GS_Scene("Footman, Defend, AIdd", 'hfoo', 'AIdd', 0, false, "defend", false)
    call GS_Scene("Footman, Aegr, AIdd", 'hfoo', 'Aegr', 'AIdd', false, "", false)
    call GS_Scene("Footman, AIdd, Aegr", 'hfoo', 'AIdd', 'Aegr', false, "", false)
    call GS_Scene("Paladin", 'Hpal', 0, 0, false, "", false)
    call GS_Scene("Paladin, shield", 'Hpal', 'arsh', 0, true, "", false)
    call GS_Scene("Paladin, two shields", 'Hpal', 'arsh', 'arsh', true, "", false)
    call GS_Scene("Paladin, shield, Aegr", 'Hpal', 'arsh', 'Aegr', true, "", false)
    call GS_Scene("Paladin, bracers", 'Hpal', 'brac', 0, true, "", false)
    call GS_Scene("Paladin, two bracers", 'Hpal', 'brac', 'brac', true, "", false)
    call GS_Scene("Paladin, bracers, Aegr", 'Hpal', 'brac', 'Aegr', true, "", false)
    call GS_Scene("Footman, AIsr", 'hfoo', 'AIsr', 0, false, "", false)
    call GS_Scene("Knight, Amdf off", 'hkni', 'Amdf', 0, false, "", false)
    call GS_Scene("Knight, Amdf on", 'hkni', 'Amdf', 0, false, "magicdefense", false)
    call GS_Scene("Knight, Amdf on, Aegr", 'hkni', 'Amdf', 'Aegr', false, "magicdefense", false)
    set gs_hit = 1.0
    call GS_Scene("Archer, 1 damage", 'earc', 0, 0, false, "", false)
    set gs_hit = 1.5
    call GS_Scene("Archer, 1.5 damage", 'earc', 0, 0, false, "", false)
    set gs_hit = 100.0
    call SetPlayerTechResearched(Player(0), 'Rehs', 1)
    call SetPlayerTechResearched(Player(1), 'Ruba', 2)
    set gs_foe = CreateUnit(Player(1), 'hfoo', -2250.0, -5000.0, 180.0)
    set gs_ally = CreateUnit(Player(2), 'hfoo', -2250.0, -5200.0, 180.0)
    call SetPlayerAllianceStateBJ(Player(0), Player(2), bj_ALLIANCE_ALLIED)
    call SetPlayerAllianceStateBJ(Player(2), Player(0), bj_ALLIANCE_ALLIED)
    set gs_giant = CreateUnit(Player(0), 'emtg', -2700.0, -3400.0, 0.0)
    set gs_grace = CreateUnit(Player(0), 'emtg', -2700.0, -3000.0, 0.0)
    call UnitAddAbility(gs_grace, 'Aegr')
    call TimerStart(CreateTimer(), 1.0, false, function GS_Giants)
endfunction

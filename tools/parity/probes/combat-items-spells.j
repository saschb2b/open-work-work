// Combat math in 1.29.2: attack-speed items and real spells' damage on Heroes and units.
// Attackers (Player 0, level 1, y -2600) each hit their own paused Player 1 Footman (100000 life): Paladins with
// nothing, Gloves of Haste, two Gloves, Claws of Attack +6, Ancient Janggo of Endurance; Blademasters with nothing
// and with Gloves. Casters (level 1, one skill point, y -3500) cast once at 1.5 s at a paused Player 1 target
// (100000 life), a level-1 Paladin or a Footman: Storm Bolt, Chain Lightning, Frost Nova, Death Coil. 25 s.
// Lines: a <t> <tag>          a swing starts (EVENT_PLAYER_UNIT_ATTACKED)
//        h <t> <tag> <dmg>    a damage event whose source is that attacker or caster
//        c <tag> <ok>         the cast order was taken
// Splice into (4)LostTemple.w3m and run on both engines.
// globals
//     unit array cis_src
//     string array cis_tag
//     integer array cis_ord
//     unit array cis_tgt
//     integer cis_n = 0
//     integer cis_c = 0
//     timer cis_clock = null
//     trigger cis_hit = null
// endglobals

function CIS_Idx takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= cis_n
        if cis_src[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function CIS_OnHit takes nothing returns nothing
    local integer i = CIS_Idx(GetEventDamageSource())
    if i >= 0 then
        call Preload("PROBE h " + R2S(TimerGetElapsed(cis_clock)) + " " + cis_tag[i] + " " + R2S(GetEventDamage()))
    endif
endfunction

function CIS_OnSwing takes nothing returns nothing
    local integer i = CIS_Idx(GetAttacker())
    if i >= 0 then
        call Preload("PROBE a " + R2S(TimerGetElapsed(cis_clock)) + " " + cis_tag[i])
    endif
endfunction

function CIS_Target takes integer id, real x, real y returns unit
    local unit t = CreateUnit(Player(1), id, x, y, 90.0)
    call BlzSetUnitMaxHP(t, 100000)
    call SetUnitState(t, UNIT_STATE_LIFE, 100000.0)
    call PauseUnit(t, true)
    call TriggerRegisterUnitEvent(cis_hit, t, EVENT_UNIT_DAMAGED)
    return t
endfunction

function CIS_Attacker takes integer id, string tag, integer i1, integer i2 returns nothing
    local real x = -4300.0 + 500.0 * cis_n
    local unit a = CreateUnit(Player(0), id, x, -2600.0, 270.0)
    local unit t = CIS_Target('hfoo', x, -2750.0)
    if i1 != 0 then
        call UnitAddItemById(a, i1)
    endif
    if i2 != 0 then
        call UnitAddItemById(a, i2)
    endif
    set cis_src[cis_n] = a
    set cis_tag[cis_n] = tag
    set cis_n = cis_n + 1
    call IssueTargetOrder(a, "attack", t)
    set a = null
    set t = null
endfunction

function CIS_Caster takes integer id, integer skill, integer order, integer tid, string tag returns nothing
    local real x = -4300.0 + 700.0 * cis_c
    local unit a = CreateUnit(Player(0), id, x, -3300.0, 270.0)
    call SelectHeroSkill(a, skill)
    call SetUnitState(a, UNIT_STATE_MANA, GetUnitState(a, UNIT_STATE_MAX_MANA))
    set cis_tgt[cis_n] = CIS_Target(tid, x, -3700.0)
    set cis_src[cis_n] = a
    set cis_tag[cis_n] = tag
    set cis_ord[cis_n] = order
    set cis_n = cis_n + 1
    set cis_c = cis_c + 1
    set a = null
endfunction

function CIS_Cast takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= cis_n
        if cis_ord[i] != 0 then
            if IssueTargetOrderById(cis_src[i], cis_ord[i], cis_tgt[i]) then
                call Preload("PROBE c " + cis_tag[i] + " 1")
            else
                call Preload("PROBE c " + cis_tag[i] + " 0")
            endif
        endif
        set i = i + 1
    endloop
endfunction

function CIS_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("combat-items-spells.txt")
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local trigger t = CreateTrigger()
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
    set cis_clock = CreateTimer()
    call TimerStart(cis_clock, 1000.0, false, null)
    set cis_hit = CreateTrigger()
    call TriggerAddAction(cis_hit, function CIS_OnHit)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function CIS_OnSwing)
    call CIS_Attacker('Hpal', "pal", 0, 0)
    call CIS_Attacker('Hpal', "pal-gloves", 'gcel', 0)
    call CIS_Attacker('Hpal', "pal-gloves2", 'gcel', 'gcel')
    call CIS_Attacker('Hpal', "pal-claws6", 'rat6', 0)
    call CIS_Attacker('Hpal', "pal-janggo", 'ajen', 0)
    call CIS_Attacker('Obla', "bm", 0, 0)
    call CIS_Attacker('Obla', "bm-gloves", 'gcel', 0)
    call CIS_Caster('Hmkg', 'AHtb', 852095, 'Hpal', "bolt-hero")
    call CIS_Caster('Hmkg', 'AHtb', 852095, 'hfoo', "bolt-unit")
    call CIS_Caster('Ofar', 'AOcl', 852119, 'Hpal', "chain-hero")
    call CIS_Caster('Ofar', 'AOcl', 852119, 'hfoo', "chain-unit")
    call CIS_Caster('Ulic', 'AUfn', 852226, 'Hpal', "nova-hero")
    call CIS_Caster('Ulic', 'AUfn', 852226, 'hfoo', "nova-unit")
    call CIS_Caster('Udea', 'AUdc', 852222, 'Hpal', "coil-hero")
    call CIS_Caster('Udea', 'AUdc', 852222, 'hfoo', "coil-unit")
    call TimerStart(CreateTimer(), 1.5, false, function CIS_Cast)
    call TimerStart(CreateTimer(), 25.0, false, function CIS_End)
endfunction

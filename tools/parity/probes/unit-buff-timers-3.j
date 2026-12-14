//===========================================================================
// PROBE: follow-up of unit-buff-timers-2.j: why 1.29.2's Slow, Polymorph, Cripple and Faerie Fire on a Footman of
// player 1 ended early there (each target's death and life are logged now), Cyclone's second buff Bcy2, and what
// Purge, Dispel Magic, Abolish Magic, Devour Magic and Control Magic do to a Water Elemental the script marks
// summoned (UnitAddType) and to one with only a timed life. Each scene has a caster of player 0 (1000 mana, every caster
// upgrade researched) and a target; at 1 s every caster gets its order. Logged, per scene, in ticks of 0.1 s after the
// spell's effect: whether the order was taken, the mana spent and the cooldown left 0.5 s after the effect, every
// change of the target's buff level, armor and unit type, and for some scenes the target's life every 2 s while the
// buff lasts. Specials: the caster dies 3 s after the effect (casterdies), the Druid target turns into a bear 3 s
// after (bear). The map's creeps are removed and the casters' autocasts switched off at 0.8 s.
// `python3 tools/oww.py parity tools/parity/probes/unit-buff-timers-3.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array ub_c
//     unit array ub_t
//     string array ub_name
//     string array ub_ord
//     integer array ub_kind
//     integer array ub_buff
//     integer array ub_abil
//     integer array ub_spec
//     integer array ub_eff
//     integer array ub_lb
//     integer array ub_la
//     integer ub_n = 0
//     integer ub_tick = 0
//     unit ub_sum = null
//     integer array ub_ty
//     boolean array ub_dead
// endglobals
//===========================================================================
function UB_Log takes integer i, string s returns nothing
    local integer rel = -1
    if ub_eff[i] >= 0 then
        set rel = ub_tick - ub_eff[i]
    endif
    call Preload("PROBE " + ub_name[i] + " r=" + I2S(rel) + " " + s)
endfunction

function UB_Target takes integer tk, unit c, real x, real y returns unit
    if tk == 0 then
        return CreateUnit(Player(0), 'hfoo', x, y, 180.0)
    elseif tk == 1 then
        return CreateUnit(Player(1), 'hfoo', x, y, 180.0)
    elseif tk == 2 then
        return CreateUnit(Player(1), 'Hpal', x, y, 180.0)
    elseif tk == 4 then
        return CreateUnit(Player(1), 'hgry', x, y, 180.0)
    elseif tk == 5 then
        return CreateUnit(Player(0), 'edoc', x, y, 180.0)
    elseif tk == 6 then
        set ub_sum = CreateUnit(Player(1), 'hwat', x, y, 180.0)
        call UnitAddType(ub_sum, UNIT_TYPE_SUMMONED)
        return ub_sum
    elseif tk == 7 then
        set ub_sum = CreateUnit(Player(1), 'hwat', x, y, 180.0)
        call UnitApplyTimedLife(ub_sum, 'BTLF', 70.0)
        return ub_sum
    endif
    return c
endfunction

function UB_Add takes string name, integer ct, string ord, integer kind, integer tk, integer buff, integer abil, integer spec returns nothing
    local integer i = ub_n
    local real x = -2750.0 + I2R(ModuloInteger(i, 6)) * 1100.0
    local real y = -2200.0 + I2R(i / 6) * 1100.0
    set ub_c[i] = CreateUnit(Player(0), ct, x, y, 0.0)
    call SetUnitAcquireRange(ub_c[i], 0.0)
    call BlzSetUnitMaxMana(ub_c[i], 1000)
    call SetUnitState(ub_c[i], UNIT_STATE_MANA, 1000.0)
    set ub_t[i] = UB_Target(tk, ub_c[i], x + 200.0, y)
    call SetUnitAcquireRange(ub_t[i], 0.0)
    if spec == 3 then
        call SetWidgetLife(ub_t[i], 100.0)
    endif
    set ub_name[i] = name
    set ub_ord[i] = ord
    set ub_kind[i] = kind
    set ub_buff[i] = buff
    set ub_abil[i] = abil
    set ub_spec[i] = spec
    set ub_eff[i] = -1
    set ub_lb[i] = 0
    set ub_la[i] = R2I(BlzGetUnitArmor(ub_t[i]) * 10.0)
    set ub_ty[i] = GetUnitTypeId(ub_t[i])
    set ub_dead[i] = false
    if IsUnitType(ub_t[i], UNIT_TYPE_SUMMONED) then
        call Preload("PROBE " + name + " summoned=1 life=" + I2S(R2I(GetWidgetLife(ub_t[i]))))
    endif
    set ub_n = ub_n + 1
endfunction

function UB_Find takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= ub_n
        if ub_c[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function UB_Effect takes nothing returns nothing
    local integer i = UB_Find(GetTriggerUnit())
    if i < 0 or ub_eff[i] >= 0 or GetSpellAbilityId() != ub_abil[i] then
        return
    endif
    set ub_eff[i] = ub_tick
    call UB_Log(i, "effect")
endfunction

function UB_Order takes nothing returns nothing
    local integer i = 0
    local boolean ok
    loop
        exitwhen i >= ub_n
        if ub_kind[i] == 1 then
            set ok = IssueImmediateOrder(ub_c[i], ub_ord[i])
        else
            set ok = IssueTargetOrder(ub_c[i], ub_ord[i], ub_t[i])
        endif
        if ok then
            call UB_Log(i, "order ok")
        else
            call UB_Log(i, "order refused")
        endif
        set i = i + 1
    endloop
endfunction

function UB_Tick takes nothing returns nothing
    local integer i = 0
    local integer b
    local integer a
    local integer rel
    set ub_tick = ub_tick + 1
    loop
        exitwhen i >= ub_n
        set b = GetUnitAbilityLevel(ub_t[i], ub_buff[i])
        set a = R2I(BlzGetUnitArmor(ub_t[i]) * 10.0)
        if b != ub_lb[i] then
            call UB_Log(i, "buff=" + I2S(b))
            set ub_lb[i] = b
        endif
        if not ub_dead[i] and GetWidgetLife(ub_t[i]) < 0.405 then
            set ub_dead[i] = true
            call UB_Log(i, "target died")
        endif
        if GetUnitTypeId(ub_t[i]) != ub_ty[i] then
            set ub_ty[i] = GetUnitTypeId(ub_t[i])
            call UB_Log(i, "type=" + GetObjectName(ub_ty[i]) + " owner=" + I2S(GetPlayerId(GetOwningPlayer(ub_t[i]))))
        endif
        if a != ub_la[i] then
            call UB_Log(i, "armor10=" + I2S(a))
            set ub_la[i] = a
        endif
        if ub_eff[i] >= 0 then
            set rel = ub_tick - ub_eff[i]
            if rel == 5 then
                call UB_Log(i, "cd=" + R2SW(BlzGetUnitAbilityCooldownRemaining(ub_c[i], ub_abil[i]), 1, 1) + " mana=" + I2S(R2I(1000.0 - GetUnitState(ub_c[i], UNIT_STATE_MANA) + 0.5)))
            endif
            if ub_spec[i] == 1 and rel == 30 then
                call KillUnit(ub_c[i])
                call UB_Log(i, "caster killed")
            elseif ub_spec[i] == 2 and rel == 30 then
                call IssueImmediateOrder(ub_t[i], "bearform")
                call UB_Log(i, "bearform")
            endif
            if (ub_spec[i] == 5 and rel <= 30 and ModuloInteger(rel, 5) == 0) or (ub_spec[i] >= 3 and ub_spec[i] < 5 and b > 0 and ModuloInteger(rel, 20) == 0) or (ub_spec[i] == 6 and ModuloInteger(rel, 50) == 0) then
                call UB_Log(i, "life=" + I2S(R2I(GetWidgetLife(ub_t[i]) + 0.5)))
            endif
        endif
        set i = i + 1
    endloop
    if ub_tick == 8 then
        set i = 0
        loop
            exitwhen i >= ub_n
            call IssueImmediateOrder(ub_c[i], "slowoff")
            call IssueImmediateOrder(ub_c[i], "curseoff")
            call IssueImmediateOrder(ub_c[i], "bloodlustoff")
            call IssueImmediateOrder(ub_c[i], "innerfireoff")
            call IssueImmediateOrder(ub_c[i], "weboff")
            call IssueImmediateOrder(ub_c[i], "faeriefireoff")
            call IssueImmediateOrder(ub_c[i], "spellstealoff")
            set i = i + 1
        endloop
    elseif ub_tick == 10 then
        call UB_Order()
    elseif ub_tick >= 800 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-buff-timers-3.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function UB_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function UB_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call SetPlayerTechResearched(Player(0), 'Rhpt', 2)
    call SetPlayerTechResearched(Player(0), 'Rhst', 2)
    call SetPlayerTechResearched(Player(0), 'Rost', 2)
    call SetPlayerTechResearched(Player(0), 'Rowd', 2)
    call SetPlayerTechResearched(Player(0), 'Rowt', 2)
    call SetPlayerTechResearched(Player(0), 'Rune', 2)
    call SetPlayerTechResearched(Player(0), 'Ruba', 2)
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call SetPlayerTechResearched(Player(0), 'Redt', 2)
    call SetPlayerTechResearched(Player(0), 'Rhss', 1)
    call SetPlayerTechResearched(Player(0), 'Roen', 1)
    call SetPlayerTechResearched(Player(0), 'Ruwb', 1)
    call SetPlayerTechResearched(Player(0), 'Rhan', 1)
    call SetPlayerTechResearched(Player(0), 'Resi', 1)
    call UB_Add("slow-unit", 'hsor', "slow", 0, 1, 'Bslo', 'Aslo', 6)
    call UB_Add("poly", 'hsor', "polymorph", 0, 1, 'Bply', 'Aply', 6)
    call UB_Add("cripple-unit", 'unec', "cripple", 0, 1, 'Bcri', 'Acri', 6)
    call UB_Add("ffire-unit", 'edot', "faeriefire", 0, 1, 'Bfae', 'Afae', 6)
    call UB_Add("cyclone-unit", 'edot', "cyclone", 0, 1, 'Bcy2', 'Acyc', 0)
    call UB_Add("cyclone-hero", 'edot', "cyclone", 0, 2, 'Bcy2', 'Acyc', 0)
    call UB_Add("purge-summon", 'oshm', "purge", 0, 6, 'Bprg', 'Apg2', 5)
    call UB_Add("purge-timed", 'oshm', "purge", 0, 7, 'Bprg', 'Apg2', 5)
    call UB_Add("dispel-summon", 'hmpr', "dispel", 0, 6, 'Bprg', 'Adis', 5)
    call UB_Add("dispel-timed", 'hmpr', "dispel", 0, 7, 'Bprg', 'Adis', 5)
    call UB_Add("abolish-summon", 'edry', "autodispel", 0, 6, 'Bprg', 'Aadm', 5)
    call UB_Add("abolish-timed", 'edry', "autodispel", 0, 7, 'Bprg', 'Aadm', 5)
    call UB_Add("devour-summon", 'ubsp', "devourmagic", 0, 6, 'Bprg', 'Advm', 5)
    call UB_Add("controlmagic-summon", 'hspt', "controlmagic", 0, 6, 'Bcmg', 'Acmg', 0)
    call UB_Add("controlmagic-timed", 'hspt', "controlmagic", 0, 7, 'Bcmg', 'Acmg', 0)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function UB_Effect)
    call TimerStart(CreateTimer(), 0.1, true, function UB_Tick)
endfunction

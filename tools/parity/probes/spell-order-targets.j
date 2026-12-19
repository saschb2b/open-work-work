// #3065: which units a script may order some spells at, and which order event the answer comes with. One case every
// 0.25 s: a fresh caster of Player 0 at half mana gets the ability (0: it has its own) and one target order, or an
// order without a target when the target is 0. One row per case: the answer, the current order right after it and the
// order events inside the call (i without a target, p at a point, t at a target, with the order's id).
// globals
//     integer array so_caster
//     integer array so_abil
//     integer array so_more
//     string array so_order
//     integer array so_type
//     integer array so_owner
//     string array so_twist
//     integer so_n = 0
//     integer so_at = -1
//     unit so_unit = null
//     unit so_foe = null
//     string so_log = ""
//     group so_old = null
// endglobals

function SO_Add takes integer caster, integer abil, integer more, string order, integer target, integer owner, string twist returns nothing
    set so_caster[so_n] = caster
    set so_abil[so_n] = abil
    set so_more[so_n] = more
    set so_order[so_n] = order
    set so_type[so_n] = target
    set so_owner[so_n] = owner
    set so_twist[so_n] = twist
    set so_n = so_n + 1
endfunction

function SO_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    if GetTriggerUnit() != so_unit then
        return
    endif
    if e == EVENT_PLAYER_UNIT_ISSUED_ORDER then
        set so_log = so_log + " i" + I2S(GetIssuedOrderId())
    elseif e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set so_log = so_log + " p" + I2S(GetIssuedOrderId())
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set so_log = so_log + " t" + I2S(GetIssuedOrderId())
    elseif e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set so_log = so_log + " channel"
    elseif e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        set so_log = so_log + " effect"
    endif
endfunction

function SO_Remove takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) != 'htow' then
        call RemoveUnit(GetEnumUnit())
    endif
endfunction

function SO_Name takes integer id returns string
    if id == 0 then
        return "none"
    endif
    return UnitId2String(id)
endfunction

function SO_Next takes nothing returns nothing
    local integer p = 0
    local boolean b
    local string row
    loop
        exitwhen p > 1
        call GroupEnumUnitsOfPlayer(so_old, Player(p), null)
        call ForGroup(so_old, function SO_Remove)
        set p = p + 1
    endloop
    if so_foe != null then
        call RemoveUnit(so_foe)
        set so_foe = null
    endif
    set so_at = so_at + 1
    if so_at >= so_n then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("spell-order-targets.txt")
        return
    endif
    set so_unit = CreateUnit(Player(0), so_caster[so_at], -1000.0, 0.0, 0.0)
    if IsUnitType(so_unit, UNIT_TYPE_HERO) then
        call SetHeroLevel(so_unit, 10, false)
    endif
    if so_abil[so_at] != 0 then
        call UnitAddAbility(so_unit, so_abil[so_at])
    endif
    if so_more[so_at] != 0 then
        call UnitAddAbility(so_unit, so_more[so_at])
    endif
    call SetUnitState(so_unit, UNIT_STATE_MANA, RMaxBJ(150.0, GetUnitState(so_unit, UNIT_STATE_MAX_MANA) * 0.5))
    if so_type[so_at] == so_caster[so_at] and so_twist[so_at] == "self" then
        set so_foe = null
        call SetUnitState(so_unit, UNIT_STATE_LIFE, GetUnitState(so_unit, UNIT_STATE_LIFE) * 0.5)
    elseif so_type[so_at] != 0 then
        if so_owner[so_at] == 2 then
            set so_foe = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), so_type[so_at], -800.0, 0.0, 180.0)
        else
            set so_foe = CreateUnit(Player(so_owner[so_at]), so_type[so_at], -800.0, 0.0, 180.0)
        endif
        call SetUnitState(so_foe, UNIT_STATE_LIFE, GetUnitState(so_foe, UNIT_STATE_LIFE) * 0.5)
        if so_twist[so_at] == "dead" then
            call KillUnit(so_foe)
        endif
    endif
    set so_log = ""
    if so_type[so_at] == 0 then
        set b = IssueImmediateOrder(so_unit, so_order[so_at])
    elseif so_foe == null then
        set b = IssueTargetOrder(so_unit, so_order[so_at], so_unit)
    else
        set b = IssueTargetOrder(so_unit, so_order[so_at], so_foe)
    endif
    set row = "PROBE " + I2S(so_at) + " " + SO_Name(so_caster[so_at]) + " " + so_order[so_at] + " " + SO_Name(so_type[so_at]) + " p" + I2S(so_owner[so_at]) + so_twist[so_at]
    if b then
        set row = row + " T"
    else
        set row = row + " F"
    endif
    call Preload(row + " cur=" + I2S(GetUnitCurrentOrder(so_unit)) + so_log)
endfunction

function SO_List takes nothing returns nothing
    call SO_Add('Hpal', 'ANdc', 0, "darkconversion", 'hfoo', 1, "")
    call SO_Add('Hpal', 'ANdc', 0, "darkconversion", 'hpea', 1, "")
    call SO_Add('Hpal', 'ANdc', 0, "darkconversion", 'nvil', 1, "")
    call SO_Add('Hpal', 'ANdc', 0, "darkconversion", 'nvil', 0, "")
    call SO_Add('Hpal', 'ANdc', 0, "darkconversion", 'nvil', 2, "")
    call SO_Add('Hpal', 'ANdc', 0, "darkconversion", 'nvk2', 2, "")
    call SO_Add('Hpal', 'ANdc', 0, "darkconversion", 'nzom', 1, "")
    call SO_Add('Hpal', 'ANdc', 0, "darkconversion", 'nshe', 2, "")
    call SO_Add('Ulic', 'AUdr', 0, "darkritual", 0, 0, "")
    call SO_Add('Ulic', 'AUdr', 0, "darkritual", 'uske', 0, "")
    call SO_Add('Ulic', 'AUdr', 0, "darkritual", 'ugho', 0, "")
    call SO_Add('Ulic', 'AUdr', 0, "darkritual", 'hfoo', 0, "")
    call SO_Add('Ulic', 'AUdr', 0, "darkritual", 'umtw', 0, "")
    call SO_Add('Ulic', 'AUdr', 0, "darkritual", 'hpea', 0, "")
    call SO_Add('Ulic', 'AUdr', 0, "darkritual", 'ugho', 1, "")
    call SO_Add('Ulic', 'AUdr', 0, "darkritual", 'ugho', 2, "")
    call SO_Add('Hpal', 'AUdr', 0, "darkritual", 'ugho', 0, "")
    call SO_Add('okod', 0, 0, "devour", 'hfoo', 1, "")
    call SO_Add('okod', 0, 0, "devour", 'hfoo', 0, "")
    call SO_Add('okod', 0, 0, "devour", 'hkni', 1, "")
    call SO_Add('okod', 0, 0, "devour", 'uabo', 1, "")
    call SO_Add('okod', 0, 0, "devour", 'nogl', 1, "")
    call SO_Add('okod', 0, 0, "devour", 'nogm', 1, "")
    call SO_Add('okod', 0, 0, "devour", 'nogr', 1, "")
    call SO_Add('okod', 0, 0, "devour", 'Hpal', 1, "")
    call SO_Add('Hpal', 'Adev', 0, "devour", 'hfoo', 1, "")
    call SO_Add('Hpal', 'Adev', 'Advc', "devour", 'hfoo', 1, "")
    call SO_Add('Hpal', 'Advc', 'Adev', "devour", 'hfoo', 1, "")
    call SO_Add('Hpal', 'ACdv', 'Advc', "devour", 'hfoo', 1, "")
    call SO_Add('nqb2', 'Afzy', 0, "frenzy", 'nqb2', 0, "self")
    call SO_Add('nqb2', 'Afzy', 0, "frenzy", 0, 0, "")
    call SO_Add('nqb2', 'Afzy', 0, "frenzy", 'hfoo', 0, "")
    call SO_Add('uobs', 'Arpb', 0, "replenish", 0, 0, "")
    call SO_Add('uobs', 'Arpb', 0, "replenish", 'hfoo', 0, "")
    call SO_Add('uobs', 'Arpb', 0, "replenish", 'ugho', 0, "")
    call SO_Add('uobs', 'Arpb', 0, "replenish", 'uobs', 0, "self")
    call SO_Add('uobs', 0, 0, "replenishlife", 'ugho', 0, "")
    call SO_Add('emow', 0, 0, "replenish", 'hfoo', 0, "")
    call SO_Add('emow', 0, 0, "replenish", 'emow', 0, "self")
    call SO_Add('uaco', 0, 0, "sacrifice", 'usap', 0, "")
    call SO_Add('uaco', 0, 0, "sacrifice", 'hhou', 0, "")
    call SO_Add('uaco', 0, 0, "sacrifice", 0, 0, "")
    call SO_Add('usap', 0, 0, "sacrifice", 'uaco', 0, "")
    call SO_Add('espv', 0, 0, "Vengeance", 0, 0, "")
    call SO_Add('espv', 0, 0, "Vengeance", 'hfoo', 1, "dead")
    call SO_Add('espv', 0, 0, "Vengeance", 'hfoo', 0, "")
    call SO_Add('Hpal', 'ACbf', 0, "breathoffrost", 0, 0, "")
    call SO_Add('Hpal', 'ACbf', 0, "breathoffrost", 'hfoo', 1, "")
    call SO_Add('Hpal', 'ACbf', 0, "breathoffire", 'hfoo', 1, "")
    call SO_Add('Hpal', 'ACbf', 0, "frostnova", 'hfoo', 1, "")
    call SO_Add('Hpal', 'ANdo', 0, "doom", 'hfoo', 0, "")
    call SO_Add('Hpal', 'ANdo', 0, "doom", 'hfoo', 2, "")
    call SO_Add('Hpal', 'AEpa', 0, "poisonarrowstarg", 'hfoo', 0, "")
    call SO_Add('Hpal', 'AEpa', 0, "poisonarrowstarg", 'hfoo', 1, "")
    call SO_Add('Hpal', 'AEpa', 0, "poisonarrowstarg", 'Hpal', 0, "self")
    call SO_Add('Hpal', 'AHfa', 0, "flamingarrowstarg", 'hfoo', 1, "")
    call SO_Add('Hpal', 'AHmt', 0, "massteleport", 'hfoo', 0, "")
    call SO_Add('Hpal', 'AHmt', 0, "massteleport", 'hhou', 0, "")
    call SO_Add('Hpal', 'AHmt', 0, "massteleport", 'hfoo', 1, "")
    call SO_Add('Hpal', 'AHmt', 0, "massteleport", 'hhou', 1, "")
    call SO_Add('Hpal', 'AHmt', 0, "massteleport", 'hfoo', 2, "")
    call SO_Add('Hpal', 'AHmt', 0, "massteleport", 'hgry', 0, "")
    call SO_Add('Hpal', 'AHmt', 0, "massteleport", 'Hpal', 0, "self")
    call SO_Add('Hpal', 'Asdg', 0, "selfdestruct", 'hfoo', 0, "")
    call SO_Add('Hpal', 'Asdg', 0, "selfdestruct", 'hfoo', 1, "")
    call SO_Add('Hpal', 'Asdg', 0, "selfdestruct", 'Hpal', 0, "self")
    call SO_Add('Hpal', 'ACls', 0, "lightningshield", 'Hpal', 0, "self")
    call SO_Add('Hpal', 'ANbl', 0, "blink", 'hfoo', 0, "")
    call SO_Add('Hpal', 'ANbl', 0, "blink", 'Nbst', 0, "")
    call SO_Add('Hpal', 'ANbl', 0, "blink", 'hfoo', 1, "")
    call SO_Add('Hpal', 'AHhb', 0, "holybolt", 'hfoo', 0, "")
    call SO_Add('Hpal', 'AHhb', 0, "holybolt", 0, 0, "")
    call SO_Add('Hpal', 'AHbz', 0, "blizzard", 0, 0, "")
endfunction

function SO_More takes nothing returns nothing
    call SO_Add('hpea', 0, 0, "repair", 0, 0, "")
    call SO_Add('hpea', 0, 0, "harvest", 0, 0, "")
    call SO_Add('opeo', 0, 0, "repair", 0, 0, "")
    call SO_Add('opeo', 0, 0, "harvest", 0, 0, "")
    call SO_Add('uaco', 0, 0, "restoration", 0, 0, "")
    call SO_Add('uaco', 0, 0, "harvest", 0, 0, "")
    call SO_Add('uaco', 0, 0, "unsummon", 0, 0, "")
    call SO_Add('ugho', 0, 0, "harvest", 0, 0, "")
    call SO_Add('ewsp', 0, 0, "harvest", 0, 0, "")
    call SO_Add('ewsp', 0, 0, "renew", 0, 0, "")
    call SO_Add('nzep', 0, 0, "load", 0, 0, "")
    call SO_Add('etol', 0, 0, "entangle", 0, 0, "")
    call SO_Add('hfoo', 0, 0, "attack", 0, 0, "")
    call SO_Add('hfoo', 0, 0, "move", 0, 0, "")
    call SO_Add('hfoo', 0, 0, "patrol", 0, 0, "")
    call SO_Add('hfoo', 0, 0, "smart", 0, 0, "")
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
    set so_old = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function SO_Event)
    call ExecuteFunc("SO_List")
    call ExecuteFunc("SO_More")
    call TimerStart(CreateTimer(), 0.25, true, function SO_Next)
endfunction

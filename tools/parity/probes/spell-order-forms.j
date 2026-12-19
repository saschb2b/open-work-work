// #3065: how 1.29.2 takes an order whose target does not fit it. One case every 0.3 s on a fresh unit of Player 0:
//   A spell that takes a unit or a point, ordered at each kind of widget (an own Footman stands 900 away for Mass
//   Teleport): is it a target order (t) or a point order (p)?
//   A command or spell ordered without a target while the unit walks: the answer, the event, and 0.2 s later whether
//   the unit still walks (far = it left the place of the order).
//   The unit a spell picks by what it is: Dark Ritual's undead, Devour's level.
// globals
//     integer array sf_caster
//     integer array sf_abil
//     string array sf_order
//     string array sf_kind
//     integer array sf_type
//     integer sf_n = 0
//     integer sf_at = -1
//     unit sf_unit = null
//     unit sf_foe = null
//     unit sf_mate = null
//     item sf_item = null
//     destructable sf_tree = null
//     string sf_log = ""
//     string sf_row = ""
//     real sf_x = 0.0
//     group sf_old = null
// endglobals

function SF_Add takes integer caster, integer abil, string order, string kind, integer target returns nothing
    set sf_caster[sf_n] = caster
    set sf_abil[sf_n] = abil
    set sf_order[sf_n] = order
    set sf_kind[sf_n] = kind
    set sf_type[sf_n] = target
    set sf_n = sf_n + 1
endfunction

function SF_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    if GetTriggerUnit() != sf_unit then
        return
    endif
    if e == EVENT_PLAYER_UNIT_ISSUED_ORDER then
        set sf_log = sf_log + " i" + I2S(GetIssuedOrderId())
    elseif e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set sf_log = sf_log + " p" + I2S(GetIssuedOrderId())
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set sf_log = sf_log + " t" + I2S(GetIssuedOrderId())
    elseif e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set sf_log = sf_log + " channel"
    elseif e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        set sf_log = sf_log + " effect"
    endif
endfunction

function SF_Remove takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) != 'htow' then
        call RemoveUnit(GetEnumUnit())
    endif
endfunction

function SF_After takes nothing returns nothing
    if sf_kind[sf_at] == "walking" then
        if RAbsBJ(GetUnitX(sf_unit) - sf_x) > 15.0 then
            set sf_row = sf_row + " walks"
        else
            set sf_row = sf_row + " stands"
        endif
    endif
    call Preload(sf_row)
endfunction

function SF_Next takes nothing returns nothing
    local integer p = 0
    local boolean b
    local string k
    loop
        exitwhen p > 1
        call GroupEnumUnitsOfPlayer(sf_old, Player(p), null)
        call ForGroup(sf_old, function SF_Remove)
        set p = p + 1
    endloop
    if sf_item != null then
        call RemoveItem(sf_item)
        set sf_item = null
    endif
    if sf_tree != null then
        call RemoveDestructable(sf_tree)
        set sf_tree = null
    endif
    set sf_foe = null
    set sf_at = sf_at + 1
    if sf_at >= sf_n then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("spell-order-forms.txt")
        return
    endif
    set k = sf_kind[sf_at]
    set sf_mate = CreateUnit(Player(0), 'hfoo', -1900.0, 0.0, 0.0)
    set sf_unit = CreateUnit(Player(0), sf_caster[sf_at], -1000.0, 0.0, 0.0)
    if IsUnitType(sf_unit, UNIT_TYPE_HERO) then
        call SetHeroLevel(sf_unit, 10, false)
    endif
    if sf_abil[sf_at] != 0 then
        call UnitAddAbility(sf_unit, sf_abil[sf_at])
    endif
    call SetUnitState(sf_unit, UNIT_STATE_MANA, RMaxBJ(150.0, GetUnitState(sf_unit, UNIT_STATE_MAX_MANA) * 0.5))
    if k == "item" then
        set sf_item = CreateItem('ratf', -800.0, 0.0)
    elseif k == "tree" then
        set sf_tree = CreateDestructable('LTlt', -800.0, 0.0, 270.0, 1.0, 0)
    elseif k != "walking" and k != "self" then
        if k == "own" then
            set sf_foe = CreateUnit(Player(0), sf_type[sf_at], -800.0, 0.0, 180.0)
        else
            set sf_foe = CreateUnit(Player(1), sf_type[sf_at], -800.0, 0.0, 180.0)
        endif
        call SetUnitState(sf_foe, UNIT_STATE_LIFE, GetUnitState(sf_foe, UNIT_STATE_LIFE) * 0.5)
        if k == "invu" then
            call SetUnitInvulnerable(sf_foe, true)
        elseif k == "dead" then
            call KillUnit(sf_foe)
        endif
    endif
    if k == "walking" then
        call IssuePointOrder(sf_unit, "move", 0.0, 0.0)
    endif
    set sf_log = ""
    set sf_x = GetUnitX(sf_unit)
    if k == "item" then
        set b = IssueTargetOrder(sf_unit, sf_order[sf_at], sf_item)
    elseif k == "tree" then
        set b = IssueTargetOrder(sf_unit, sf_order[sf_at], sf_tree)
    elseif k == "self" then
        set b = IssueTargetOrder(sf_unit, sf_order[sf_at], sf_unit)
    elseif k == "walking" then
        set b = IssueImmediateOrder(sf_unit, sf_order[sf_at])
    else
        set b = IssueTargetOrder(sf_unit, sf_order[sf_at], sf_foe)
    endif
    set sf_row = "PROBE " + I2S(sf_at) + " " + UnitId2String(sf_caster[sf_at]) + " " + sf_order[sf_at] + " " + k
    if sf_foe != null then
        set sf_row = sf_row + " " + UnitId2String(sf_type[sf_at])
    endif
    if b then
        set sf_row = sf_row + " T"
    else
        set sf_row = sf_row + " F"
    endif
    set sf_row = sf_row + " cur=" + I2S(GetUnitCurrentOrder(sf_unit)) + sf_log
    call TimerStart(CreateTimer(), 0.2, false, function SF_After)
endfunction

function SF_Widgets takes integer abil, string order returns nothing
    call SF_Add('Hpal', abil, order, "own", 'hfoo')
    call SF_Add('Hpal', abil, order, "enemy", 'hfoo')
    call SF_Add('Hpal', abil, order, "invu", 'hfoo')
    call SF_Add('Hpal', abil, order, "enemy", 'hbew')
    call SF_Add('Hpal', abil, order, "enemy", 'hhou')
    call SF_Add('Hpal', abil, order, "enemy", 'hgry')
    call SF_Add('Hpal', abil, order, "dead", 'hfoo')
    call SF_Add('Hpal', abil, order, "self", 0)
    call SF_Add('Hpal', abil, order, "item", 0)
    call SF_Add('Hpal', abil, order, "tree", 0)
endfunction

function SF_List takes nothing returns nothing
    call SF_Widgets('AOsh', "shockwave")
    call SF_Widgets('AHmt', "massteleport")
    call SF_Widgets('AUcs', "carrionswarm")
    call SF_Widgets('Asdg', "selfdestruct")
endfunction

function SF_Walk takes integer caster, integer abil, string order returns nothing
    call SF_Add(caster, abil, order, "walking", 0)
endfunction

function SF_List2 takes nothing returns nothing
    call SF_Walk('hfoo', 0, "attack")
    call SF_Walk('hfoo', 0, "move")
    call SF_Walk('hfoo', 0, "patrol")
    call SF_Walk('hfoo', 0, "smart")
    call SF_Walk('hfoo', 0, "harvest")
    call SF_Walk('hfoo', 0, "holybolt")
    call SF_Walk('hfoo', 0, "attackground")
    call SF_Walk('hfoo', 0, "setrally")
    call SF_Walk('hmtm', 0, "attackground")
    call SF_Walk('hmtm', 0, "attack")
    call SF_Walk('hpea', 0, "repair")
    call SF_Walk('hpea', 0, "harvest")
    call SF_Walk('hpea', 0, "attack")
    call SF_Walk('ugho', 0, "harvest")
    call SF_Walk('ewsp', 0, "renew")
    call SF_Walk('nzep', 0, "load")
    call SF_Walk('nzep', 0, "attack")
    call SF_Walk('Hpal', 0, "attack")
    call SF_Walk('Hpal', 0, "dropitem")
    call SF_Walk('Hpal', 'AHhb', "holybolt")
    call SF_Walk('Hpal', 'AHbz', "blizzard")
    call SF_Walk('Hpal', 'AOsh', "shockwave")
    call SF_Add('Hpal', 'AUdr', "darkritual", "own", 'uabo')
    call SF_Add('Hpal', 'AUdr', "darkritual", "own", 'ubsp')
    call SF_Add('Hpal', 'AUdr', "darkritual", "own", 'uobs')
    call SF_Add('Hpal', 'AUdr', "darkritual", "own", 'uban')
    call SF_Add('Hpal', 'AUdr', "darkritual", "own", 'uaco')
    call SF_Add('Hpal', 'AUdr', "darkritual", "own", 'ucry')
    call SF_Add('Hpal', 'AUdr', "darkritual", "own", 'ucs1')
    call SF_Add('Hpal', 'AUdr', "darkritual", "own", 'nzom')
    call SF_Add('Hpal', 'AUdr', "darkritual", "own", 'nsko')
    call SF_Add('Hpal', 'AUdr', "darkritual", "own", 'Ulic')
    call SF_Add('okod', 0, "devour", "enemy", 'ocat')
    call SF_Add('okod', 0, "devour", "enemy", 'edoc')
    call SF_Add('okod', 0, "devour", "enemy", 'emtg')
    call SF_Add('okod', 0, "devour", "enemy", 'nfsp')
    call SF_Add('okod', 0, "devour", "enemy", 'ncen')
    call SF_Add('okod', 0, "devour", "enemy", 'nctc')
    call SF_Add('okod', 0, "devour", "enemy", 'nsqt')
    call SF_Add('okod', 0, "devour", "enemy", 'nsqe')
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set sf_old = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function SF_Event)
    call ExecuteFunc("SF_List")
    call ExecuteFunc("SF_List2")
    call TimerStart(CreateTimer(), 0.3, true, function SF_Next)
endfunction

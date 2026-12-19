// PROBE (sweep of #3072): which player-unit events ask the filter of TriggerRegisterPlayerUnitEvent in 1.29.2. Every
// event of Player 0 (and a sale of Neutral Passive's shops) has two registrations, in this order:
//   ev       without a filter: the event's number, GetTriggerUnit and GetFilterUnit
//   despite  with a filter that refuses everything: logged when its trigger ran all the same
// "asked" is that filter, with GetFilterUnit. So an event that asks gives "ev" and "asked", one that does not gives "ev"
// and "despite". A third registration, "off", belongs to a disabled trigger; "asked off" is its filter.
// The same for each unit of Player 0 and every unit event: "uev" is TriggerRegisterUnitEvent, "uasked" the refusing filter
// of TriggerRegisterFilterUnitEvent and "udespite" its trigger. One filter for all of them cannot name its event: it is
// the one whose "uev" came before it.
// "region" is the filter of a region that covers all of it, with GetFilterUnit, GetTriggerUnit and GetEnteringUnit.
// Every step has its own kinds of unit, so the names tell which step a line belongs to.
// Run: tools/oww.py parity event-filter-kinds --ensure --timeout 240
//
// globals
//     integer efk_step = 0
//     timer efk_wait = null
//     unit efk_a = null
//     unit efk_b = null
//     unit efk_hall = null
//     unit efk_hero = null
//     unit efk_shop = null
//     unit efk_altar = null
//     unit efk_site = null
//     item efk_item = null
//     real efk_x = 0.0
//     real efk_y = 0.0
// endglobals

function Efk_Name takes unit u returns string
    if u == null then
        return "none"
    endif
    return UnitId2String(GetUnitTypeId(u))
endfunction

function Efk_Asked takes nothing returns boolean
    call Preload("PROBE asked " + Efk_Name(GetFilterUnit()) + " trig=" + Efk_Name(GetTriggerUnit()))
    return false
endfunction

function Efk_AskedOff takes nothing returns boolean
    call Preload("PROBE asked off " + Efk_Name(GetFilterUnit()))
    return true
endfunction

function Efk_Ev takes nothing returns nothing
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_CONSTRUCT_START then
        set efk_site = GetTriggerUnit()
    endif
    call Preload("PROBE ev " + I2S(GetHandleId(GetTriggerEventId())) + " " + Efk_Name(GetTriggerUnit()))
endfunction

function Efk_Despite takes nothing returns nothing
    call Preload("PROBE despite " + I2S(GetHandleId(GetTriggerEventId())) + " " + Efk_Name(GetTriggerUnit()))
endfunction

function Efk_On takes integer p, integer e returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(p), ConvertPlayerUnitEvent(e), null)
    call TriggerAddAction(t, function Efk_Ev)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(p), ConvertPlayerUnitEvent(e), Filter(function Efk_Asked))
    call TriggerAddAction(t, function Efk_Despite)
    if e == 24 or e == 38 then
        set t = CreateTrigger()
        call TriggerRegisterPlayerUnitEvent(t, Player(0), ConvertPlayerUnitEvent(e), Filter(function Efk_AskedOff))
        call TriggerAddAction(t, function Efk_Despite)
        call DisableTrigger(t)
    endif
    set t = null
endfunction

function Efk_UAsked takes nothing returns boolean
    call Preload("PROBE uasked " + Efk_Name(GetFilterUnit()) + " trig=" + Efk_Name(GetTriggerUnit()))
    return false
endfunction

function Efk_UEv takes nothing returns nothing
    call Preload("PROBE uev " + I2S(GetHandleId(GetTriggerEventId())) + " " + Efk_Name(GetTriggerUnit()))
endfunction

function Efk_UDespite takes nothing returns nothing
    call Preload("PROBE udespite " + I2S(GetHandleId(GetTriggerEventId())) + " " + Efk_Name(GetTriggerUnit()))
endfunction

function Efk_Region takes nothing returns boolean
    call Preload("PROBE region " + Efk_Name(GetFilterUnit()) + " trig=" + Efk_Name(GetTriggerUnit()) + " entering=" + Efk_Name(GetEnteringUnit()))
    return false
endfunction

function Efk_OnUnit takes unit u, integer e returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, u, ConvertUnitEvent(e))
    call TriggerAddAction(t, function Efk_UEv)
    set t = CreateTrigger()
    call TriggerRegisterFilterUnitEvent(t, u, ConvertUnitEvent(e), Filter(function Efk_UAsked))
    call TriggerAddAction(t, function Efk_UDespite)
    set t = null
endfunction

function Efk_Make takes integer p, integer id, real x, real y returns unit
    local unit u = CreateUnit(Player(p), id, efk_x + x, efk_y + y, 270.0)
    local integer i = 52
    if p == 0 then
        loop
            exitwhen i > 88
            if i != 59 then
                call Efk_OnUnit(u, i)
            endif
            set i = i + 1
        endloop
        set i = 289
        loop
            exitwhen i > 297
            call Efk_OnUnit(u, i)
            set i = i + 1
        endloop
    endif
    return u
endfunction

function Efk_Says takes string s, boolean ok returns nothing
    if ok then
        call Preload("PROBE step " + s + " yes")
    else
        call Preload("PROBE step " + s + " no")
    endif
endfunction

// One step; returns the seconds until the next, 0 at the end.
function Efk_Do takes integer n returns real
    if n == 0 then
        set efk_a = Efk_Make(0, 'hfoo', 0.0, -600.0)
        call Efk_Says("attacked", UnitDamageTarget(efk_a, efk_a, 1.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS))
        set efk_b = Efk_Make(PLAYER_NEUTRAL_AGGRESSIVE, 'ogru', 100.0, -600.0)
        call IssueTargetOrder(efk_b, "attack", efk_a)
        return 3.0
    elseif n == 1 then
        call RemoveUnit(efk_b)
        call Preload("PROBE step select")
        call SelectUnit(efk_a, true)
        return 1.0
    elseif n == 2 then
        call SelectUnit(efk_a, false)
        return 1.0
    elseif n == 3 then
        call Efk_Says("orders", IssuePointOrder(efk_a, "move", efk_x + 100.0, efk_y - 600.0))
        call IssueTargetOrder(efk_a, "attack", efk_a)
        return 0.5
    elseif n == 4 then
        call Preload("PROBE step owner")
        call SetUnitOwner(efk_a, Player(1), true)
        call SetUnitOwner(efk_a, Player(0), true)
        return 0.5
    elseif n == 5 then
        call Preload("PROBE step kill")
        call KillUnit(efk_a)
        return 6.0
    elseif n == 6 then
        set efk_a = Efk_Make(0, 'hpea', 0.0, -600.0)
        call Efk_Says("build", IssueBuildOrderById(efk_a, 'hhou', efk_x + 256.0, efk_y - 640.0))
        return 4.0
    elseif n == 7 then
        call Efk_Says("cancel build", efk_site != null)
        call IssueImmediateOrderById(efk_site, 851976)
        call IssueBuildOrderById(efk_a, 'hwtw', efk_x + 256.0, efk_y - 640.0)
        return 4.0
    elseif n == 8 then
        set efk_hall = Efk_Make(0, 'htow', 0.0, 600.0)
        call Efk_Says("train", IssueImmediateOrder(efk_hall, "hpea"))
        call IssueImmediateOrderById(efk_hall, 'hpea')
        return 1.0
    elseif n == 9 then
        call Efk_Says("cancel train", IssueImmediateOrderById(efk_hall, 851976))
        call IssueImmediateOrderById(efk_hall, 'hpea')
        return 18.0
    elseif n == 10 then
        call Efk_Says("upgrade", IssueImmediateOrderById(efk_hall, 'hkee'))
        return 1.0
    elseif n == 11 then
        call Efk_Says("cancel upgrade", IssueImmediateOrderById(efk_hall, 851976))
        call IssueImmediateOrderById(efk_hall, 'hkee')
        call UnitSetUpgradeProgress(efk_hall, 99)
        return 3.0
    elseif n == 12 then
        set efk_b = Efk_Make(0, 'hbla', 700.0, 600.0)
        call Efk_Says("research", IssueImmediateOrderById(efk_b, 'Rhme'))
        return 1.0
    elseif n == 13 then
        call Efk_Says("cancel research", IssueImmediateOrderById(efk_b, 851976))
        call IssueImmediateOrderById(efk_b, 'Rhme')
        return 1.0
    elseif n == 14 then
        call Preload("PROBE step hero")
        set efk_hero = Efk_Make(0, 'Hpal', 0.0, -300.0)
        call SetHeroLevel(efk_hero, 2, false)
        return 0.5
    elseif n == 15 then
        call Preload("PROBE step skill")
        call SelectHeroSkill(efk_hero, 'AHds')
        call Efk_Says("cast", IssueImmediateOrder(efk_hero, "divineshield"))
        return 2.0
    elseif n == 16 then
        call Preload("PROBE step items")
        set efk_item = UnitAddItemById(efk_hero, 'pnvu')
        call SetItemPawnable(efk_item, true)
        set efk_item = UnitAddItemById(efk_hero, 'pnvl')
        call UnitRemoveItem(efk_hero, efk_item)
        return 0.5
    elseif n == 17 then
        set efk_shop = Efk_Make(PLAYER_NEUTRAL_PASSIVE, 'ngme', 300.0, -300.0)
        call AddItemToStock(efk_shop, 'rst1', 1, 1)
        set efk_item = UnitItemInSlot(efk_hero, 0)
        call Efk_Says("pawn", UnitDropItemTarget(efk_hero, efk_item, efk_shop))
        return 2.0
    elseif n == 18 then
        call Preload("PROBE step use")
        set efk_item = UnitAddItemById(efk_hero, 'pnvu')
        call UnitUseItem(efk_hero, efk_item)
        return 1.0
    elseif n == 19 then
        set efk_b = Efk_Make(PLAYER_NEUTRAL_PASSIVE, 'nmer', -300.0, -300.0)
        call AddUnitToStock(efk_b, 'nfsp', 1, 1)
        call Efk_OnUnit(efk_b, 289)
        call Efk_OnUnit(efk_shop, 291)
        return 1.0
    elseif n == 20 then
        call Efk_Says("sells item", IssueNeutralImmediateOrderById(Player(0), efk_shop, 'rst1'))
        call Efk_Says("sells unit", IssueNeutralImmediateOrderById(Player(0), efk_b, 'nfsp'))
        return 1.0
    elseif n == 21 then
        set efk_altar = Efk_Make(0, 'halt', -700.0, 600.0)
        call Preload("PROBE step kill hero")
        call KillUnit(efk_hero)
        return 6.0
    elseif n == 22 then
        call Efk_Says("revive", IssueTargetOrder(efk_altar, "revive", efk_hero))
        return 1.0
    elseif n == 23 then
        call Efk_Says("cancel revive", IssueImmediateOrderById(efk_altar, 851976))
        call IssueTargetOrder(efk_altar, "revive", efk_hero)
        return 1.0
    elseif n == 24 then
        set efk_a = Efk_Make(0, 'nzep', 0.0, -600.0)
        set efk_b = Efk_Make(0, 'hkni', 100.0, -600.0)
        call Efk_Says("load", IssueTargetOrder(efk_a, "load", efk_b))
        return 80.0 // the research and the Hero's revival end too
    endif
    return 0.0
endfunction

function Efk_Next takes nothing returns nothing
    local real wait = Efk_Do(efk_step)
    set efk_step = efk_step + 1
    if wait > 0.0 then
        call TimerStart(efk_wait, wait, false, function Efk_Next)
        return
    endif
    call Preload("PROBE done S end")
    call PreloadGenEnd("eventfilterkinds.txt")
endfunction

function Efk_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 18
    local region r = CreateRegion()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Efk_RemoveOne)
    call DestroyGroup(g)
    set efk_wait = CreateTimer()
    set efk_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set efk_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call RegionAddRect(r, Rect(efk_x - 1000.0, efk_y - 1000.0, efk_x + 1000.0, efk_y + 1000.0))
    call TriggerRegisterEnterRegion(CreateTrigger(), r, Filter(function Efk_Region))
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 20000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 20000)
    loop
        exitwhen i > 51
        call Efk_On(0, i)
        set i = i + 1
    endloop
    set i = 272
    loop
        exitwhen i > 280
        call Efk_On(0, i)
        set i = i + 1
    endloop
    call Efk_On(PLAYER_NEUTRAL_PASSIVE, 272)
    call Efk_On(PLAYER_NEUTRAL_PASSIVE, 274)
    call TimerStart(efk_wait, 0.5, false, function Efk_Next)
    set g = null
    set r = null
endfunction

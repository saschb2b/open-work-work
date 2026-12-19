// #3065: a script's order of a point spell on a widget. One round every 5 s: a level 10 Paladin of Player 0 gets one
// point ability by UnitAddAbility and IssueTargetOrder names one widget for it, east of it. Every issued order and spell
// event of the Paladin gives one row: the event, its id, the target the event names, the point it names from where the
// target stood at the order, and the current order inside it. 4.7 s later one row tells how far the Paladin went, its
// current order, the target's way and life, and where a ward stands.
//   walk: the target walks north from the order on. late: it walks off 1.5 s later. kill, gone, hide: 1 s after the
//   order the target dies, is removed or hidden. fog: the target stands unseen. mana, cool: no mana, on cooldown.
// globals
//     integer array pu_abil
//     string array pu_order
//     string array pu_kind
//     string array pu_twist
//     real array pu_gap
//     integer pu_n = 0
//     integer pu_at = -1
//     unit pu_hero = null
//     unit pu_foe = null
//     unit pu_ward = null
//     item pu_item = null
//     destructable pu_tree = null
//     unit pu_left = null
//     unit pu_dest = null
//     real pu_x = 0.0
//     real pu_y = 0.0
//     group pu_old = null
// endglobals

function PU_Add takes integer abil, string order, string kind, string twist, real gap returns nothing
    set pu_abil[pu_n] = abil
    set pu_order[pu_n] = order
    set pu_kind[pu_n] = kind
    set pu_twist[pu_n] = twist
    set pu_gap[pu_n] = gap
    set pu_n = pu_n + 1
endfunction

function PU_Far takes real r returns string
    return I2S(R2I(r / 50.0 + 1000.5) * 50 - 50000)
endfunction

function PU_Who takes widget w returns string
    if w == null then
        return "-"
    elseif w == pu_hero then
        return "self"
    elseif w == pu_foe or w == pu_item or w == pu_tree then
        return "target"
    endif
    return "other"
endfunction

function PU_Order takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string row = "PROBE " + I2S(pu_at) + " "
    if GetTriggerUnit() != pu_hero then
        return
    endif
    if e == EVENT_PLAYER_UNIT_ISSUED_ORDER then
        set row = row + "order "
    elseif e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set row = row + "point "
    else
        set row = row + "target "
    endif
    set row = row + I2S(GetIssuedOrderId()) + " on=" + PU_Who(GetOrderTarget()) + " unit=" + PU_Who(GetOrderTargetUnit())
    if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set row = row + " at=" + PU_Far(GetOrderPointX() - pu_x) + "," + PU_Far(GetOrderPointY() - pu_y)
    endif
    call Preload(row + " cur=" + I2S(GetUnitCurrentOrder(pu_hero)))
endfunction

function PU_Spell takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string row = "PROBE " + I2S(pu_at) + " "
    if GetTriggerUnit() != pu_hero then
        return
    endif
    if e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set row = row + "channel"
    elseif e == EVENT_PLAYER_UNIT_SPELL_CAST then
        set row = row + "cast"
    elseif e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        set row = row + "effect"
    elseif e == EVENT_PLAYER_UNIT_SPELL_FINISH then
        set row = row + "finish"
    else
        set row = row + "endcast"
    endif
    set row = row + " unit=" + PU_Who(GetSpellTargetUnit()) + " item=" + PU_Who(GetSpellTargetItem()) + " tree=" + PU_Who(GetSpellTargetDestructable())
    set row = row + " at=" + PU_Far(GetSpellTargetX() - pu_x) + "," + PU_Far(GetSpellTargetY() - pu_y)
    call Preload(row + " cur=" + I2S(GetUnitCurrentOrder(pu_hero)))
endfunction

function PU_Remove takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) != 'htow' then
        call RemoveUnit(GetEnumUnit())
    endif
endfunction

function PU_Clear takes nothing returns nothing
    local integer p = 0
    loop
        exitwhen p > 1
        call GroupEnumUnitsOfPlayer(pu_old, Player(p), null)
        call ForGroup(pu_old, function PU_Remove)
        set p = p + 1
    endloop
    if pu_item != null then
        call RemoveItem(pu_item)
        set pu_item = null
    endif
    if pu_tree != null then
        call RemoveDestructable(pu_tree)
        set pu_tree = null
    endif
endfunction

function PU_FindWard takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) == 'oeye' then
        set pu_ward = GetEnumUnit()
    endif
endfunction

function PU_Life takes unit u returns string
    if u == null then
        return "-"
    endif
    return I2S(R2I(GetUnitState(u, UNIT_STATE_LIFE) + 0.5))
endfunction

function PU_End takes nothing returns nothing
    local string row = "PROBE " + I2S(pu_at) + " end went=" + PU_Far(GetUnitX(pu_hero) - (pu_x - pu_gap[pu_at])) + " cur=" + I2S(GetUnitCurrentOrder(pu_hero))
    set pu_ward = null
    call GroupEnumUnitsOfPlayer(pu_old, Player(0), null)
    call ForGroup(pu_old, function PU_FindWard)
    if pu_foe != null and GetUnitTypeId(pu_foe) != 0 then
        set row = row + " foe=" + PU_Far(GetUnitX(pu_foe) - pu_x) + "," + PU_Far(GetUnitY(pu_foe) - pu_y) + " life=" + PU_Life(pu_foe)
    endif
    if pu_left != null then
        set row = row + " stood=" + PU_Life(pu_left) + " ahead=" + PU_Life(pu_dest)
    endif
    if pu_ward != null then
        set row = row + " ward=" + PU_Far(GetUnitX(pu_ward) - pu_x) + "," + PU_Far(GetUnitY(pu_ward) - pu_y)
    endif
    call Preload(row)
endfunction

function PU_Twist takes nothing returns nothing
    local string t = pu_twist[pu_at]
    if t == "kill" then
        call KillUnit(pu_foe)
    elseif t == "gone" then
        call RemoveUnit(pu_foe)
        set pu_foe = null
    elseif t == "hide" then
        call ShowUnit(pu_foe, false)
    elseif t == "late" then
        call PauseUnit(pu_foe, false)
        call IssuePointOrder(pu_foe, "move", pu_x, pu_y + 900.0)
    endif
endfunction

function PU_Target takes string kind, string twist returns widget
    local integer id = 'hfoo'
    local integer owner = 1
    if kind == "self" then
        return pu_hero
    elseif kind == "item" then
        set pu_item = CreateItem('ratf', pu_x, pu_y)
        return pu_item
    elseif kind == "tree" then
        set pu_tree = CreateDestructable('LTlt', pu_x, pu_y, 270.0, 1.0, 0)
        return pu_tree
    elseif kind == "farm" then
        set id = 'hhou'
    elseif kind == "fly" then
        set id = 'hgry'
    elseif kind == "immune" then
        set id = 'efdr'
    elseif kind == "own" then
        set owner = 0
    endif
    set pu_foe = CreateUnit(Player(owner), id, pu_x, pu_y, 90.0)
    call SetUnitAcquireRange(pu_foe, 0.0)
    if kind == "invu" then
        call SetUnitInvulnerable(pu_foe, true)
    elseif kind == "dead" then
        call KillUnit(pu_foe)
    endif
    if twist == "walk" then
        call IssuePointOrder(pu_foe, "move", pu_x, pu_y + 900.0)
    elseif id != 'hhou' and kind != "dead" then
        call PauseUnit(pu_foe, true)
    endif
    return pu_foe
endfunction

function PU_Give takes nothing returns nothing
    local boolean b
    local string t = pu_twist[pu_at]
    local widget w
    if t == "fog" then
        set w = PU_Target(pu_kind[pu_at], t)
    else
        set w = PU_Target(pu_kind[pu_at], t)
    endif
    if t == "mana" then
        call SetUnitState(pu_hero, UNIT_STATE_MANA, 0.0)
    elseif t == "cool" then
        call IssuePointOrder(pu_hero, pu_order[pu_at], pu_x, pu_y + 10.0)
    endif
    set b = IssueTargetOrder(pu_hero, pu_order[pu_at], w)
    if b then
        call Preload("PROBE " + I2S(pu_at) + " answer=T " + pu_order[pu_at] + " " + pu_kind[pu_at] + " " + t + " cur=" + I2S(GetUnitCurrentOrder(pu_hero)))
    else
        call Preload("PROBE " + I2S(pu_at) + " answer=F " + pu_order[pu_at] + " " + pu_kind[pu_at] + " " + t + " cur=" + I2S(GetUnitCurrentOrder(pu_hero)))
    endif
    if t == "late" then
        call TimerStart(CreateTimer(), 1.5, false, function PU_Twist)
    else
        call TimerStart(CreateTimer(), 1.0, false, function PU_Twist)
    endif
    call TimerStart(CreateTimer(), 4.5, false, function PU_End)
    set w = null
endfunction

function PU_Next takes nothing returns nothing
    local real x = -1500.0
    call PU_Clear()
    set pu_foe = null
    set pu_left = null
    set pu_dest = null
    set pu_at = pu_at + 1
    if pu_at >= pu_n then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("point-order-unit.txt")
        return
    endif
    set pu_x = x + pu_gap[pu_at]
    set pu_y = -200.0
    set pu_hero = CreateUnit(Player(0), 'Hpal', x, pu_y, 0.0)
    call SetHeroLevel(pu_hero, 10, false)
    call SetUnitAcquireRange(pu_hero, 0.0)
    call SetUnitInvulnerable(pu_hero, true)
    call UnitAddAbility(pu_hero, pu_abil[pu_at])
    call SetUnitState(pu_hero, UNIT_STATE_MANA, GetUnitState(pu_hero, UNIT_STATE_MAX_MANA))
    if pu_twist[pu_at] == "late" then
        set pu_left = CreateUnit(Player(1), 'hhou', pu_x, pu_y - 128.0, 270.0)
        set pu_dest = CreateUnit(Player(1), 'hhou', pu_x + 160.0, pu_y + 896.0, 270.0)
    endif
    call TimerStart(CreateTimer(), 0.25, false, function PU_Give)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local trigger s = CreateTrigger()
    set pu_old = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerTechMaxAllowed(Player(0), 'Hpal', 99)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function PU_Order)
    call TriggerRegisterPlayerUnitEvent(s, Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerRegisterPlayerUnitEvent(s, Player(0), EVENT_PLAYER_UNIT_SPELL_CAST, null)
    call TriggerRegisterPlayerUnitEvent(s, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerRegisterPlayerUnitEvent(s, Player(0), EVENT_PLAYER_UNIT_SPELL_FINISH, null)
    call TriggerRegisterPlayerUnitEvent(s, Player(0), EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)
    call TriggerAddAction(s, function PU_Spell)
    call PU_Add('AHfs', "flamestrike", "enemy", "", 500.0)
    call PU_Add('AHfs', "flamestrike", "enemy", "walk", 1400.0)
    call PU_Add('AHfs', "flamestrike", "enemy", "walk", 500.0)
    call PU_Add('AHbz', "blizzard", "enemy", "late", 600.0)
    call PU_Add('Aeye', "evileye", "enemy", "walk", 1000.0)
    call PU_Add('ANsi', "silence", "enemy", "fog", 2500.0)
    call PU_Add('ANsi', "silence", "farm", "", 500.0)
    call PU_Add('ANsi', "silence", "item", "", 500.0)
    call PU_Add('ANsi', "silence", "tree", "", 500.0)
    call PU_Add('ANsi', "silence", "dead", "", 500.0)
    call PU_Add('ANsi', "silence", "immune", "", 500.0)
    call PU_Add('ANsi', "silence", "invu", "", 500.0)
    call PU_Add('AHfs', "flamestrike", "fly", "", 500.0)
    call PU_Add('ANsi', "silence", "self", "", 500.0)
    call PU_Add('ANsi', "silence", "own", "", 500.0)
    call PU_Add('ANsi', "silence", "enemy", "mana", 500.0)
    call PU_Add('ANsi', "silence", "enemy", "cool", 500.0)
    call PU_Add('ANsi', "silence", "enemy", "kill", 1700.0)
    call PU_Add('ANsi', "silence", "enemy", "gone", 1700.0)
    call PU_Add('ANsi', "silence", "enemy", "hide", 1700.0)
    call PU_Add('AEbl', "blink", "enemy", "", 500.0)
    call PU_Add('AOsh', "shockwave", "enemy", "walk", 1400.0)
    call PU_Add('AEfn', "forceofnature", "enemy", "", 500.0)
    call PU_Add('AEfn', "forceofnature", "tree", "", 500.0)
    call TimerStart(CreateTimer(), 5.0, true, function PU_Next)
endfunction

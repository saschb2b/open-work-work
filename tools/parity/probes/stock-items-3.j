// PROBE (#3064): where the Wand of Neutralization's spell goes next, and what the events of an aimed item read. One Paladin
// of Player 0 per scene.
//   chain   0 is the target at 0,-400 with a bad spell, as have the others; each unit's number and the tenth it lost it
//   cut     a Healing Salve or a Flare Gun with one charge: at each event the current order, the charges and whether the
//           item is in its slot (+ or -); the listener of the effect may give a stop or a move
// Events: n p t orders with the id above 852000, h c e f d the five spell events, u item used, each with hundredths of a
// second since the use.
// Run: tools/oww.py parity stock-items-3 --ensure --timeout 600 --stock MAP (a flat map)
//
// globals
//     integer skt_scene = -1
//     integer skt_step = 0
//     integer skt_last = 0
//     timer skt_t = null
//     timer skt_clock = null
//     unit skt_h = null
//     unit skt_o = null
//     item skt_it = null
//     string skt_name = ""
//     string skt_log = ""
//     string skt_more = ""
//     integer skt_kind = 0
//     integer skt_cut = 0
//     integer skt_aim = 0
//     integer skt_use = 5
//     integer skt_till = 30
//     real skt_px = 0.0
//     real skt_py = 0.0
//     real skt_hm = 0.0
//     real skt_om = 0.0
//     real skt_hl = 0.0
//     real skt_x = 0.0
//     real skt_y = 0.0
//     boolean skt_on = false
//     unit array skt_u
//     real array skt_ux
//     real array skt_uy
//     boolean array skt_seen
//     integer array skt_code
//     integer skt_n = 0
//     group skt_casters = null
//     group skt_all = null
//     unit skt_summoned = null
// endglobals

function SKT_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function SKT_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function SKT_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("stock-items-3.txt")
endfunction

function SKT_Ev takes string s returns nothing
    if skt_on and GetTriggerUnit() == skt_h then
        set skt_log = skt_log + s + I2S(R2I(TimerGetElapsed(skt_clock) * 100.0 + 0.5))
        if skt_kind == 11 then
            set skt_log = skt_log + ":" + I2S(GetUnitCurrentOrder(skt_h)) + ":" + I2S(GetItemCharges(skt_it))
            if UnitItemInSlot(skt_h, 0) == skt_it then
                set skt_log = skt_log + "+"
            else
                set skt_log = skt_log + "-"
            endif
        endif
        set skt_log = skt_log + " "
        if s == "e" and skt_cut == 1 then
            set skt_cut = 0
            call IssueImmediateOrder(skt_h, "stop")
        elseif s == "e" and skt_cut == 2 then
            set skt_cut = 0
            call IssuePointOrder(skt_h, "move", skt_x + 300.0, skt_y)
        endif
    endif
endfunction

function SKT_EvN takes nothing returns boolean
    call SKT_Ev("n" + I2S(GetIssuedOrderId() - 852000) + "~")
    return false
endfunction

function SKT_EvP takes nothing returns boolean
    call SKT_Ev("p" + I2S(GetIssuedOrderId() - 852000) + "~")
    return false
endfunction

function SKT_EvT takes nothing returns boolean
    call SKT_Ev("t" + I2S(GetIssuedOrderId() - 852000) + "~")
    return false
endfunction

function SKT_EvH takes nothing returns boolean
    call SKT_Ev("h")
    return false
endfunction

function SKT_EvC takes nothing returns boolean
    call SKT_Ev("c")
    return false
endfunction

function SKT_EvE takes nothing returns boolean
    call SKT_Ev("e")
    return false
endfunction

function SKT_EvF takes nothing returns boolean
    call SKT_Ev("f")
    return false
endfunction

function SKT_EvD takes nothing returns boolean
    call SKT_Ev("d")
    return false
endfunction

function SKT_EvU takes nothing returns boolean
    call SKT_Ev("u")
    return false
endfunction

function SKT_Sum takes nothing returns boolean
    local unit s = GetSummonedUnit()
    set skt_summoned = s
    if skt_on and GetSummoningUnit() == skt_h then
        set skt_log = skt_log + "s" + I2S(R2I(TimerGetElapsed(skt_clock) * 100.0 + 0.5)) + " "
        set skt_u[skt_n] = s
        set skt_n = skt_n + 1
    endif
    return false
endfunction

function SKT_Listen takes playerunitevent e, code c, integer p returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(p), e, null)
    call TriggerAddCondition(t, Condition(c))
endfunction

function SKT_Gone takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function SKT_GoneItem takes nothing returns nothing
    call RemoveItem(GetEnumItem())
endfunction

function SKT_Sweep takes nothing returns nothing
    local group g = CreateGroup()
    local rect r = Rect(-3000.0, -3000.0, 3000.0, 3000.0)
    call GroupEnumUnitsInRect(g, r, null)
    call ForGroup(g, function SKT_Gone)
    call EnumItemsInRect(r, null, function SKT_GoneItem)
    call RemoveRect(r)
    call DestroyGroup(g)
endfunction

function SKT_Hero takes integer itemid, real mana, real life, real face returns nothing
    set skt_h = CreateUnit(Player(0), 'Hpal', skt_x, skt_y, face)
    call SetHeroLevel(skt_h, 5, false)
    call SetUnitState(skt_h, UNIT_STATE_LIFE, life)
    call SetUnitState(skt_h, UNIT_STATE_MANA, mana)
    call SetUnitAcquireRange(skt_h, 0.0)
    if itemid != 0 then
        set skt_it = UnitAddItemById(skt_h, itemid)
    endif
endfunction

function SKT_Put takes integer p, integer id, real dx, real dy returns unit
    local unit u = CreateUnit(Player(p), id, skt_x + dx, skt_y + dy, 90.0)
    call SetUnitAcquireRange(u, 0.0)
    if p != 0 then
        call PauseUnit(u, true)
    endif
    return u
endfunction

function SKT_Many takes integer p, integer id, real dx, real dy returns nothing
    set skt_u[skt_n] = SKT_Put(p, id, dx, dy)
    set skt_ux[skt_n] = GetUnitX(skt_u[skt_n])
    set skt_uy[skt_n] = GetUnitY(skt_u[skt_n])
    set skt_seen[skt_n] = false
    set skt_n = skt_n + 1
endfunction

function SKT_Steal takes string name, integer p, integer id, real dist, real mana, real own returns nothing
    set skt_name = "steal " + name
    set skt_kind = 1
    set skt_aim = 2
    call SKT_Hero('woms', own, 300.0, 270.0)
    set skt_o = SKT_Put(p, id, 0.0, 0.0 - dist)
    call SetUnitState(skt_o, UNIT_STATE_MANA, mana)
endfunction

function SKT_Recall takes string name, real face returns nothing
    set skt_name = "recall " + name
    set skt_kind = 2
    set skt_aim = 1
    set skt_px = skt_x + 1500.0
    set skt_py = skt_y
    call SKT_Hero('amrc', 100.0, 300.0, face)
endfunction

function SKT_Buff takes integer p, unit target, integer abil, string order returns nothing
    local unit c = CreateUnit(Player(p), 'hsor', GetUnitX(target) + 200.0, GetUnitY(target) + 60.0, 180.0)
    call UnitAddAbility(c, abil)
    call SetUnitState(c, UNIT_STATE_MANA, 200.0)
    call SetUnitAcquireRange(c, 0.0)
    call IssueTargetOrder(c, order, target)
    call GroupAddUnit(skt_casters, c)
endfunction

function SKT_Neut takes string name, integer p, integer good, integer bad returns nothing
    set skt_name = "neut " + name
    set skt_kind = 3
    set skt_aim = 2
    set skt_use = 30
    set skt_till = 60
    call SKT_Hero('wneu', 100.0, 300.0, 270.0)
    if p < 0 then
        set skt_o = skt_h
    else
        set skt_o = SKT_Put(p, 'hfoo', 0.0, -400.0)
    endif
    set skt_u[0] = skt_o
    set skt_n = 1
    if good == 1 then
        call SKT_Buff(GetPlayerId(GetOwningPlayer(skt_o)), skt_o, 'ACif', "innerfire")
    endif
    if bad == 1 then
        call SKT_Buff(1 - GetPlayerId(GetOwningPlayer(skt_o)), skt_o, 'ACsw', "slow")
    endif
endfunction

function SKT_Chain takes integer p, real dx, real dy, integer good, integer bad returns nothing
    call SKT_Many(p, 'hfoo', dx, dy)
    if good == 1 then
        call SKT_Buff(p, skt_u[skt_n - 1], 'ACif', "innerfire")
    endif
    if bad == 1 then
        call SKT_Buff(1 - p, skt_u[skt_n - 1], 'ACsw', "slow")
    endif
endfunction

function SKT_Tiny takes string name, integer itemid, real dist returns nothing
    set skt_name = "tiny " + name + " " + I2S(R2I(dist))
    set skt_kind = 4
    set skt_aim = 1
    set skt_till = 45
    set skt_px = skt_x
    set skt_py = skt_y - dist
    call SKT_Hero(itemid, 100.0, 300.0, 270.0)
endfunction

function SKT_Line takes integer p, integer count, real step, integer good, integer bad returns nothing
    local integer i = 1
    loop
        exitwhen i > count
        call SKT_Chain(p, step * i, -400.0, good, bad)
        set i = i + 1
    endloop
endfunction

function SKT_Walk takes string name, integer itemid, boolean walks returns nothing
    set skt_name = "walk " + name
    set skt_kind = 10
    set skt_aim = 0
    call SKT_Hero(itemid, 100.0, 300.0, 270.0)
    if walks then
        call IssuePointOrder(skt_h, "move", skt_x, skt_y - 1200.0)
    endif
endfunction

function SKT_Open takes nothing returns nothing
    local integer k = skt_scene
    set skt_use = 5
    set skt_till = 30
    set skt_aim = 0
    set skt_o = null
    set skt_it = null
    set skt_n = 0
    set skt_summoned = null
    if k == 0 then
        call SKT_Neut("150 above, 100 below", 0, 0, 1)
        call SKT_Chain(0, 0.0, -250.0, 0, 1)
        call SKT_Chain(0, 0.0, -500.0, 0, 1)
        set skt_till = 48
    elseif k == 1 then
        call SKT_Neut("200 above, 300 below", 0, 0, 1)
        call SKT_Chain(0, 0.0, -200.0, 0, 1)
        call SKT_Chain(0, 0.0, -700.0, 0, 1)
        set skt_till = 48
    elseif k == 2 then
        call SKT_Neut("300 left, 100 right", 0, 0, 1)
        call SKT_Chain(0, -300.0, -400.0, 0, 1)
        call SKT_Chain(0, 100.0, -400.0, 0, 1)
        set skt_till = 48
    elseif k == 3 then
        call SKT_Neut("100 right, 300 left", 0, 0, 1)
        call SKT_Chain(0, 100.0, -400.0, 0, 1)
        call SKT_Chain(0, -300.0, -400.0, 0, 1)
        set skt_till = 48
    elseif k == 4 then
        call SKT_Neut("100 left, 300 right", 0, 0, 1)
        call SKT_Chain(0, -100.0, -400.0, 0, 1)
        call SKT_Chain(0, 300.0, -400.0, 0, 1)
        set skt_till = 48
    elseif k == 5 then
        call SKT_Neut("300 right, 200 left, 100 above", 0, 0, 1)
        call SKT_Chain(0, 300.0, -400.0, 0, 1)
        call SKT_Chain(0, -200.0, -400.0, 0, 1)
        call SKT_Chain(0, 0.0, -300.0, 0, 1)
        set skt_till = 48
    elseif k == 6 then
        call SKT_Neut("300 left, 200 right, 100 below", 0, 0, 1)
        call SKT_Chain(0, -300.0, -400.0, 0, 1)
        call SKT_Chain(0, 200.0, -400.0, 0, 1)
        call SKT_Chain(0, 0.0, -500.0, 0, 1)
        set skt_till = 48
    elseif k == 7 then
        call SKT_Neut("100 below, 200 right, 300 left", 0, 0, 1)
        call SKT_Chain(0, 0.0, -500.0, 0, 1)
        call SKT_Chain(0, 200.0, -400.0, 0, 1)
        call SKT_Chain(0, -300.0, -400.0, 0, 1)
        set skt_till = 48
    elseif k == 8 then
        call SKT_Neut("100 upper right, 100 lower left", 0, 0, 1)
        call SKT_Chain(0, 70.0, -330.0, 0, 1)
        call SKT_Chain(0, -70.0, -470.0, 0, 1)
        set skt_till = 48
    elseif k == 9 then
        call SKT_Neut("200 lower right, 200 upper left", 0, 0, 1)
        call SKT_Chain(0, 140.0, -540.0, 0, 1)
        call SKT_Chain(0, -140.0, -260.0, 0, 1)
        set skt_till = 48
    elseif k == 10 then
        set skt_name = "salve"
        set skt_kind = 11
        set skt_aim = 2
        set skt_cut = 0
        call SKT_Hero('hslv', 100.0, 300.0, 270.0)
        call SetItemCharges(skt_it, 1)
        set skt_o = SKT_Put(0, 'hfoo', 0.0, -80.0)
        call SetUnitState(skt_o, UNIT_STATE_LIFE, 200.0)
        set skt_hl = 200.0
        set skt_till = 25
    elseif k == 11 then
        set skt_name = "salve, stop at the effect"
        set skt_kind = 11
        set skt_aim = 2
        set skt_cut = 1
        call SKT_Hero('hslv', 100.0, 300.0, 270.0)
        call SetItemCharges(skt_it, 1)
        set skt_o = SKT_Put(0, 'hfoo', 0.0, -80.0)
        call SetUnitState(skt_o, UNIT_STATE_LIFE, 200.0)
        set skt_hl = 200.0
        set skt_till = 25
    elseif k == 12 then
        set skt_name = "salve, move at the effect"
        set skt_kind = 11
        set skt_aim = 2
        set skt_cut = 2
        call SKT_Hero('hslv', 100.0, 300.0, 270.0)
        call SetItemCharges(skt_it, 1)
        set skt_o = SKT_Put(0, 'hfoo', 0.0, -80.0)
        call SetUnitState(skt_o, UNIT_STATE_LIFE, 200.0)
        set skt_hl = 200.0
        set skt_till = 25
    elseif k == 13 then
        set skt_name = "flare gun"
        set skt_kind = 11
        set skt_aim = 1
        set skt_cut = 0
        call SKT_Hero('fgun', 100.0, 300.0, 270.0)
        call SetItemCharges(skt_it, 1)
        set skt_px = skt_x
        set skt_py = skt_y - 200.0
        set skt_till = 25
    elseif k == 14 then
        set skt_name = "flare gun, stop at the effect"
        set skt_kind = 11
        set skt_aim = 1
        set skt_cut = 1
        call SKT_Hero('fgun', 100.0, 300.0, 270.0)
        call SetItemCharges(skt_it, 1)
        set skt_px = skt_x
        set skt_py = skt_y - 200.0
        set skt_till = 25
    elseif k == 15 then
        set skt_name = "flare gun, move at the effect"
        set skt_kind = 11
        set skt_aim = 1
        set skt_cut = 2
        call SKT_Hero('fgun', 100.0, 300.0, 270.0)
        call SetItemCharges(skt_it, 1)
        set skt_px = skt_x
        set skt_py = skt_y - 200.0
        set skt_till = 25
    endif
endfunction

function SKT_Marks takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= skt_n
        set skt_seen[i] = GetUnitAbilityLevel(skt_u[i], 'Binf') > 0 or GetUnitAbilityLevel(skt_u[i], 'Bslo') > 0
        if GetUnitAbilityLevel(skt_u[i], 'Binf') > 0 then
            set skt_more = skt_more + "g"
        endif
        if GetUnitAbilityLevel(skt_u[i], 'Bslo') > 0 then
            set skt_more = skt_more + "b"
        endif
        set skt_more = skt_more + "."
        set i = i + 1
    endloop
    set skt_hl = GetWidgetLife(skt_o)
endfunction

function SKT_Kind takes integer id returns string
    if id == 'otbk' then
        return "otbk"
    elseif id == 'osw1' then
        return "osw1"
    endif
    return I2S(id)
endfunction

function SKT_Mana takes unit u returns string
    return R2SW(GetUnitState(u, UNIT_STATE_MANA), 1, 1)
endfunction

function SKT_Offset takes unit u returns string
    return I2S(R2I(GetUnitX(u) - skt_x)) + "," + I2S(R2I(GetUnitY(u) - skt_y))
endfunction

function SKT_Go takes nothing returns nothing
    local boolean b = false
    call ForGroup(skt_casters, function SKT_Gone)
    call GroupClear(skt_casters)
    if skt_o == null and (skt_kind == 3 or skt_kind == 7) then
        set skt_o = skt_summoned
        set skt_u[0] = skt_o
        set skt_n = 1
    endif
    set skt_hm = GetUnitState(skt_h, UNIT_STATE_MANA)
    set skt_om = GetUnitState(skt_o, UNIT_STATE_MANA)
    set skt_hl = GetUnitState(skt_h, UNIT_STATE_LIFE)
    if skt_kind == 3 then
        set skt_more = " had="
        call SKT_Marks()
    endif
    set skt_log = ""
    set skt_on = true
    call TimerStart(skt_clock, 1000.0, false, null)
    if skt_aim == 0 then
        set b = UnitUseItem(skt_h, skt_it)
    elseif skt_aim == 1 then
        set b = UnitUseItemPoint(skt_h, skt_it, skt_px, skt_py)
    elseif skt_aim == 2 then
        set b = UnitUseItemTarget(skt_h, skt_it, skt_o)
    else
        set b = IssueImmediateOrder(skt_h, "spiritwolf")
    endif
    set skt_more = skt_more + " ret=" + SKT_B(b)
    if skt_kind == 10 then
        set skt_more = skt_more + " order~0:" + I2S(GetUnitCurrentOrder(skt_h)) + " hero~0:" + SKT_Offset(skt_h)
    endif
    if skt_kind == 1 or skt_kind == 8 then
        set skt_more = skt_more + " h=" + R2SW(skt_hm, 1, 1) + ">" + SKT_Mana(skt_h) + " o=" + R2SW(skt_om, 1, 1) + ">" + SKT_Mana(skt_o)
    endif
endfunction

function SKT_Look takes nothing returns nothing
    local integer i = 0
    local string at = "~" + I2S(skt_step - skt_use) + ":"
    local boolean now
    if skt_kind == 1 or skt_kind == 6 or skt_kind == 7 or skt_kind == 8 then
        if GetUnitState(skt_h, UNIT_STATE_MANA) - skt_hm > 2.0 or GetUnitState(skt_h, UNIT_STATE_MANA) - skt_hm < -2.0 then
            set skt_more = skt_more + " h" + at + SKT_Mana(skt_h)
        endif
        if skt_o != null and (GetUnitState(skt_o, UNIT_STATE_MANA) - skt_om > 2.0 or GetUnitState(skt_o, UNIT_STATE_MANA) - skt_om < -2.0) then
            set skt_more = skt_more + " o" + at + SKT_Mana(skt_o)
        endif
        if GetUnitState(skt_h, UNIT_STATE_LIFE) - skt_hl > 5.0 or GetUnitState(skt_h, UNIT_STATE_LIFE) - skt_hl < -5.0 then
            set skt_more = skt_more + " life" + at + I2S(R2I(GetUnitState(skt_h, UNIT_STATE_LIFE)))
            set skt_hl = GetUnitState(skt_h, UNIT_STATE_LIFE)
        endif
        set skt_hm = GetUnitState(skt_h, UNIT_STATE_MANA)
        set skt_om = GetUnitState(skt_o, UNIT_STATE_MANA)
    elseif skt_kind == 2 then
        loop
            exitwhen i >= skt_n
            if not skt_seen[i] and (GetUnitX(skt_u[i]) - skt_ux[i] > 200.0 or GetUnitX(skt_u[i]) - skt_ux[i] < -200.0) then
                set skt_seen[i] = true
                set skt_more = skt_more + " " + I2S(i) + "~" + I2S(skt_step - skt_use)
            endif
            set i = i + 1
        endloop
    elseif skt_kind == 3 then
        loop
            exitwhen i >= skt_n
            set now = GetUnitAbilityLevel(skt_u[i], 'Binf') > 0 or GetUnitAbilityLevel(skt_u[i], 'Bslo') > 0
            if skt_seen[i] and not now then
                set skt_more = skt_more + " " + I2S(i) + at + "gone"
            endif
            set skt_seen[i] = now
            set i = i + 1
        endloop
    elseif skt_kind == 10 then
        if skt_step - skt_use == 1 or skt_step - skt_use == 10 then
            set skt_more = skt_more + " order" + at + I2S(GetUnitCurrentOrder(skt_h)) + " hero" + at + SKT_Offset(skt_h)
        endif
    elseif skt_kind == 9 then
        loop
            exitwhen i >= skt_n
            if not skt_seen[i] and GetWidgetLife(skt_u[i]) < 0.5 then
                set skt_seen[i] = true
                set skt_more = skt_more + " " + I2S(i) + "~" + I2S(R2I(TimerGetElapsed(skt_clock) * 100.0 + 0.5)) + ":dead"
            endif
            set i = i + 1
        endloop
    endif
endfunction

function SKT_Building takes nothing returns boolean
    return IsUnitType(GetFilterUnit(), UNIT_TYPE_STRUCTURE)
endfunction

function SKT_Built takes nothing returns nothing
    local group g = CreateGroup()
    local unit b
    if not skt_seen[0] then
        call GroupEnumUnitsInRange(g, skt_px, skt_py, 600.0, Condition(function SKT_Building))
        set b = FirstOfGroup(g)
        if b != null then
            set skt_seen[0] = true
            set skt_more = skt_more + " built~" + I2S(skt_step - skt_use) + ":" + SKT_Offset(b) + " life=" + I2S(R2I(GetWidgetLife(b))) + " hero=" + SKT_Offset(skt_h)
        endif
    endif
    call DestroyGroup(g)
endfunction

function SKT_Close takes nothing returns nothing
    local integer i = 0
    local string s = "PROBE " + I2S(skt_scene) + " " + skt_name + skt_more
    if skt_it != null then
        set s = s + " charges=" + I2S(GetItemCharges(skt_it)) + " kept=" + SKT_B(UnitHasItem(skt_h, skt_it))
    endif
    call Preload(s)
    call Preload("PROBE " + I2S(skt_scene) + " events " + skt_log + "order=" + I2S(GetUnitCurrentOrder(skt_h)) + " hero=" + SKT_Offset(skt_h))
    if skt_kind == 5 then
        loop
            exitwhen i >= skt_n
            call Preload("PROBE " + I2S(skt_scene) + " summoned " + I2S(i) + " " + SKT_Kind(GetUnitTypeId(skt_u[i])) + " at " + SKT_Offset(skt_u[i]) + " face=" + I2S(R2I(GetUnitFacing(skt_u[i]) + 0.5)) + " buff=" + SKT_B(GetUnitAbilityLevel(skt_u[i], 'BIsh') > 0) + SKT_B(GetUnitAbilityLevel(skt_u[i], 'BOsf') > 0) + " summoned=" + SKT_B(IsUnitType(skt_u[i], UNIT_TYPE_SUMMONED)) + " food=" + I2S(GetUnitFoodUsed(skt_u[i])))
            set i = i + 1
        endloop
    endif
    if skt_kind == 2 then
        set s = "PROBE " + I2S(skt_scene) + " starts"
        loop
            exitwhen i >= skt_n
            set s = s + " " + I2S(i) + ":" + I2S(R2I(skt_ux[i] - skt_x)) + "," + I2S(R2I(skt_uy[i] - skt_y))
            set i = i + 1
        endloop
        call Preload(s)
        set i = 0
        set s = "PROBE " + I2S(skt_scene) + " ends"
        loop
            exitwhen i >= skt_n
            set s = s + " " + I2S(i) + ":" + SKT_Offset(skt_u[i])
            set i = i + 1
        endloop
        call Preload(s)
    endif
    if skt_kind == 7 then
        call Preload("PROBE " + I2S(skt_scene) + " owner=" + I2S(GetPlayerId(GetOwningPlayer(skt_o))))
    endif
    if (skt_kind == 8 or skt_kind == 11) and skt_o != null then
        call Preload("PROBE " + I2S(skt_scene) + " target life=" + I2S(R2I(GetWidgetLife(skt_o))))
    endif
endfunction

function SKT_Beat takes nothing returns nothing
    set skt_step = skt_step + 1
    if skt_step == 1 then
        set skt_scene = skt_scene + 1
        if skt_scene == 16 then
            call PauseTimer(skt_t)
            call SKT_End()
            return
        endif
        set skt_more = ""
        set skt_log = ""
        set skt_seen[0] = false
        call SKT_Open()
    elseif skt_step == skt_use then
        call SKT_Go()
    elseif skt_step > skt_use and skt_step < skt_till then
        call SKT_Look()
        if skt_kind == 4 or skt_kind == 6 then
            call SKT_Built()
        endif
    elseif skt_step == skt_till then
        set skt_on = false
        call SKT_Close()
        call SKT_Sweep()
        set skt_step = -3
    endif
endfunction

function SKT_Run takes nothing returns nothing
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    set skt_casters = CreateGroup()
    call SetPlayerAlliance(Player(0), Player(2), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(2), Player(0), ALLIANCE_PASSIVE, true)
    call SKT_Listen(EVENT_PLAYER_UNIT_ISSUED_ORDER, function SKT_EvN, 0)
    call SKT_Listen(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function SKT_EvP, 0)
    call SKT_Listen(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function SKT_EvT, 0)
    call SKT_Listen(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function SKT_EvH, 0)
    call SKT_Listen(EVENT_PLAYER_UNIT_SPELL_CAST, function SKT_EvC, 0)
    call SKT_Listen(EVENT_PLAYER_UNIT_SPELL_EFFECT, function SKT_EvE, 0)
    call SKT_Listen(EVENT_PLAYER_UNIT_SPELL_FINISH, function SKT_EvF, 0)
    call SKT_Listen(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function SKT_EvD, 0)
    call SKT_Listen(EVENT_PLAYER_UNIT_USE_ITEM, function SKT_EvU, 0)
    call SKT_Listen(EVENT_PLAYER_UNIT_SUMMON, function SKT_Sum, 0)
    call SKT_Listen(EVENT_PLAYER_UNIT_SUMMON, function SKT_Sum, 1)
    set skt_clock = CreateTimer()
    set skt_t = CreateTimer()
    call TimerStart(skt_t, 0.1, true, function SKT_Beat)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function SKT_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function SKT_Run)
endfunction

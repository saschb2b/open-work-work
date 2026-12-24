// PROBE (#3063, #3064): how far the Wand of Neutralization's spell jumps and to whom, what UnitUseItem does with an item
// that asks for a target, and whom the Tome of Sacrifices takes. One Paladin of Player 0 per scene.
//   chain   0 is the target, g a good spell, b a bad one on it; each unit's spells and the tenth they were gone
//   walk    UnitUseItem on an aimed item by a Hero that stands or walks: the events, the order read at once and later
//   tome    on an own Ghoul and an own Skeleton
// Events: n p t orders with the id above 852000, h c e f d the five spell events, u item used, each with hundredths of a
// second since the use.
// Run: tools/oww.py parity stock-items-2 --ensure --timeout 900 --stock MAP (a flat map)
//
// globals
//     integer sjt_scene = -1
//     integer sjt_step = 0
//     integer sjt_last = 0
//     timer sjt_t = null
//     timer sjt_clock = null
//     unit sjt_h = null
//     unit sjt_o = null
//     item sjt_it = null
//     string sjt_name = ""
//     string sjt_log = ""
//     string sjt_more = ""
//     integer sjt_kind = 0
//     integer sjt_aim = 0
//     integer sjt_use = 5
//     integer sjt_till = 30
//     real sjt_px = 0.0
//     real sjt_py = 0.0
//     real sjt_hm = 0.0
//     real sjt_om = 0.0
//     real sjt_hl = 0.0
//     real sjt_x = 0.0
//     real sjt_y = 0.0
//     boolean sjt_on = false
//     unit array sjt_u
//     real array sjt_ux
//     real array sjt_uy
//     boolean array sjt_seen
//     integer array sjt_code
//     integer sjt_n = 0
//     group sjt_casters = null
//     group sjt_all = null
//     unit sjt_summoned = null
// endglobals

function SJT_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function SJT_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function SJT_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("stock-items-2.txt")
endfunction

function SJT_Ev takes string s returns nothing
    if sjt_on and GetTriggerUnit() == sjt_h then
        set sjt_log = sjt_log + s + I2S(R2I(TimerGetElapsed(sjt_clock) * 100.0 + 0.5)) + " "
    endif
endfunction

function SJT_EvN takes nothing returns boolean
    call SJT_Ev("n" + I2S(GetIssuedOrderId() - 852000) + "~")
    return false
endfunction

function SJT_EvP takes nothing returns boolean
    call SJT_Ev("p" + I2S(GetIssuedOrderId() - 852000) + "~")
    return false
endfunction

function SJT_EvT takes nothing returns boolean
    call SJT_Ev("t" + I2S(GetIssuedOrderId() - 852000) + "~")
    return false
endfunction

function SJT_EvH takes nothing returns boolean
    call SJT_Ev("h")
    return false
endfunction

function SJT_EvC takes nothing returns boolean
    call SJT_Ev("c")
    return false
endfunction

function SJT_EvE takes nothing returns boolean
    call SJT_Ev("e")
    return false
endfunction

function SJT_EvF takes nothing returns boolean
    call SJT_Ev("f")
    return false
endfunction

function SJT_EvD takes nothing returns boolean
    call SJT_Ev("d")
    return false
endfunction

function SJT_EvU takes nothing returns boolean
    call SJT_Ev("u")
    return false
endfunction

function SJT_Sum takes nothing returns boolean
    local unit s = GetSummonedUnit()
    set sjt_summoned = s
    if sjt_on and GetSummoningUnit() == sjt_h then
        set sjt_log = sjt_log + "s" + I2S(R2I(TimerGetElapsed(sjt_clock) * 100.0 + 0.5)) + " "
        set sjt_u[sjt_n] = s
        set sjt_n = sjt_n + 1
    endif
    return false
endfunction

function SJT_Listen takes playerunitevent e, code c, integer p returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(p), e, null)
    call TriggerAddCondition(t, Condition(c))
endfunction

function SJT_Gone takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function SJT_GoneItem takes nothing returns nothing
    call RemoveItem(GetEnumItem())
endfunction

function SJT_Sweep takes nothing returns nothing
    local group g = CreateGroup()
    local rect r = Rect(-3000.0, -3000.0, 3000.0, 3000.0)
    call GroupEnumUnitsInRect(g, r, null)
    call ForGroup(g, function SJT_Gone)
    call EnumItemsInRect(r, null, function SJT_GoneItem)
    call RemoveRect(r)
    call DestroyGroup(g)
endfunction

function SJT_Hero takes integer itemid, real mana, real life, real face returns nothing
    set sjt_h = CreateUnit(Player(0), 'Hpal', sjt_x, sjt_y, face)
    call SetHeroLevel(sjt_h, 5, false)
    call SetUnitState(sjt_h, UNIT_STATE_LIFE, life)
    call SetUnitState(sjt_h, UNIT_STATE_MANA, mana)
    call SetUnitAcquireRange(sjt_h, 0.0)
    if itemid != 0 then
        set sjt_it = UnitAddItemById(sjt_h, itemid)
    endif
endfunction

function SJT_Put takes integer p, integer id, real dx, real dy returns unit
    local unit u = CreateUnit(Player(p), id, sjt_x + dx, sjt_y + dy, 90.0)
    call SetUnitAcquireRange(u, 0.0)
    if p != 0 then
        call PauseUnit(u, true)
    endif
    return u
endfunction

function SJT_Many takes integer p, integer id, real dx, real dy returns nothing
    set sjt_u[sjt_n] = SJT_Put(p, id, dx, dy)
    set sjt_ux[sjt_n] = GetUnitX(sjt_u[sjt_n])
    set sjt_uy[sjt_n] = GetUnitY(sjt_u[sjt_n])
    set sjt_seen[sjt_n] = false
    set sjt_n = sjt_n + 1
endfunction

function SJT_Steal takes string name, integer p, integer id, real dist, real mana, real own returns nothing
    set sjt_name = "steal " + name
    set sjt_kind = 1
    set sjt_aim = 2
    call SJT_Hero('woms', own, 300.0, 270.0)
    set sjt_o = SJT_Put(p, id, 0.0, 0.0 - dist)
    call SetUnitState(sjt_o, UNIT_STATE_MANA, mana)
endfunction

function SJT_Recall takes string name, real face returns nothing
    set sjt_name = "recall " + name
    set sjt_kind = 2
    set sjt_aim = 1
    set sjt_px = sjt_x + 1500.0
    set sjt_py = sjt_y
    call SJT_Hero('amrc', 100.0, 300.0, face)
endfunction

function SJT_Buff takes integer p, unit target, integer abil, string order returns nothing
    local unit c = CreateUnit(Player(p), 'hsor', GetUnitX(target) + 200.0, GetUnitY(target) + 60.0, 180.0)
    call UnitAddAbility(c, abil)
    call SetUnitState(c, UNIT_STATE_MANA, 200.0)
    call SetUnitAcquireRange(c, 0.0)
    call IssueTargetOrder(c, order, target)
    call GroupAddUnit(sjt_casters, c)
endfunction

function SJT_Neut takes string name, integer p, integer good, integer bad returns nothing
    set sjt_name = "neut " + name
    set sjt_kind = 3
    set sjt_aim = 2
    set sjt_use = 30
    set sjt_till = 60
    call SJT_Hero('wneu', 100.0, 300.0, 270.0)
    if p < 0 then
        set sjt_o = sjt_h
    else
        set sjt_o = SJT_Put(p, 'hfoo', 0.0, -400.0)
    endif
    set sjt_u[0] = sjt_o
    set sjt_n = 1
    if good == 1 then
        call SJT_Buff(GetPlayerId(GetOwningPlayer(sjt_o)), sjt_o, 'ACif', "innerfire")
    endif
    if bad == 1 then
        call SJT_Buff(1 - GetPlayerId(GetOwningPlayer(sjt_o)), sjt_o, 'ACsw', "slow")
    endif
endfunction

function SJT_Chain takes integer p, real dx, real dy, integer good, integer bad returns nothing
    call SJT_Many(p, 'hfoo', dx, dy)
    if good == 1 then
        call SJT_Buff(p, sjt_u[sjt_n - 1], 'ACif', "innerfire")
    endif
    if bad == 1 then
        call SJT_Buff(1 - p, sjt_u[sjt_n - 1], 'ACsw', "slow")
    endif
endfunction

function SJT_Tiny takes string name, integer itemid, real dist returns nothing
    set sjt_name = "tiny " + name + " " + I2S(R2I(dist))
    set sjt_kind = 4
    set sjt_aim = 1
    set sjt_till = 45
    set sjt_px = sjt_x
    set sjt_py = sjt_y - dist
    call SJT_Hero(itemid, 100.0, 300.0, 270.0)
endfunction

function SJT_Line takes integer p, integer count, real step, integer good, integer bad returns nothing
    local integer i = 1
    loop
        exitwhen i > count
        call SJT_Chain(p, step * i, -400.0, good, bad)
        set i = i + 1
    endloop
endfunction

function SJT_Walk takes string name, integer itemid, boolean walks returns nothing
    set sjt_name = "walk " + name
    set sjt_kind = 10
    set sjt_aim = 0
    call SJT_Hero(itemid, 100.0, 300.0, 270.0)
    if walks then
        call IssuePointOrder(sjt_h, "move", sjt_x, sjt_y - 1200.0)
    endif
endfunction

function SJT_Open takes nothing returns nothing
    local integer k = sjt_scene
    set sjt_use = 5
    set sjt_till = 30
    set sjt_aim = 0
    set sjt_o = null
    set sjt_it = null
    set sjt_n = 0
    set sjt_summoned = null
    if k == 0 then
        call SJT_Neut("line of own", 0, 0, 1)
        call SJT_Line(0, 10, 150.0, 0, 1)
        set sjt_till = 75
    elseif k == 1 then
        call SJT_Neut("line of enemies", 1, 1, 0)
        call SJT_Line(1, 10, 150.0, 1, 0)
        set sjt_till = 75
    elseif k == 2 then
        call SJT_Neut("own, enemy good 200, own bad 350", 0, 0, 1)
        call SJT_Chain(1, 200.0, -400.0, 1, 0)
        call SJT_Chain(0, 350.0, -400.0, 0, 1)
        set sjt_till = 60
    elseif k == 3 then
        call SJT_Neut("enemy, own bad 200, enemy good 350", 1, 1, 0)
        call SJT_Chain(0, 200.0, -400.0, 0, 1)
        call SJT_Chain(1, 350.0, -400.0, 1, 0)
        set sjt_till = 60
    elseif k == 4 then
        call SJT_Neut("own, own bad 300 left, 200 right, 100 below", 0, 0, 1)
        call SJT_Chain(0, -300.0, -400.0, 0, 1)
        call SJT_Chain(0, 200.0, -400.0, 0, 1)
        call SJT_Chain(0, 0.0, -500.0, 0, 1)
        set sjt_till = 60
    elseif k == 5 then
        call SJT_Neut("own, own bad 440", 0, 0, 1)
        call SJT_Chain(0, 440.0, -400.0, 0, 1)
        set sjt_till = 60
    elseif k == 6 then
        call SJT_Neut("own, own bad 420", 0, 0, 1)
        call SJT_Chain(0, 420.0, -400.0, 0, 1)
        set sjt_till = 60
    elseif k == 7 then
        call SJT_Neut("own, own good 150, own plain 200, own bad 300", 0, 0, 1)
        call SJT_Chain(0, 150.0, -400.0, 1, 0)
        call SJT_Chain(0, 200.0, -400.0, 0, 0)
        call SJT_Chain(0, 300.0, -400.0, 0, 1)
        set sjt_till = 60
    elseif k == 8 then
        call SJT_Walk("wand of mana stealing, stands", 'woms', false)
    elseif k == 9 then
        call SJT_Walk("wand of mana stealing, walks", 'woms', true)
    elseif k == 10 then
        call SJT_Walk("amulet of recall, walks", 'amrc', true)
    elseif k == 11 then
        call SJT_Walk("healing salve, walks", 'hslv', true)
    elseif k == 12 then
        call SJT_Walk("tiny great hall, walks", 'tgrh', true)
    elseif k == 13 then
        call SJT_Walk("healing potion, walks", 'phea', true)
    elseif k == 14 or k == 15 then
        set sjt_name = "tome on own ghoul"
        set sjt_kind = 8
        set sjt_aim = 2
        call SJT_Hero('tmsc', 200.0, 100.0, 270.0)
        if k == 14 then
            set sjt_o = SJT_Put(0, 'ugho', 0.0, -300.0)
        else
            set sjt_name = "tome on own skeleton"
            set sjt_o = SJT_Put(0, 'uske', 0.0, -300.0)
        endif
    elseif k == 16 then
        set sjt_name = "tome on enemy ghoul"
        set sjt_kind = 8
        set sjt_aim = 2
        call SJT_Hero('tmsc', 200.0, 100.0, 270.0)
        set sjt_o = SJT_Put(1, 'ugho', 0.0, -300.0)
    endif
endfunction

function SJT_Marks takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= sjt_n
        set sjt_seen[i] = GetUnitAbilityLevel(sjt_u[i], 'Binf') > 0 or GetUnitAbilityLevel(sjt_u[i], 'Bslo') > 0
        if GetUnitAbilityLevel(sjt_u[i], 'Binf') > 0 then
            set sjt_more = sjt_more + "g"
        endif
        if GetUnitAbilityLevel(sjt_u[i], 'Bslo') > 0 then
            set sjt_more = sjt_more + "b"
        endif
        set sjt_more = sjt_more + "."
        set i = i + 1
    endloop
    set sjt_hl = GetWidgetLife(sjt_o)
endfunction

function SJT_Kind takes integer id returns string
    if id == 'otbk' then
        return "otbk"
    elseif id == 'osw1' then
        return "osw1"
    endif
    return I2S(id)
endfunction

function SJT_Mana takes unit u returns string
    return R2SW(GetUnitState(u, UNIT_STATE_MANA), 1, 1)
endfunction

function SJT_Offset takes unit u returns string
    return I2S(R2I(GetUnitX(u) - sjt_x)) + "," + I2S(R2I(GetUnitY(u) - sjt_y))
endfunction

function SJT_Go takes nothing returns nothing
    local boolean b = false
    call ForGroup(sjt_casters, function SJT_Gone)
    call GroupClear(sjt_casters)
    if sjt_o == null and (sjt_kind == 3 or sjt_kind == 7) then
        set sjt_o = sjt_summoned
        set sjt_u[0] = sjt_o
        set sjt_n = 1
    endif
    set sjt_hm = GetUnitState(sjt_h, UNIT_STATE_MANA)
    set sjt_om = GetUnitState(sjt_o, UNIT_STATE_MANA)
    set sjt_hl = GetUnitState(sjt_h, UNIT_STATE_LIFE)
    if sjt_kind == 3 then
        set sjt_more = " had="
        call SJT_Marks()
    endif
    set sjt_log = ""
    set sjt_on = true
    call TimerStart(sjt_clock, 1000.0, false, null)
    if sjt_aim == 0 then
        set b = UnitUseItem(sjt_h, sjt_it)
    elseif sjt_aim == 1 then
        set b = UnitUseItemPoint(sjt_h, sjt_it, sjt_px, sjt_py)
    elseif sjt_aim == 2 then
        set b = UnitUseItemTarget(sjt_h, sjt_it, sjt_o)
    else
        set b = IssueImmediateOrder(sjt_h, "spiritwolf")
    endif
    set sjt_more = sjt_more + " ret=" + SJT_B(b)
    if sjt_kind == 10 then
        set sjt_more = sjt_more + " order~0:" + I2S(GetUnitCurrentOrder(sjt_h)) + " hero~0:" + SJT_Offset(sjt_h)
    endif
    if sjt_kind == 1 or sjt_kind == 8 then
        set sjt_more = sjt_more + " h=" + R2SW(sjt_hm, 1, 1) + ">" + SJT_Mana(sjt_h) + " o=" + R2SW(sjt_om, 1, 1) + ">" + SJT_Mana(sjt_o)
    endif
endfunction

function SJT_Look takes nothing returns nothing
    local integer i = 0
    local string at = "~" + I2S(sjt_step - sjt_use) + ":"
    local boolean now
    if sjt_kind == 1 or sjt_kind == 6 or sjt_kind == 7 or sjt_kind == 8 then
        if GetUnitState(sjt_h, UNIT_STATE_MANA) - sjt_hm > 2.0 or GetUnitState(sjt_h, UNIT_STATE_MANA) - sjt_hm < -2.0 then
            set sjt_more = sjt_more + " h" + at + SJT_Mana(sjt_h)
        endif
        if sjt_o != null and (GetUnitState(sjt_o, UNIT_STATE_MANA) - sjt_om > 2.0 or GetUnitState(sjt_o, UNIT_STATE_MANA) - sjt_om < -2.0) then
            set sjt_more = sjt_more + " o" + at + SJT_Mana(sjt_o)
        endif
        if GetUnitState(sjt_h, UNIT_STATE_LIFE) - sjt_hl > 5.0 or GetUnitState(sjt_h, UNIT_STATE_LIFE) - sjt_hl < -5.0 then
            set sjt_more = sjt_more + " life" + at + I2S(R2I(GetUnitState(sjt_h, UNIT_STATE_LIFE)))
            set sjt_hl = GetUnitState(sjt_h, UNIT_STATE_LIFE)
        endif
        set sjt_hm = GetUnitState(sjt_h, UNIT_STATE_MANA)
        set sjt_om = GetUnitState(sjt_o, UNIT_STATE_MANA)
    elseif sjt_kind == 2 then
        loop
            exitwhen i >= sjt_n
            if not sjt_seen[i] and (GetUnitX(sjt_u[i]) - sjt_ux[i] > 200.0 or GetUnitX(sjt_u[i]) - sjt_ux[i] < -200.0) then
                set sjt_seen[i] = true
                set sjt_more = sjt_more + " " + I2S(i) + "~" + I2S(sjt_step - sjt_use)
            endif
            set i = i + 1
        endloop
    elseif sjt_kind == 3 then
        loop
            exitwhen i >= sjt_n
            set now = GetUnitAbilityLevel(sjt_u[i], 'Binf') > 0 or GetUnitAbilityLevel(sjt_u[i], 'Bslo') > 0
            if sjt_seen[i] and not now then
                set sjt_more = sjt_more + " " + I2S(i) + at + "gone"
            endif
            set sjt_seen[i] = now
            set i = i + 1
        endloop
        if sjt_hl != 0.0 and GetWidgetLife(sjt_o) != sjt_hl then
            set sjt_more = sjt_more + " life" + at + I2S(R2I(GetWidgetLife(sjt_o)))
        endif
        set sjt_hl = GetWidgetLife(sjt_o)
    elseif sjt_kind == 10 then
        if sjt_step - sjt_use == 1 or sjt_step - sjt_use == 10 then
            set sjt_more = sjt_more + " order" + at + I2S(GetUnitCurrentOrder(sjt_h)) + " hero" + at + SJT_Offset(sjt_h)
        endif
    elseif sjt_kind == 9 then
        loop
            exitwhen i >= sjt_n
            if not sjt_seen[i] and GetWidgetLife(sjt_u[i]) < 0.5 then
                set sjt_seen[i] = true
                set sjt_more = sjt_more + " " + I2S(i) + "~" + I2S(R2I(TimerGetElapsed(sjt_clock) * 100.0 + 0.5)) + ":dead"
            endif
            set i = i + 1
        endloop
    endif
endfunction

function SJT_Building takes nothing returns boolean
    return IsUnitType(GetFilterUnit(), UNIT_TYPE_STRUCTURE)
endfunction

function SJT_Built takes nothing returns nothing
    local group g = CreateGroup()
    local unit b
    if not sjt_seen[0] then
        call GroupEnumUnitsInRange(g, sjt_px, sjt_py, 600.0, Condition(function SJT_Building))
        set b = FirstOfGroup(g)
        if b != null then
            set sjt_seen[0] = true
            set sjt_more = sjt_more + " built~" + I2S(sjt_step - sjt_use) + ":" + SJT_Offset(b) + " life=" + I2S(R2I(GetWidgetLife(b))) + " hero=" + SJT_Offset(sjt_h)
        endif
    endif
    call DestroyGroup(g)
endfunction

function SJT_Close takes nothing returns nothing
    local integer i = 0
    local string s = "PROBE " + I2S(sjt_scene) + " " + sjt_name + sjt_more
    if sjt_it != null then
        set s = s + " charges=" + I2S(GetItemCharges(sjt_it)) + " kept=" + SJT_B(UnitHasItem(sjt_h, sjt_it))
    endif
    call Preload(s)
    call Preload("PROBE " + I2S(sjt_scene) + " events " + sjt_log + "order=" + I2S(GetUnitCurrentOrder(sjt_h)) + " hero=" + SJT_Offset(sjt_h))
    if sjt_kind == 5 then
        loop
            exitwhen i >= sjt_n
            call Preload("PROBE " + I2S(sjt_scene) + " summoned " + I2S(i) + " " + SJT_Kind(GetUnitTypeId(sjt_u[i])) + " at " + SJT_Offset(sjt_u[i]) + " face=" + I2S(R2I(GetUnitFacing(sjt_u[i]) + 0.5)) + " buff=" + SJT_B(GetUnitAbilityLevel(sjt_u[i], 'BIsh') > 0) + SJT_B(GetUnitAbilityLevel(sjt_u[i], 'BOsf') > 0) + " summoned=" + SJT_B(IsUnitType(sjt_u[i], UNIT_TYPE_SUMMONED)) + " food=" + I2S(GetUnitFoodUsed(sjt_u[i])))
            set i = i + 1
        endloop
    endif
    if sjt_kind == 2 then
        set s = "PROBE " + I2S(sjt_scene) + " starts"
        loop
            exitwhen i >= sjt_n
            set s = s + " " + I2S(i) + ":" + I2S(R2I(sjt_ux[i] - sjt_x)) + "," + I2S(R2I(sjt_uy[i] - sjt_y))
            set i = i + 1
        endloop
        call Preload(s)
        set i = 0
        set s = "PROBE " + I2S(sjt_scene) + " ends"
        loop
            exitwhen i >= sjt_n
            set s = s + " " + I2S(i) + ":" + SJT_Offset(sjt_u[i])
            set i = i + 1
        endloop
        call Preload(s)
    endif
    if sjt_kind == 7 then
        call Preload("PROBE " + I2S(sjt_scene) + " owner=" + I2S(GetPlayerId(GetOwningPlayer(sjt_o))))
    endif
    if sjt_kind == 8 and sjt_o != null then
        call Preload("PROBE " + I2S(sjt_scene) + " target life=" + I2S(R2I(GetWidgetLife(sjt_o))))
    endif
endfunction

function SJT_Beat takes nothing returns nothing
    set sjt_step = sjt_step + 1
    if sjt_step == 1 then
        set sjt_scene = sjt_scene + 1
        if sjt_scene == 17 then
            call PauseTimer(sjt_t)
            call SJT_End()
            return
        endif
        set sjt_more = ""
        set sjt_log = ""
        set sjt_seen[0] = false
        call SJT_Open()
    elseif sjt_step == sjt_use then
        call SJT_Go()
    elseif sjt_step > sjt_use and sjt_step < sjt_till then
        call SJT_Look()
        if sjt_kind == 4 or sjt_kind == 6 then
            call SJT_Built()
        endif
    elseif sjt_step == sjt_till then
        set sjt_on = false
        call SJT_Close()
        call SJT_Sweep()
        set sjt_step = -3
    endif
endfunction

function SJT_Run takes nothing returns nothing
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    set sjt_casters = CreateGroup()
    call SetPlayerAlliance(Player(0), Player(2), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(2), Player(0), ALLIANCE_PASSIVE, true)
    call SJT_Listen(EVENT_PLAYER_UNIT_ISSUED_ORDER, function SJT_EvN, 0)
    call SJT_Listen(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function SJT_EvP, 0)
    call SJT_Listen(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function SJT_EvT, 0)
    call SJT_Listen(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function SJT_EvH, 0)
    call SJT_Listen(EVENT_PLAYER_UNIT_SPELL_CAST, function SJT_EvC, 0)
    call SJT_Listen(EVENT_PLAYER_UNIT_SPELL_EFFECT, function SJT_EvE, 0)
    call SJT_Listen(EVENT_PLAYER_UNIT_SPELL_FINISH, function SJT_EvF, 0)
    call SJT_Listen(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function SJT_EvD, 0)
    call SJT_Listen(EVENT_PLAYER_UNIT_USE_ITEM, function SJT_EvU, 0)
    call SJT_Listen(EVENT_PLAYER_UNIT_SUMMON, function SJT_Sum, 0)
    call SJT_Listen(EVENT_PLAYER_UNIT_SUMMON, function SJT_Sum, 1)
    set sjt_clock = CreateTimer()
    set sjt_t = CreateTimer()
    call TimerStart(sjt_t, 0.1, true, function SJT_Beat)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function SJT_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function SJT_Run)
endfunction

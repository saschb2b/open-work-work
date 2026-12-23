// PROBE (#3063, #3064): the stock items that do nothing here or take a use 1.29.2 refuses. One Paladin of Player 0 per
// scene on clear ground uses one item by script and everything is removed before the next scene.
//   steal   Wand of Mana Stealing on targets with other owners, kinds and amounts of mana: h=the user's, o=the target's
//   recall  Amulet of Recall at a point 1500 away: which units come, when and where to (from the Hero)
//   staff   Ancestral Staff: the summoned, and how long they live; beside it Feral Spirit
//   neut    Wand of Neutralization on units with and without a good or a bad spell on them, and who it jumps to
//   tiny    Tiny Great Hall and Tiny Blacksmith at 100, 300 and 600: the order, the place and the moment
//   lure, glove, tome   with enough mana
// Events: n p t orders, h c e f d the five spell events, u item used, s summon, each with hundredths of a second since the
// use. Rows with ~ give tenths of a second.
// Run: tools/oww.py parity stock-items --ensure --timeout 900 --stock MAP (a flat map)
//
// globals
//     integer sti_scene = -1
//     integer sti_step = 0
//     integer sti_last = 0
//     timer sti_t = null
//     timer sti_clock = null
//     unit sti_h = null
//     unit sti_o = null
//     item sti_it = null
//     string sti_name = ""
//     string sti_log = ""
//     string sti_more = ""
//     integer sti_kind = 0
//     integer sti_aim = 0
//     integer sti_use = 5
//     integer sti_till = 30
//     real sti_px = 0.0
//     real sti_py = 0.0
//     real sti_hm = 0.0
//     real sti_om = 0.0
//     real sti_hl = 0.0
//     real sti_x = 0.0
//     real sti_y = 0.0
//     boolean sti_on = false
//     unit array sti_u
//     real array sti_ux
//     real array sti_uy
//     boolean array sti_seen
//     integer array sti_code
//     integer sti_n = 0
//     group sti_casters = null
//     group sti_all = null
//     unit sti_summoned = null
// endglobals

function STI_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function STI_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function STI_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("stock-items.txt")
endfunction

function STI_Ev takes string s returns nothing
    if sti_on and GetTriggerUnit() == sti_h then
        set sti_log = sti_log + s + I2S(R2I(TimerGetElapsed(sti_clock) * 100.0 + 0.5)) + " "
    endif
endfunction

function STI_EvN takes nothing returns boolean
    call STI_Ev("n" + I2S(GetIssuedOrderId() - 852000) + "~")
    return false
endfunction

function STI_EvP takes nothing returns boolean
    call STI_Ev("p" + I2S(GetIssuedOrderId() - 852000) + "~")
    return false
endfunction

function STI_EvT takes nothing returns boolean
    call STI_Ev("t" + I2S(GetIssuedOrderId() - 852000) + "~")
    return false
endfunction

function STI_EvH takes nothing returns boolean
    call STI_Ev("h")
    return false
endfunction

function STI_EvC takes nothing returns boolean
    call STI_Ev("c")
    return false
endfunction

function STI_EvE takes nothing returns boolean
    call STI_Ev("e")
    return false
endfunction

function STI_EvF takes nothing returns boolean
    call STI_Ev("f")
    return false
endfunction

function STI_EvD takes nothing returns boolean
    call STI_Ev("d")
    return false
endfunction

function STI_EvU takes nothing returns boolean
    call STI_Ev("u")
    return false
endfunction

function STI_Sum takes nothing returns boolean
    local unit s = GetSummonedUnit()
    set sti_summoned = s
    if sti_on and GetSummoningUnit() == sti_h then
        set sti_log = sti_log + "s" + I2S(R2I(TimerGetElapsed(sti_clock) * 100.0 + 0.5)) + " "
        set sti_u[sti_n] = s
        set sti_n = sti_n + 1
    endif
    return false
endfunction

function STI_Listen takes playerunitevent e, code c, integer p returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(p), e, null)
    call TriggerAddCondition(t, Condition(c))
endfunction

function STI_Gone takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function STI_GoneItem takes nothing returns nothing
    call RemoveItem(GetEnumItem())
endfunction

function STI_Sweep takes nothing returns nothing
    local group g = CreateGroup()
    local rect r = Rect(-3000.0, -3000.0, 3000.0, 3000.0)
    call GroupEnumUnitsInRect(g, r, null)
    call ForGroup(g, function STI_Gone)
    call EnumItemsInRect(r, null, function STI_GoneItem)
    call RemoveRect(r)
    call DestroyGroup(g)
endfunction

function STI_Hero takes integer itemid, real mana, real life, real face returns nothing
    set sti_h = CreateUnit(Player(0), 'Hpal', sti_x, sti_y, face)
    call SetHeroLevel(sti_h, 5, false)
    call SetUnitState(sti_h, UNIT_STATE_LIFE, life)
    call SetUnitState(sti_h, UNIT_STATE_MANA, mana)
    call SetUnitAcquireRange(sti_h, 0.0)
    if itemid != 0 then
        set sti_it = UnitAddItemById(sti_h, itemid)
    endif
endfunction

function STI_Put takes integer p, integer id, real dx, real dy returns unit
    local unit u = CreateUnit(Player(p), id, sti_x + dx, sti_y + dy, 90.0)
    call SetUnitAcquireRange(u, 0.0)
    if p != 0 then
        call PauseUnit(u, true)
    endif
    return u
endfunction

function STI_Many takes integer p, integer id, real dx, real dy returns nothing
    set sti_u[sti_n] = STI_Put(p, id, dx, dy)
    set sti_ux[sti_n] = GetUnitX(sti_u[sti_n])
    set sti_uy[sti_n] = GetUnitY(sti_u[sti_n])
    set sti_seen[sti_n] = false
    set sti_n = sti_n + 1
endfunction

function STI_Steal takes string name, integer p, integer id, real dist, real mana, real own returns nothing
    set sti_name = "steal " + name
    set sti_kind = 1
    set sti_aim = 2
    call STI_Hero('woms', own, 300.0, 270.0)
    set sti_o = STI_Put(p, id, 0.0, 0.0 - dist)
    call SetUnitState(sti_o, UNIT_STATE_MANA, mana)
endfunction

function STI_Recall takes string name, real face returns nothing
    set sti_name = "recall " + name
    set sti_kind = 2
    set sti_aim = 1
    set sti_px = sti_x + 1500.0
    set sti_py = sti_y
    call STI_Hero('amrc', 100.0, 300.0, face)
endfunction

function STI_Buff takes integer p, unit target, integer abil, string order returns nothing
    local unit c = CreateUnit(Player(p), 'hsor', GetUnitX(target) + 200.0, GetUnitY(target) + 60.0, 180.0)
    call UnitAddAbility(c, abil)
    call SetUnitState(c, UNIT_STATE_MANA, 200.0)
    call SetUnitAcquireRange(c, 0.0)
    call IssueTargetOrder(c, order, target)
    call GroupAddUnit(sti_casters, c)
endfunction

function STI_Neut takes string name, integer p, integer good, integer bad returns nothing
    set sti_name = "neut " + name
    set sti_kind = 3
    set sti_aim = 2
    set sti_use = 30
    set sti_till = 60
    call STI_Hero('wneu', 100.0, 300.0, 270.0)
    if p < 0 then
        set sti_o = sti_h
    else
        set sti_o = STI_Put(p, 'hfoo', 0.0, -400.0)
    endif
    set sti_u[0] = sti_o
    set sti_n = 1
    if good == 1 then
        call STI_Buff(GetPlayerId(GetOwningPlayer(sti_o)), sti_o, 'ACif', "innerfire")
    endif
    if bad == 1 then
        call STI_Buff(1 - GetPlayerId(GetOwningPlayer(sti_o)), sti_o, 'ACsw', "slow")
    endif
endfunction

function STI_Chain takes integer p, real dx, real dy, integer good, integer bad returns nothing
    call STI_Many(p, 'hfoo', dx, dy)
    if good == 1 then
        call STI_Buff(p, sti_u[sti_n - 1], 'ACif', "innerfire")
    endif
    if bad == 1 then
        call STI_Buff(1 - p, sti_u[sti_n - 1], 'ACsw', "slow")
    endif
endfunction

function STI_Tiny takes string name, integer itemid, real dist returns nothing
    set sti_name = "tiny " + name + " " + I2S(R2I(dist))
    set sti_kind = 4
    set sti_aim = 1
    set sti_till = 45
    set sti_px = sti_x
    set sti_py = sti_y - dist
    call STI_Hero(itemid, 100.0, 300.0, 270.0)
endfunction

function STI_Open takes nothing returns nothing
    local integer k = sti_scene
    local integer i = 0
    local real r
    set sti_use = 5
    set sti_till = 30
    set sti_aim = 0
    set sti_o = null
    set sti_it = null
    set sti_n = 0
    set sti_summoned = null
    if k == 0 then
        call STI_Steal("own priest 200, user 20", 0, 'hmpr', 300.0, 200.0, 20.0)
    elseif k == 1 then
        call STI_Steal("enemy priest 200, user 20", 1, 'hmpr', 300.0, 200.0, 20.0)
    elseif k == 2 then
        call STI_Steal("creep priest 200, user 20", PLAYER_NEUTRAL_AGGRESSIVE, 'hmpr', 300.0, 200.0, 20.0)
    elseif k == 3 then
        call STI_Steal("passive priest 200, user 20", PLAYER_NEUTRAL_PASSIVE, 'hmpr', 300.0, 200.0, 20.0)
    elseif k == 4 then
        call STI_Steal("enemy priest 30, user 20", 1, 'hmpr', 300.0, 30.0, 20.0)
    elseif k == 5 then
        call STI_Steal("enemy priest 0, user 20", 1, 'hmpr', 300.0, 0.0, 20.0)
    elseif k == 6 then
        call STI_Steal("enemy hero 200, user 20", 1, 'Hamg', 300.0, 200.0, 20.0)
    elseif k == 7 then
        call STI_Steal("enemy spell breaker 200, user 20", 1, 'hspt', 300.0, 200.0, 20.0)
    elseif k == 8 then
        call STI_Steal("invulnerable enemy priest 200, user 20", 1, 'hmpr', 300.0, 200.0, 20.0)
        call SetUnitInvulnerable(sti_o, true)
    elseif k == 9 then
        call STI_Steal("own moon well 200, user 20", 0, 'emow', 300.0, 200.0, 20.0)
    elseif k == 10 then
        call STI_Steal("enemy priest 200, user full", 1, 'hmpr', 300.0, 200.0, 5000.0)
    elseif k == 11 then
        call STI_Steal("enemy priest 200, user lacks 20", 1, 'hmpr', 300.0, 200.0, 5000.0)
        call SetUnitState(sti_h, UNIT_STATE_MANA, GetUnitState(sti_h, UNIT_STATE_MAX_MANA) - 20.0)
    elseif k == 12 then
        call STI_Steal("enemy priest 900 away, user 20", 1, 'hmpr', 900.0, 200.0, 20.0)
    elseif k == 13 then
        call STI_Steal("own footman, user 20", 0, 'hfoo', 300.0, 0.0, 20.0)
    elseif k == 14 then
        call STI_Recall("kinds", 270.0)
        call STI_Many(0, 'hpea', 1400.0, 0.0)
        call STI_Many(0, 'hgry', 1500.0, 200.0)
        call STI_Many(0, 'hmtm', 1500.0, -200.0)
        call STI_Many(0, 'Hamg', 1700.0, 0.0)
        call STI_Many(0, 'oeye', 1500.0, 400.0)
        call STI_Many(1, 'hfoo', 1500.0, 80.0)
        call STI_Many(0, 'hhou', 1500.0, -512.0)
        call STI_Many(0, 'etrp', 1900.0, 200.0)
        call STI_Many(0, 'hfoo', 1700.0, 200.0)
        call SetUnitInvulnerable(sti_u[8], true)
        call STI_Many(0, 'hfoo', 1700.0, -200.0)
        call PauseUnit(sti_u[9], true)
        call STI_Many(2, 'hfoo', 1300.0, 200.0)
    elseif k == 15 then
        call STI_Recall("reach", 270.0)
        call STI_Many(0, 'hfoo', 1500.0 + 640.0, 0.0)
        call STI_Many(0, 'hfoo', 1500.0, 690.0)
        call STI_Many(0, 'hfoo', 1500.0 - 705.0, 0.0)
        call STI_Many(0, 'hfoo', 1500.0, -720.0)
        call STI_Many(0, 'hfoo', 1500.0 + 740.0, 0.0)
        call STI_Many(0, 'hfoo', 1500.0 - 740.0, 100.0)
        call STI_Many(0, 'hkni', 1500.0, 780.0)
    elseif k == 16 then
        call STI_Recall("fourteen", 270.0)
        loop
            exitwhen i > 13
            set r = I2R(ModuloInteger(i * 5, 14) + 1)
            call STI_Many(0, 'hfoo', 1500.0 + 48.0 * r * Cos(1.75 * r), 48.0 * r * Sin(1.75 * r))
            set i = i + 1
        endloop
    elseif k == 17 then
        call STI_Recall("nobody", 270.0)
    elseif k == 18 then
        call STI_Recall("two and an obstacle", 0.0)
        call STI_Many(0, 'hfoo', 1500.0 + 100.0, 0.0)
        call STI_Many(0, 'hkni', 1500.0, 300.0)
        call STI_Put(1, 'hfoo', 100.0, 0.0)
    elseif k == 19 then
        set sti_name = "staff south"
        set sti_kind = 5
        call STI_Hero('axas', 100.0, 300.0, 270.0)
    elseif k == 20 then
        set sti_name = "staff north-east"
        set sti_kind = 5
        call STI_Hero('axas', 100.0, 300.0, 45.0)
    elseif k == 21 then
        set sti_name = "feral spirit south"
        set sti_kind = 5
        set sti_aim = 3
        set sti_h = CreateUnit(Player(0), 'Ofar', sti_x, sti_y, 270.0)
        call SelectHeroSkill(sti_h, 'AOsf')
        call SetUnitState(sti_h, UNIT_STATE_MANA, 200.0)
    elseif k == 22 then
        call STI_Neut("own plain", 0, 0, 0)
    elseif k == 23 then
        call STI_Neut("own good", 0, 1, 0)
    elseif k == 24 then
        call STI_Neut("own bad", 0, 0, 1)
    elseif k == 25 then
        call STI_Neut("enemy plain", 1, 0, 0)
    elseif k == 26 then
        call STI_Neut("enemy good", 1, 1, 0)
    elseif k == 27 then
        call STI_Neut("enemy bad", 1, 0, 1)
    elseif k == 28 then
        call STI_Neut("self good", -1, 1, 0)
    elseif k == 29 then
        call STI_Neut("self bad", -1, 0, 1)
    elseif k == 30 then
        call STI_Neut("own both", 0, 1, 1)
    elseif k == 31 then
        call STI_Neut("chain", 1, 1, 0)
        call STI_Chain(1, 150.0, -400.0, 0, 0)
        call STI_Chain(1, 350.0, -400.0, 1, 0)
        call STI_Chain(0, 550.0, -400.0, 0, 1)
        call STI_Chain(0, 700.0, -400.0, 1, 0)
        call STI_Chain(1, 1000.0, -400.0, 0, 1)
        call STI_Chain(1, 1350.0, -400.0, 1, 0)
        call STI_Chain(1, 1800.0, -400.0, 1, 0)
        set sti_till = 75
    elseif k == 32 or k == 33 then
        set sti_use = 30
        set sti_till = 60
        set sti_kind = 3
        set sti_aim = 2
        if k == 32 then
            set sti_name = "neut enemy elemental"
        else
            set sti_name = "neut own elemental"
        endif
        call STI_Hero('wneu', 100.0, 300.0, 270.0)
        set sti_o = CreateUnit(Player(33 - k), 'Hamg', sti_x, sti_y - 500.0, 90.0)
        call SelectHeroSkill(sti_o, 'AHwe')
        call SetUnitState(sti_o, UNIT_STATE_MANA, 200.0)
        call IssueImmediateOrder(sti_o, "waterelemental")
        call GroupAddUnit(sti_casters, sti_o)
        set sti_o = null
    elseif k == 34 then
        call STI_Tiny("great hall", 'tgrh', 100.0)
    elseif k == 35 then
        call STI_Tiny("great hall", 'tgrh', 300.0)
    elseif k == 36 then
        call STI_Tiny("great hall", 'tgrh', 600.0)
    elseif k == 37 then
        call STI_Tiny("blacksmith", 'tbsm', 100.0)
    elseif k == 38 then
        call STI_Tiny("blacksmith", 'tbsm', 300.0)
    elseif k == 39 then
        call STI_Tiny("scout tower", 'tsct', 50.0)
    elseif k == 40 then
        set sti_name = "lure 300"
        set sti_kind = 6
        set sti_aim = 1
        set sti_px = sti_x
        set sti_py = sti_y - 300.0
        call STI_Hero('lure', 200.0, 300.0, 270.0)
    elseif k == 41 then
        set sti_name = "lure 74 mana"
        set sti_kind = 6
        set sti_aim = 1
        set sti_px = sti_x
        set sti_py = sti_y - 300.0
        call STI_Hero('lure', 74.0, 300.0, 270.0)
    elseif k == 42 then
        set sti_name = "lure 900"
        set sti_kind = 6
        set sti_aim = 1
        set sti_px = sti_x
        set sti_py = sti_y - 900.0
        call STI_Hero('lure', 200.0, 300.0, 270.0)
    elseif k == 43 then
        set sti_name = "glove on an elemental"
        set sti_use = 30
        set sti_till = 60
        set sti_kind = 7
        set sti_aim = 2
        call STI_Hero('gvsm', 200.0, 300.0, 270.0)
        set sti_o = CreateUnit(Player(1), 'Hamg', sti_x, sti_y - 500.0, 90.0)
        call SelectHeroSkill(sti_o, 'AHwe')
        call SetUnitState(sti_o, UNIT_STATE_MANA, 200.0)
        call IssueImmediateOrder(sti_o, "waterelemental")
        call GroupAddUnit(sti_casters, sti_o)
        set sti_o = null
    elseif k == 44 then
        set sti_name = "tome on own footman"
        set sti_kind = 8
        set sti_aim = 2
        call STI_Hero('tmsc', 200.0, 100.0, 270.0)
        set sti_o = STI_Put(0, 'hfoo', 0.0, -300.0)
    elseif k == 45 then
        set sti_name = "tome on own footman, whole hero"
        set sti_kind = 8
        set sti_aim = 2
        call STI_Hero('tmsc', 200.0, 5000.0, 270.0)
        set sti_o = STI_Put(0, 'hfoo', 0.0, -300.0)
    elseif k == 46 then
        set sti_name = "tome 49 mana"
        set sti_kind = 8
        set sti_aim = 2
        call STI_Hero('tmsc', 49.0, 100.0, 270.0)
        set sti_o = STI_Put(0, 'hfoo', 0.0, -300.0)
    elseif k == 47 then
        set sti_name = "penguin"
        set sti_kind = 8
        call STI_Hero('stpg', 100.0, 300.0, 270.0)
    elseif k == 48 then
        set sti_name = "staff life"
        set sti_kind = 9
        set sti_till = 640
        call STI_Hero('axas', 100.0, 300.0, 270.0)
    endif
endfunction

function STI_Marks takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= sti_n
        set sti_seen[i] = GetUnitAbilityLevel(sti_u[i], 'Binf') > 0 or GetUnitAbilityLevel(sti_u[i], 'Bslo') > 0
        if GetUnitAbilityLevel(sti_u[i], 'Binf') > 0 then
            set sti_more = sti_more + "g"
        endif
        if GetUnitAbilityLevel(sti_u[i], 'Bslo') > 0 then
            set sti_more = sti_more + "b"
        endif
        set sti_more = sti_more + "."
        set i = i + 1
    endloop
    set sti_hl = GetWidgetLife(sti_o)
endfunction

function STI_Kind takes integer id returns string
    if id == 'otbk' then
        return "otbk"
    elseif id == 'osw1' then
        return "osw1"
    endif
    return I2S(id)
endfunction

function STI_Mana takes unit u returns string
    return R2SW(GetUnitState(u, UNIT_STATE_MANA), 1, 1)
endfunction

function STI_Offset takes unit u returns string
    return I2S(R2I(GetUnitX(u) - sti_x)) + "," + I2S(R2I(GetUnitY(u) - sti_y))
endfunction

function STI_Go takes nothing returns nothing
    local boolean b = false
    call ForGroup(sti_casters, function STI_Gone)
    call GroupClear(sti_casters)
    if sti_o == null and (sti_kind == 3 or sti_kind == 7) then
        set sti_o = sti_summoned
        set sti_u[0] = sti_o
        set sti_n = 1
    endif
    set sti_hm = GetUnitState(sti_h, UNIT_STATE_MANA)
    set sti_om = GetUnitState(sti_o, UNIT_STATE_MANA)
    set sti_hl = GetUnitState(sti_h, UNIT_STATE_LIFE)
    if sti_kind == 3 then
        set sti_more = " had="
        call STI_Marks()
    endif
    set sti_log = ""
    set sti_on = true
    call TimerStart(sti_clock, 1000.0, false, null)
    if sti_aim == 0 then
        set b = UnitUseItem(sti_h, sti_it)
    elseif sti_aim == 1 then
        set b = UnitUseItemPoint(sti_h, sti_it, sti_px, sti_py)
    elseif sti_aim == 2 then
        set b = UnitUseItemTarget(sti_h, sti_it, sti_o)
    else
        set b = IssueImmediateOrder(sti_h, "spiritwolf")
    endif
    set sti_more = sti_more + " ret=" + STI_B(b)
    if sti_kind == 1 or sti_kind == 8 then
        set sti_more = sti_more + " h=" + R2SW(sti_hm, 1, 1) + ">" + STI_Mana(sti_h) + " o=" + R2SW(sti_om, 1, 1) + ">" + STI_Mana(sti_o)
    endif
endfunction

function STI_Look takes nothing returns nothing
    local integer i = 0
    local string at = "~" + I2S(sti_step - sti_use) + ":"
    local boolean now
    if sti_kind == 1 or sti_kind == 6 or sti_kind == 7 or sti_kind == 8 then
        if GetUnitState(sti_h, UNIT_STATE_MANA) - sti_hm > 2.0 or GetUnitState(sti_h, UNIT_STATE_MANA) - sti_hm < -2.0 then
            set sti_more = sti_more + " h" + at + STI_Mana(sti_h)
        endif
        if sti_o != null and (GetUnitState(sti_o, UNIT_STATE_MANA) - sti_om > 2.0 or GetUnitState(sti_o, UNIT_STATE_MANA) - sti_om < -2.0) then
            set sti_more = sti_more + " o" + at + STI_Mana(sti_o)
        endif
        if GetUnitState(sti_h, UNIT_STATE_LIFE) - sti_hl > 5.0 or GetUnitState(sti_h, UNIT_STATE_LIFE) - sti_hl < -5.0 then
            set sti_more = sti_more + " life" + at + I2S(R2I(GetUnitState(sti_h, UNIT_STATE_LIFE)))
            set sti_hl = GetUnitState(sti_h, UNIT_STATE_LIFE)
        endif
        set sti_hm = GetUnitState(sti_h, UNIT_STATE_MANA)
        set sti_om = GetUnitState(sti_o, UNIT_STATE_MANA)
    elseif sti_kind == 2 then
        loop
            exitwhen i >= sti_n
            if not sti_seen[i] and (GetUnitX(sti_u[i]) - sti_ux[i] > 200.0 or GetUnitX(sti_u[i]) - sti_ux[i] < -200.0) then
                set sti_seen[i] = true
                set sti_more = sti_more + " " + I2S(i) + "~" + I2S(sti_step - sti_use)
            endif
            set i = i + 1
        endloop
    elseif sti_kind == 3 then
        loop
            exitwhen i >= sti_n
            set now = GetUnitAbilityLevel(sti_u[i], 'Binf') > 0 or GetUnitAbilityLevel(sti_u[i], 'Bslo') > 0
            if sti_seen[i] and not now then
                set sti_more = sti_more + " " + I2S(i) + at + "gone"
            endif
            set sti_seen[i] = now
            set i = i + 1
        endloop
        if sti_hl != 0.0 and GetWidgetLife(sti_o) != sti_hl then
            set sti_more = sti_more + " life" + at + I2S(R2I(GetWidgetLife(sti_o)))
        endif
        set sti_hl = GetWidgetLife(sti_o)
    elseif sti_kind == 9 then
        loop
            exitwhen i >= sti_n
            if not sti_seen[i] and GetWidgetLife(sti_u[i]) < 0.5 then
                set sti_seen[i] = true
                set sti_more = sti_more + " " + I2S(i) + "~" + I2S(R2I(TimerGetElapsed(sti_clock) * 100.0 + 0.5)) + ":dead"
            endif
            set i = i + 1
        endloop
    endif
endfunction

function STI_Building takes nothing returns boolean
    return IsUnitType(GetFilterUnit(), UNIT_TYPE_STRUCTURE)
endfunction

function STI_Built takes nothing returns nothing
    local group g = CreateGroup()
    local unit b
    if not sti_seen[0] then
        call GroupEnumUnitsInRange(g, sti_px, sti_py, 600.0, Condition(function STI_Building))
        set b = FirstOfGroup(g)
        if b != null then
            set sti_seen[0] = true
            set sti_more = sti_more + " built~" + I2S(sti_step - sti_use) + ":" + STI_Offset(b) + " life=" + I2S(R2I(GetWidgetLife(b))) + " hero=" + STI_Offset(sti_h)
        endif
    endif
    call DestroyGroup(g)
endfunction

function STI_Close takes nothing returns nothing
    local integer i = 0
    local string s = "PROBE " + I2S(sti_scene) + " " + sti_name + sti_more
    if sti_it != null then
        set s = s + " charges=" + I2S(GetItemCharges(sti_it)) + " kept=" + STI_B(UnitHasItem(sti_h, sti_it))
    endif
    call Preload(s)
    call Preload("PROBE " + I2S(sti_scene) + " events " + sti_log + "order=" + I2S(GetUnitCurrentOrder(sti_h)) + " hero=" + STI_Offset(sti_h))
    if sti_kind == 5 then
        loop
            exitwhen i >= sti_n
            call Preload("PROBE " + I2S(sti_scene) + " summoned " + I2S(i) + " " + STI_Kind(GetUnitTypeId(sti_u[i])) + " at " + STI_Offset(sti_u[i]) + " face=" + I2S(R2I(GetUnitFacing(sti_u[i]) + 0.5)) + " buff=" + STI_B(GetUnitAbilityLevel(sti_u[i], 'BIsh') > 0) + STI_B(GetUnitAbilityLevel(sti_u[i], 'BOsf') > 0) + " summoned=" + STI_B(IsUnitType(sti_u[i], UNIT_TYPE_SUMMONED)) + " food=" + I2S(GetUnitFoodUsed(sti_u[i])))
            set i = i + 1
        endloop
    endif
    if sti_kind == 2 then
        set s = "PROBE " + I2S(sti_scene) + " starts"
        loop
            exitwhen i >= sti_n
            set s = s + " " + I2S(i) + ":" + I2S(R2I(sti_ux[i] - sti_x)) + "," + I2S(R2I(sti_uy[i] - sti_y))
            set i = i + 1
        endloop
        call Preload(s)
        set i = 0
        set s = "PROBE " + I2S(sti_scene) + " ends"
        loop
            exitwhen i >= sti_n
            set s = s + " " + I2S(i) + ":" + STI_Offset(sti_u[i])
            set i = i + 1
        endloop
        call Preload(s)
    endif
    if sti_kind == 7 then
        call Preload("PROBE " + I2S(sti_scene) + " owner=" + I2S(GetPlayerId(GetOwningPlayer(sti_o))))
    endif
    if sti_kind == 8 and sti_o != null then
        call Preload("PROBE " + I2S(sti_scene) + " target life=" + I2S(R2I(GetWidgetLife(sti_o))))
    endif
endfunction

function STI_Beat takes nothing returns nothing
    set sti_step = sti_step + 1
    if sti_step == 1 then
        set sti_scene = sti_scene + 1
        if sti_scene == 49 then
            call PauseTimer(sti_t)
            call STI_End()
            return
        endif
        set sti_more = ""
        set sti_log = ""
        set sti_seen[0] = false
        call STI_Open()
    elseif sti_step == sti_use then
        call STI_Go()
    elseif sti_step > sti_use and sti_step < sti_till then
        call STI_Look()
        if sti_kind == 4 or sti_kind == 6 then
            call STI_Built()
        endif
    elseif sti_step == sti_till then
        set sti_on = false
        call STI_Close()
        call STI_Sweep()
        set sti_step = -3
    endif
endfunction

function STI_Run takes nothing returns nothing
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    set sti_casters = CreateGroup()
    call SetPlayerAlliance(Player(0), Player(2), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(2), Player(0), ALLIANCE_PASSIVE, true)
    call STI_Listen(EVENT_PLAYER_UNIT_ISSUED_ORDER, function STI_EvN, 0)
    call STI_Listen(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function STI_EvP, 0)
    call STI_Listen(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function STI_EvT, 0)
    call STI_Listen(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function STI_EvH, 0)
    call STI_Listen(EVENT_PLAYER_UNIT_SPELL_CAST, function STI_EvC, 0)
    call STI_Listen(EVENT_PLAYER_UNIT_SPELL_EFFECT, function STI_EvE, 0)
    call STI_Listen(EVENT_PLAYER_UNIT_SPELL_FINISH, function STI_EvF, 0)
    call STI_Listen(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function STI_EvD, 0)
    call STI_Listen(EVENT_PLAYER_UNIT_USE_ITEM, function STI_EvU, 0)
    call STI_Listen(EVENT_PLAYER_UNIT_SUMMON, function STI_Sum, 0)
    call STI_Listen(EVENT_PLAYER_UNIT_SUMMON, function STI_Sum, 1)
    set sti_clock = CreateTimer()
    set sti_t = CreateTimer()
    call TimerStart(sti_t, 0.1, true, function STI_Beat)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function STI_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function STI_Run)
endfunction

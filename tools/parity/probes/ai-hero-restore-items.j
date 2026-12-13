// Retail 1.29.2 probe (issue #580): when a computer Hero uses a restore item (docs/games/warcraft-3/player-ai.md,
// "Heroes Use Their Items"). Splice into a copy of (2)PlunderIsle.w3m's war3map.j as ai-hero-items.j says: these
// globals after the last gg_trg_ global, the functions before main, main calls Probe_Start() instead of
// InitCustomTriggers()/RunInitializationTriggers(), and Player(1) becomes a Human computer (RACE_PREF_HUMAN,
// MAP_CONTROL_COMPUTER in config and in its slot). Pack it with the map's other files (mpqtool pack) and run
// `python3 tools/oww.py retail MAP --result ri2.txt --timeout 960`. Results: build/retail/ri2.txt. The Probe_Plan below
// is run 2 (ri2); run 1 (ri1) swept Mountain Kings only: in a fight Potions of Healing, Greater Healing, Mana,
// Greater Mana and Restoration; quiet Scroll of Healing, Potion of Healing at 15%, Potion of Mana at 5%, Healing Salve,
// Clarity, Scroll of Regeneration, Scroll of Restoration and Healing Wards; Scroll of Healing, Healing Wards and Scroll
// of Restoration in a fight. ri2.txt is written once, at the end (the retail command stops at the first result file that
// holds still); ri2cp.txt, a copy written each minute, can be read in the run's Wine prefix while it plays.
//
// globals
//    timer probe_clock = null
//    string array probe_lines
//    integer probe_n = 0
//    string probe_file = "ri2.txt"
//    string probe_final = "ri2.txt"
//    real probe_finish = 0.0
//    integer probe_count = 0
//    unit array probe_h
//    unit array probe_foe
//    integer array probe_item
//    integer array probe_kind
//    real array probe_start
//    real array probe_end
//    real array probe_x
//    real array probe_y
//    real array probe_top
//    real array probe_dec
//    real array probe_low
//    real array probe_dt
//    boolean array probe_done
//    boolean array probe_made
//    boolean array probe_fight
//    string array probe_name
//    integer array probe_type
//    integer array probe_skill
//    integer array probe_gn
//    real array probe_glvl
//    unit array probe_g
// endglobals

//===========================================================================
// PROBE (issue #580 part 2): when a computer player's Hero uses a restore item. Mountain Kings (700 life, 225 mana)
// of Player 2, a Human computer with the melee AI, are made by the script, each with one item. Each has its life
// (kind 0) or mana (kind 1) set every second to a level that falls by `dec` every `dt` seconds from `top` to `low`,
// until it uses the item. A "fight" Hero has a Peasant of Player 1 with 20000 life attacking it. Logs every use
// with the commanded level, and each Hero's life, mana, enemies within 800, place and order every 2 s.
//===========================================================================
function Probe_Flush takes nothing returns nothing
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i >= probe_n
        call Preload(probe_lines[i])
        set i = i + 1
    endloop
    call PreloadGenEnd(probe_file)
endfunction

function Probe_Log takes string s returns nothing
    if probe_n < 7900 then
        set probe_lines[probe_n] = "PR t=" + R2S(TimerGetElapsed(probe_clock)) + " " + s
        set probe_n = probe_n + 1
    endif
endfunction

function Probe_IsFoe takes nothing returns boolean
    return IsUnitEnemy(GetFilterUnit(), Player(1)) and GetWidgetLife(GetFilterUnit()) > 0.405
endfunction

function Probe_Foes takes unit h returns integer
    local group g = CreateGroup()
    local integer n = 0
    local unit u
    call GroupEnumUnitsInRange(g, GetUnitX(h), GetUnitY(h), 800.0, Condition(function Probe_IsFoe))
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        set n = n + 1
        call GroupRemoveUnit(g, u)
    endloop
    call DestroyGroup(g)
    return n
endfunction

function Probe_State takes integer i returns string
    local unit h = probe_h[i]
    return probe_name[i] + " life=" + I2S(R2I(GetWidgetLife(h))) + " mana=" + I2S(R2I(GetUnitState(h, UNIT_STATE_MANA))) + " foes=" + I2S(Probe_Foes(h)) + " x=" + I2S(R2I(GetUnitX(h))) + " y=" + I2S(R2I(GetUnitY(h))) + " ord=" + OrderId2String(GetUnitCurrentOrder(h))
endfunction

function Probe_Level takes integer i returns real
    local real t = TimerGetElapsed(probe_clock) - probe_start[i]
    local real v = probe_top[i] - probe_dec[i] * I2R(R2I(t / probe_dt[i]))
    if v < probe_low[i] then
        return probe_low[i]
    endif
    return v
endfunction

function Probe_Index takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= probe_count
        if probe_h[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function Probe_Use takes nothing returns nothing
    local integer i = Probe_Index(GetTriggerUnit())
    if i >= 0 then
        call Probe_Log("use " + GetItemName(GetManipulatedItem()) + " lvl=" + R2S(Probe_Level(i)) + " " + Probe_State(i))
        set probe_done[i] = probe_done[i] or GetItemTypeId(GetManipulatedItem()) == probe_item[i]
    else
        call Probe_Log("use other " + GetUnitName(GetTriggerUnit()) + " " + GetItemName(GetManipulatedItem()))
    endif
endfunction

function Probe_Spawn takes integer i returns nothing
    local unit h = CreateUnit(Player(1), probe_type[i], probe_x[i], probe_y[i], 270.0)
    local integer k = 0
    set probe_h[i] = h
    set probe_made[i] = true
    call UnitAddItemById(h, probe_item[i])
    if probe_skill[i] != 0 then
        call SelectHeroSkill(h, probe_skill[i])
    endif
    loop
        exitwhen k >= probe_gn[i]
        set probe_g[i * 4 + k] = CreateUnit(Player(1), 'hfoo', probe_x[i] - 100.0, probe_y[i] + 80.0 * I2R(k - 1), 270.0)
        set k = k + 1
    endloop
    if probe_fight[i] then
        set probe_foe[i] = CreateUnit(Player(0), 'hpea', probe_x[i] + 120.0, probe_y[i], 180.0)
        call BlzSetUnitMaxHP(probe_foe[i], 20000)
        call SetWidgetLife(probe_foe[i], 20000.0)
        call IssueTargetOrder(probe_foe[i], "attack", h)
    endif
    call Probe_Log("made " + Probe_State(i))
endfunction

// The scene's Footmen: their life follows the sweep (probe_glvl < 0) or stays at probe_glvl.
function Probe_Group takes integer i, real lvl returns nothing
    local integer k = 0
    local unit u
    loop
        exitwhen k >= probe_gn[i]
        set u = probe_g[i * 4 + k]
        if probe_glvl[i] >= 0.0 then
            call SetWidgetLife(u, GetUnitState(u, UNIT_STATE_MAX_LIFE) * probe_glvl[i])
        else
            call SetWidgetLife(u, GetUnitState(u, UNIT_STATE_MAX_LIFE) * lvl)
        endif
        set k = k + 1
    endloop
endfunction

// Takes the scene's items and Footmen away, so no other Hero picks the items up.
function Probe_Clear takes integer i returns nothing
    local integer k = 0
    loop
        exitwhen k >= 6
        call RemoveItem(UnitItemInSlot(probe_h[i], k))
        set k = k + 1
    endloop
    set k = 0
    loop
        exitwhen k >= probe_gn[i]
        call RemoveUnit(probe_g[i * 4 + k])
        set k = k + 1
    endloop
endfunction

function Probe_Tick takes nothing returns nothing
    local integer i = 0
    local real now = TimerGetElapsed(probe_clock)
    local unit h
    loop
        exitwhen i >= probe_count
        if not probe_made[i] and now >= probe_start[i] - 1.0 then
            call Probe_Spawn(i)
        endif
        set h = probe_h[i]
        if h != null and now >= probe_start[i] and now < probe_end[i] and not probe_done[i] then
            if probe_kind[i] == 0 then
                call SetWidgetLife(h, GetUnitState(h, UNIT_STATE_MAX_LIFE) * Probe_Level(i))
            else
                call SetUnitState(h, UNIT_STATE_MANA, GetUnitState(h, UNIT_STATE_MAX_MANA) * Probe_Level(i))
            endif
            call Probe_Group(i, Probe_Level(i))
        endif
        if h != null and now >= probe_end[i] then
            if probe_done[i] then
                call Probe_Log("end used " + Probe_State(i))
            else
                call Probe_Log("end kept " + Probe_State(i))
            endif
            call Probe_Clear(i)
            call RemoveUnit(h)
            if probe_foe[i] != null then
                call RemoveUnit(probe_foe[i])
            endif
            set probe_h[i] = null
        endif
        set i = i + 1
    endloop
    if now >= probe_finish then
        call Probe_Log("done")
        call Probe_Flush()
        call PauseTimer(GetExpiredTimer())
    elseif R2I(now) == (R2I(now) / 60) * 60 then
        set probe_file = "ri2cp.txt"
        call Probe_Flush()
        set probe_file = probe_final
    endif
endfunction

function Probe_Sample takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= probe_count
        if probe_h[i] != null and TimerGetElapsed(probe_clock) >= probe_start[i] then
            call Probe_Log("s " + Probe_State(i) + " lvl=" + R2S(Probe_Level(i)))
        endif
        set i = i + 1
    endloop
endfunction

// Hero `name` made 1 s before `start` at (dx, dy) from Player 2's start location with item `it`, its life (kind 0)
// or mana (kind 1) swept from `top` down by `dec` every `dt` s to `low`; removed at `stop`.
function Probe_Add takes string name, real start, real stop, real dx, real dy, integer it, integer kind, real top, real dec, real dt, real low, boolean fight returns nothing
    local integer i = probe_count
    local location home = GetStartLocationLoc(GetPlayerStartLocation(Player(1)))
    set probe_count = probe_count + 1
    set probe_name[i] = name
    set probe_start[i] = start
    set probe_end[i] = stop
    set probe_x[i] = GetLocationX(home) + dx
    set probe_y[i] = GetLocationY(home) + dy
    set probe_item[i] = it
    set probe_kind[i] = kind
    set probe_top[i] = top
    set probe_dec[i] = dec
    set probe_dt[i] = dt
    set probe_low[i] = low
    set probe_fight[i] = fight
    set probe_done[i] = false
    set probe_made[i] = false
    set probe_h[i] = null
    set probe_foe[i] = null
    set probe_type[i] = 'Hmkg'
    set probe_skill[i] = 0
    set probe_gn[i] = 0
    set probe_glvl[i] = -1.0
    call RemoveLocation(home)
endfunction

// The last scene added: its Hero type, a skill it learns, and n Footmen of its side beside it.
function Probe_Hero takes integer type_id, integer skill returns nothing
    set probe_type[probe_count - 1] = type_id
    set probe_skill[probe_count - 1] = skill
endfunction

function Probe_Friends takes integer n, real lvl returns nothing
    set probe_gn[probe_count - 1] = n
    set probe_glvl[probe_count - 1] = lvl
endfunction

function Probe_Plan takes nothing returns nothing
    // 1, fight, one-target: an Archmage (450 life, 285 mana) against the Mountain King's (700, 225) numbers; a
    // Paladin with Holy Light and a wounded Footman, its mana falling.
    call Probe_Add("f-phea-am", 10.0, 80.0, -500.0, -500.0, 'phea', 0, 0.95, 0.05, 4.0, 0.10, true)
    call Probe_Hero('Hamg', 0)
    call Probe_Add("f-pres-am", 10.0, 80.0, 500.0, -500.0, 'pres', 0, 0.40, 0.025, 4.0, 0.05, true)
    call Probe_Hero('Hamg', 0)
    call Probe_Add("f-pres-mk", 10.0, 80.0, -500.0, 500.0, 'pres', 0, 0.30, 0.025, 4.0, 0.05, true)
    call Probe_Add("f-pman-plw", 10.0, 80.0, 500.0, 500.0, 'pman', 1, 0.95, 0.05, 4.0, 0.05, true)
    call Probe_Hero('Hpal', 'AHhb')
    call Probe_Friends(1, 0.30)
    // 2: quiet one-target, and a Paladin in a fight with no wounded friend.
    call Probe_Add("q-pclr-am", 90.0, 160.0, -600.0, 400.0, 'pclr', 1, 0.95, 0.05, 4.0, 0.05, false)
    call Probe_Hero('Hamg', 0)
    call Probe_Add("q-hslv-am", 90.0, 160.0, 600.0, 400.0, 'hslv', 0, 1.00, 0.01, 4.0, 0.85, false)
    call Probe_Hero('Hamg', 0)
    call Probe_Add("q-pman-plw", 90.0, 160.0, 0.0, 900.0, 'pman', 1, 0.95, 0.05, 4.0, 0.05, false)
    call Probe_Hero('Hpal', 'AHhb')
    call Probe_Friends(1, 0.30)
    call Probe_Add("f-pman-pl", 90.0, 160.0, 0.0, -900.0, 'pman', 1, 0.95, 0.05, 4.0, 0.05, true)
    call Probe_Hero('Hpal', 'AHhb')
    // 3-6: area items with three Footmen whose life falls with the Hero's.
    call Probe_Add("q-sreg-grp", 170.0, 250.0, 0.0, -400.0, 'sreg', 0, 0.95, 0.05, 4.0, 0.10, false)
    call Probe_Friends(3, -1.0)
    call Probe_Add("q-whwd-grp", 260.0, 340.0, 0.0, -400.0, 'whwd', 0, 0.95, 0.05, 4.0, 0.10, false)
    call Probe_Friends(3, -1.0)
    call Probe_Add("f-whwd-grp", 350.0, 430.0, 0.0, -400.0, 'whwd', 0, 0.95, 0.05, 4.0, 0.10, true)
    call Probe_Friends(3, -1.0)
    call Probe_Add("q-shea-grp", 440.0, 520.0, 0.0, -400.0, 'shea', 0, 0.95, 0.05, 4.0, 0.10, false)
    call Probe_Friends(3, -1.0)
    // 7-9: Scrolls of Restoration and Mana by the Hero's mana, its life full.
    call Probe_Add("f-sres-mana", 530.0, 610.0, 0.0, -400.0, 'sres', 1, 0.95, 0.05, 4.0, 0.05, true)
    call Probe_Add("q-sres-mana", 620.0, 700.0, -700.0, 0.0, 'sres', 1, 0.95, 0.05, 4.0, 0.05, false)
    call Probe_Add("q-sman", 620.0, 700.0, 700.0, 0.0, 'sman', 1, 0.95, 0.05, 4.0, 0.05, false)
    call Probe_Add("f-sman", 710.0, 790.0, 0.0, -400.0, 'sman', 1, 0.95, 0.05, 4.0, 0.05, true)
    set probe_finish = 795.0
endfunction

function Probe_Event takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 100000.0, false, null)
    call MeleeStartingVisibility()
    call MeleeStartingHeroLimit()
    call MeleeGrantHeroItems()
    call MeleeStartingResources()
    call MeleeClearExcessUnits()
    call MeleeStartingUnits()
    call MeleeStartingAI()
    call Probe_Plan()
    call Probe_Log("init")
    call Probe_Event(Player(1), EVENT_PLAYER_UNIT_USE_ITEM, function Probe_Use)
    call TimerStart(CreateTimer(), 1.0, true, function Probe_Tick)
    call TimerStart(CreateTimer(), 2.0, true, function Probe_Sample)
endfunction

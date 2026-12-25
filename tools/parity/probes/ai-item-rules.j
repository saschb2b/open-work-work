// When a computer's Hero uses what it carries and what it buys (#1651, #1652, #1653, #1575;
// docs/games/warcraft-3/ai-item-rules.md). One room per rule on a flat map whose Player 1 is a computer that runs an idle melee
// script (ai-item-rules.ai, which lets Heroes flee, groups flee and Heroes buy). In each room a Hero of the computer carries one
// item. Row `use ROOM` lists the uses and purchases of the room's units, row `time ROOM` when they came, in seconds since the
// round began. A computer gives one order at a target a second, so each item that takes a target has a round of its own.
// Run: tools/oww.py parity ai-item-rules --ensure --timeout 400 --stock MAP
// --import Scripts/ai-item-rules.ai=tools/parity/probes/ai-item-rules.ai
// (a flat map of 64 tiles whose Player 1 is a computer)
//
// globals
//     timer air_clock = null
//     trigger air_used = null
//     unit array air_h
//     unit array air_g
//     unit array air_shop
//     real array air_hold
//     real array air_in
//     real array air_out
//     real array air_again
//     real array air_late
//     string array air_name
//     string array air_what
//     string array air_when
//     integer air_n = 0
//     integer air_round = 0
//     integer air_wide = 4
//     real air_step = 1600.0
//     real air_left = -2400.0
//     real air_x = 0.0
//     real air_y = 0.0
// endglobals

function AIR_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function AIR_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function AIR_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("ai-item-rules.txt")
endfunction

function AIR_Id takes integer id returns string
    local string all = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
    local string s = ""
    local integer i = 0
    local integer c
    loop
        exitwhen i >= 4
        set c = ModuloInteger(id, 256)
        set id = id / 256
        if c >= 97 then
            set s = SubString(all, c - 71, c - 70) + s
        elseif c >= 65 then
            set s = SubString(all, c - 65, c - 64) + s
        else
            set s = SubString(all, c + 4, c + 5) + s
        endif
        set i = i + 1
    endloop
    return s
endfunction

function AIR_Note takes unit u, string s returns nothing
    local integer i = 0
    loop
        exitwhen i >= air_n
        if (u == air_h[i] or u == air_g[i]) and u != null then
            if u == air_g[i] then
                set s = "second:" + s
            endif
            set air_what[i] = air_what[i] + " " + s
            set air_when[i] = air_when[i] + " " + s + "air_" + R2S(TimerGetElapsed(air_clock))
        endif
        set i = i + 1
    endloop
endfunction

function AIR_Used takes nothing returns nothing
    call AIR_Note(GetTriggerUnit(), AIR_Id(GetItemTypeId(GetManipulatedItem())))
endfunction

function AIR_Sold takes nothing returns nothing
    call AIR_Note(GetBuyingUnit(), "buys-" + AIR_Id(GetItemTypeId(GetSoldItem())))
endfunction

function AIR_Put takes player p, integer id, real dx, real dy, string how returns unit
    local unit u = CreateUnit(p, id, air_x + dx, air_y + dy, 180.0)
    if how == "paused" then
        call PauseUnit(u, true)
    endif
    return u
endfunction

function AIR_Open takes string name, integer id, integer item_id returns nothing
    set air_name[air_n] = name
    set air_what[air_n] = ""
    set air_when[air_n] = ""
    set air_hold[air_n] = 0.0
    set air_in[air_n] = 0.0
    set air_out[air_n] = 0.0
    set air_again[air_n] = 0.0
    set air_late[air_n] = 0.0
    set air_g[air_n] = null
    set air_shop[air_n] = null
    set air_x = air_left + air_step * ModuloInteger(air_n, air_wide)
    set air_y = -2400.0 + 1600.0 * (air_n / air_wide)
    set air_h[air_n] = CreateUnit(Player(1), id, air_x, air_y, 0.0)
    if item_id != 0 then
        call UnitAddItemById(air_h[air_n], item_id)
    endif
    set air_n = air_n + 1
endfunction

function AIR_Attacks takes integer id, real dx, real dy, unit victim returns unit
    local unit u = AIR_Put(Player(0), id, dx, dy, "")
    call IssueTargetOrder(u, "attack", victim)
    return u
endfunction

function AIR_Friend takes integer id, real dx, real dy, real life returns unit
    local unit u = AIR_Put(Player(1), id, dx, dy, "")
    if life > 0.0 then
        call SetUnitState(u, UNIT_STATE_LIFE, life)
    endif
    return u
endfunction

function AIR_Pair takes real dy returns nothing
    local unit u = AIR_Friend('hfoo', 200.0, dy, 0.0)
    local unit v = AIR_Put(Player(0), 'hfoo', 290.0, dy, "")
    call IssueTargetOrder(u, "attack", v)
    call IssueTargetOrder(v, "attack", u)
endfunction

function AIR_First takes nothing returns nothing
    local unit u
    call AIR_Open("guard-alone", 'Hpal', 'spro')
    call AIR_Attacks('hfoo', 100.0, 0.0, air_h[air_n - 1])
    call AIR_Open("guard-friend", 'Hpal', 'spro')
    call AIR_Attacks('hfoo', 300.0, 0.0, AIR_Friend('hfoo', 200.0, 0.0, 0.0))
    call AIR_Open("beast-two", 'Hpal', 'sror')
    call AIR_Attacks('hfoo', 0.0, 100.0, air_h[air_n - 1])
    call AIR_Pair(0.0)
    call AIR_Open("beast-three", 'Hpal', 'sror')
    call AIR_Attacks('hfoo', 0.0, 100.0, air_h[air_n - 1])
    call AIR_Pair(0.0)
    call AIR_Pair(-150.0)
    call AIR_Open("magic-level-three", 'Hpal', 'pams')
    set u = AIR_Attacks('Hamg', 300.0, 0.0, air_h[air_n - 1])
    call SetHeroLevel(u, 3, false)
    call AIR_Open("magic-level-two", 'Hpal', 'pams')
    set u = AIR_Attacks('Hamg', 300.0, 0.0, air_h[air_n - 1])
    call SetHeroLevel(u, 2, false)
    call AIR_Open("speed-knight", 'Hpal', 'pspd')
    call AIR_Attacks('hkni', 100.0, 0.0, air_h[air_n - 1])
    call AIR_Open("speed-footman", 'Hpal', 'pspd')
    call AIR_Attacks('hfoo', 100.0, 0.0, air_h[air_n - 1])
    call AIR_Open("no-item-rule", 'Hpal', 'gemt')
    call UnitAddItemById(air_h[air_n - 1], 'dust')
    call UnitAddItemById(air_h[air_n - 1], 'wswd')
    call UnitAddItemById(air_h[air_n - 1], 'pman')
    call SetUnitState(air_h[air_n - 1], UNIT_STATE_MANA, 0.0)
    call AIR_Attacks('hfoo', 100.0, 0.0, air_h[air_n - 1])
endfunction

function AIR_Second takes nothing returns nothing
    local unit u
    call AIR_Open("clarity-enemy-near", 'Hpal', 'plcl')
    call SetUnitState(air_h[air_n - 1], UNIT_STATE_MANA, 0.0)
    call AIR_Put(Player(0), 'hfoo', 450.0, 0.0, "paused")
    call AIR_Open("scroll-enemy-near", 'Hpal', 'sreg')
    call AIR_Friend('hkni', -200.0, 0.0, 300.0)
    call AIR_Friend('hkni', -200.0, 150.0, 300.0)
    call AIR_Friend('hkni', -200.0, -150.0, 300.0)
    call AIR_Put(Player(0), 'hfoo', 450.0, 0.0, "paused")
    call AIR_Open("ward-enemy-first", 'Hpal', 'whwd')
    call AIR_Friend('hfoo', 200.0, 0.0, 200.0)
    call AIR_Put(Player(0), 'hfoo', -100.0, 0.0, "paused")
    call AIR_Open("ward-friend-first", 'Hpal', 'whwd')
    call AIR_Friend('hfoo', -200.0, 0.0, 200.0)
    call AIR_Put(Player(0), 'hfoo', 100.0, 0.0, "paused")
    call AIR_Open("ward-no-enemy", 'Hpal', 'whwd')
    call AIR_Friend('hfoo', -200.0, 0.0, 200.0)
    call AIR_Open("book-friend-three", 'Hpal', 'fgsk')
    set u = AIR_Friend('hkni', 550.0, 0.0, 0.0)
    call AIR_Attacks('hfoo', 640.0, 0.0, u)
    call AIR_Attacks('hfoo', 550.0, 90.0, u)
    call AIR_Attacks('hfoo', 550.0, -90.0, u)
    call AIR_Open("book-friend-two", 'Hpal', 'fgsk')
    set u = AIR_Friend('hkni', 550.0, 0.0, 0.0)
    call AIR_Attacks('hfoo', 640.0, 0.0, u)
    call AIR_Attacks('hfoo', 550.0, 90.0, u)
    call AIR_Open("invisible-at-195", 'Hamg', 'pinv')
    set air_hold[air_n - 1] = 195.0
    call AIR_Attacks('hfoo', 100.0, 0.0, air_h[air_n - 1])
    call AIR_Open("invisible-at-205", 'Hamg', 'pinv')
    set air_hold[air_n - 1] = 205.0
    call AIR_Attacks('hfoo', 100.0, 0.0, air_h[air_n - 1])
    call AIR_Open("vampire", 'Hpal', 'vamp')
    set air_hold[air_n - 1] = 400.0
    call AIR_Attacks('hfoo', 100.0, 0.0, air_h[air_n - 1])
    call IssueTargetOrder(air_h[air_n - 1], "attack", AIR_Put(Player(0), 'hfoo', -100.0, 0.0, "paused"))
endfunction

// An Arcane Vault of the computer: sreg plcl mcri phea pman stwp tsct ofir ssan. The Hero walks in from the right.
function AIR_Shop takes string name, integer id, integer item_id returns nothing
    call AIR_Open(name, id, 0)
    call SetUnitX(air_h[air_n - 1], air_x + 1000.0)
    call SetUnitState(air_h[air_n - 1], UNIT_STATE_MANA, GetUnitState(air_h[air_n - 1], UNIT_STATE_MAX_MANA))
    set air_in[air_n - 1] = 3.0
    set air_shop[air_n - 1] = CreateUnit(Player(1), 'hvlt', air_x, air_y, 270.0)
    if item_id != 0 then
        call UnitAddItemById(air_h[air_n - 1], item_id)
    endif
endfunction

function AIR_Carries takes integer id returns nothing
    call UnitAddItemById(air_h[air_n - 1], id)
endfunction

function AIR_Lacks takes real mana returns nothing
    call SetUnitState(air_h[air_n - 1], UNIT_STATE_MANA, GetUnitState(air_h[air_n - 1], UNIT_STATE_MAX_MANA) - mana)
endfunction

function AIR_Third takes nothing returns nothing
    call AIR_Shop("shop-empty-pack", 'Hpal', 0)
    call AIR_Shop("shop-orb-ground", 'Hpal', 'stwp')
    call AIR_Shop("shop-orb-air", 'Hamg', 'stwp')
    call AIR_Shop("shop-potion", 'Hpal', 'stwp')
    call AIR_Carries('ofir')
    call AIR_Shop("shop-mana", 'Hpal', 'stwp')
    call AIR_Carries('ofir')
    call AIR_Carries('phea')
    call AIR_Lacks(120.0)
    call AIR_Shop("shop-mana-less", 'Hpal', 'stwp')
    call AIR_Carries('ofir')
    call AIR_Carries('phea')
    call AIR_Lacks(80.0)
    call AIR_Shop("shop-clarity", 'Hpal', 'stwp')
    call AIR_Carries('ofir')
    call AIR_Carries('phea')
    call AIR_Carries('pman')
    call SetUnitState(air_h[air_n - 1], UNIT_STATE_MANA, 50.0)
    call AIR_Shop("shop-scroll", 'Hpal', 0)
    call SetUnitState(air_h[air_n - 1], UNIT_STATE_LIFE, 300.0)
    call AIR_Friend('hkni', 450.0, 200.0, 300.0)
    call AIR_Friend('hkni', 450.0, -200.0, 300.0)
endfunction

function AIR_Fourth takes nothing returns nothing
    call AIR_Shop("shop-two-heroes", 'Hpal', 0)
    set air_g[air_n - 1] = CreateUnit(Player(1), 'Hamg', air_x + 1000.0, air_y + 150.0, 180.0)
    set air_late[air_n - 1] = 5.0
    set air_out[air_n - 1] = 8.0
    call AIR_Shop("shop-footman-first", 'Hpal', 0)
    call AIR_Friend('hfoo', 250.0, 100.0, 0.0)
    call AIR_Shop("shop-inside", 'Hpal', 0)
    set air_in[air_n - 1] = 0.0
    call SetUnitX(air_h[air_n - 1], air_x + 250.0)
    call AIR_Shop("shop-full", 'Hpal', 'rag1')
    call AIR_Carries('rag1')
    call AIR_Carries('rag1')
    call AIR_Carries('rag1')
    call AIR_Carries('rag1')
    call AIR_Carries('rag1')
    call AIR_Shop("shop-again", 'Hpal', 0)
    set air_out[air_n - 1] = 7.0
    set air_again[air_n - 1] = 11.0
    call AIR_Shop("shop-stands", 'Hpal', 0)
endfunction

// Three Riflemen in a knot, or three Footmen round the unit.
function AIR_Riflemen takes unit victim returns nothing
    call AIR_Attacks('hrif', 450.0, 0.0, victim)
    call AIR_Attacks('hrif', 450.0, 70.0, victim)
    call AIR_Attacks('hrif', 450.0, -70.0, victim)
endfunction

function AIR_Footmen takes real dx, unit victim returns nothing
    call AIR_Attacks('hfoo', dx + 90.0, 0.0, victim)
    call AIR_Attacks('hfoo', dx - 90.0, 0.0, victim)
    call AIR_Attacks('hfoo', dx, 90.0, victim)
endfunction

function AIR_Wands takes nothing returns boolean
    if air_round == 5 then
        call AIR_Open("wind-worker", 'Hpal', 'wcyc')
        call AIR_Attacks('hpea', 100.0, 0.0, air_h[air_n - 1])
    elseif air_round == 6 then
        call AIR_Open("wind-stands-650", 'Hpal', 'wcyc')
        call AIR_Put(Player(0), 'hfoo', 500.0, 0.0, "paused")
    elseif air_round == 7 then
        call AIR_Open("wind-hero", 'Hpal', 'wcyc')
        call AIR_Attacks('Obla', 100.0, 0.0, air_h[air_n - 1])
    elseif air_round == 8 then
        call AIR_Open("inferno-one", 'Hpal', 'infs')
        call AIR_Put(Player(0), 'hfoo', 450.0, 0.0, "paused")
    elseif air_round == 9 then
        call AIR_Open("inferno-two", 'Hpal', 'infs')
        call AIR_Put(Player(0), 'hfoo', 450.0, 0.0, "paused")
        call AIR_Put(Player(0), 'hfoo', 450.0, 90.0, "paused")
    elseif air_round == 10 then
        call AIR_Open("shield-round-hero", 'Hpal', 'wlsd')
        call AIR_Footmen(0.0, air_h[air_n - 1])
    elseif air_round == 11 then
        call AIR_Open("shield-round-friend", 'Hpal', 'wlsd')
        call AIR_Footmen(400.0, AIR_Friend('hkni', 400.0, 0.0, 0.0))
    elseif air_round == 12 then
        call AIR_Open("shield-knot", 'Hpal', 'wlsd')
        call AIR_Riflemen(air_h[air_n - 1])
    else
        return false
    endif
    return true
endfunction

function AIR_Aimed takes nothing returns boolean
    local unit u
    if air_round == 13 then
        call AIR_Open("negate-summoned", 'Hpal', 'wneg')
        set u = AIR_Put(Player(0), 'hwat', 450.0, 0.0, "paused")
        call UnitAddType(u, UNIT_TYPE_SUMMONED)
    elseif air_round == 14 then
        call AIR_Open("negate-footman", 'Hpal', 'wneg')
        call AIR_Put(Player(0), 'hfoo', 450.0, 0.0, "paused")
    elseif air_round == 15 then
        call AIR_Open("salve-enemy-near", 'Hpal', 'hslv')
        call AIR_Friend('hfoo', -200.0, 0.0, 60.0)
        call AIR_Put(Player(0), 'hfoo', 450.0, 0.0, "paused")
    elseif air_round == 16 then
        call AIR_Open("salve-friend-fights", 'Hpal', 'hslv')
        set u = AIR_Friend('hfoo', 200.0, 0.0, 60.0)
        call IssueTargetOrder(u, "attack", AIR_Put(Player(0), 'hfoo', 290.0, 0.0, "paused"))
    elseif air_round == 17 then
        call AIR_Open("preserve-friend-90", 'Hpal', 'spre')
        call AIR_Attacks('hfoo', 290.0, 0.0, AIR_Friend('hfoo', 200.0, 0.0, 90.0))
    elseif air_round == 18 then
        call AIR_Open("preserve-friend-200", 'Hpal', 'spre')
        call AIR_Attacks('hfoo', 290.0, 0.0, AIR_Friend('hfoo', 200.0, 0.0, 200.0))
    elseif air_round == 19 then
        call AIR_Open("steal-mana", 'Hpal', 'woms')
        call SetUnitState(air_h[air_n - 1], UNIT_STATE_MANA, 0.0)
        call AIR_Attacks('Hamg', 300.0, 0.0, air_h[air_n - 1])
    elseif air_round == 20 then
        call AIR_Open("neutralize-nothing", 'Hpal', 'wneu')
        call AIR_Attacks('hfoo', 100.0, 0.0, air_h[air_n - 1])
    elseif air_round == 21 then
        call AIR_Open("neutralize-slowed", 'Hpal', 'wneu')
        call IssueTargetOrder(AIR_Put(Player(0), 'hsor', 400.0, 0.0, ""), "slow", air_h[air_n - 1])
        call AIR_Attacks('hfoo', 100.0, 0.0, air_h[air_n - 1])
    else
        return false
    endif
    return true
endfunction

function AIR_Heroes takes nothing returns boolean
    if air_round == 22 then
        call AIR_Open("illusion-hero-900", 'Hpal', 'will')
        call AIR_Put(Player(0), 'Obla', 900.0, 0.0, "paused")
    elseif air_round == 23 then
        call AIR_Open("illusion-hero-1100", 'Hpal', 'will')
        call AIR_Put(Player(0), 'Obla', 1100.0, 0.0, "paused")
    elseif air_round == 24 then
        call AIR_Open("illusion-footman-300", 'Hpal', 'will')
        call AIR_Put(Player(0), 'hfoo', 300.0, 0.0, "paused")
    elseif air_round == 25 then
        call AIR_Open("gem-hero-900", 'Hpal', 'gsou')
        call AIR_Put(Player(0), 'Obla', 900.0, 0.0, "paused")
    elseif air_round == 26 then
        call AIR_Open("gem-hero-700", 'Hpal', 'gsou')
        call AIR_Put(Player(0), 'Obla', 700.0, 0.0, "paused")
    elseif air_round == 27 then
        call AIR_Open("gem-hero-450", 'Hpal', 'gsou')
        call AIR_Put(Player(0), 'Obla', 450.0, 0.0, "paused")
    elseif air_round == 28 then
        call AIR_Open("guard-friend-850", 'Hpal', 'spro')
        call AIR_Attacks('hfoo', 940.0, 0.0, AIR_Friend('hfoo', 850.0, 0.0, 0.0))
    elseif air_round == 29 then
        call AIR_Open("guard-friend-1000", 'Hpal', 'spro')
        call AIR_Attacks('hfoo', 1090.0, 0.0, AIR_Friend('hfoo', 1000.0, 0.0, 0.0))
    else
        return false
    endif
    return true
endfunction

function AIR_Walk takes unit u, real x returns nothing
    call IssuePointOrder(u, "move", x, GetUnitY(u))
endfunction

function AIR_Tick takes nothing returns nothing
    local integer i = 0
    local real t = TimerGetElapsed(air_clock)
    loop
        exitwhen i >= air_n
        if air_hold[i] > 0.0 then
            call SetUnitState(air_h[i], UNIT_STATE_LIFE, air_hold[i])
        endif
        if air_in[i] > 0.0 and t >= air_in[i] then
            set air_in[i] = 0.0
            call AIR_Walk(air_h[i], GetUnitX(air_shop[i]) + 200.0)
        endif
        if air_out[i] > 0.0 and t >= air_out[i] then
            set air_out[i] = 0.0
            call AIR_Walk(air_h[i], GetUnitX(air_shop[i]) + 1000.0)
        endif
        if air_again[i] > 0.0 and t >= air_again[i] then
            set air_again[i] = 0.0
            call AIR_Walk(air_h[i], GetUnitX(air_shop[i]) + 200.0)
        endif
        if air_late[i] > 0.0 and t >= air_late[i] then
            set air_late[i] = 0.0
            call AIR_Walk(air_g[i], GetUnitX(air_shop[i]) + 200.0)
        endif
        set i = i + 1
    endloop
endfunction

function AIR_Next takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 0
    local real time = 3.4
    loop
        exitwhen i >= air_n
        if air_what[i] == "" then
            set air_what[i] = " none"
        endif
        call Preload("PROBE use " + air_name[i] + air_what[i])
        call Preload("PROBE time " + air_name[i] + air_when[i])
        set i = i + 1
    endloop
    set air_n = 0
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function AIR_Clear)
    call DestroyGroup(g)
    set air_round = air_round + 1
    call CreateUnit(Player(1), 'hcas', 3000.0, 3000.0, 270.0)
    call TimerStart(air_clock, 1000.0, false, null)
    set air_step = 1600.0
    set air_left = -2400.0
    set air_wide = 4
    if air_round == 1 then
        call AIR_First()
        set time = 5.0
    elseif air_round == 2 then
        call AIR_Second()
        set time = 5.0
    elseif air_round == 3 then
        set air_step = 2300.0
        set air_left = -2700.0
        set air_wide = 3
        call AIR_Third()
        set time = 8.0
    elseif air_round == 4 then
        set air_step = 2300.0
        set air_left = -2700.0
        set air_wide = 3
        call AIR_Fourth()
        set time = 16.0
    elseif not AIR_Wands() and not AIR_Aimed() and not AIR_Heroes() then
        call AIR_End()
        return
    endif
    call TimerStart(CreateTimer(), time, false, function AIR_Next)
endfunction

function AIR_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    set air_clock = CreateTimer()
    set air_used = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(air_used, Player(1), EVENT_PLAYER_UNIT_USE_ITEM, null)
    call TriggerAddAction(air_used, function AIR_Used)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_SELL_ITEM, null)
    call TriggerAddAction(t, function AIR_Sold)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 50000)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, 50000)
    call StartMeleeAI(Player(1), "Scripts\\ai-item-rules.ai")
    call SetTimeOfDay(12.0)
    call SetTimeOfDayScale(0.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(CreateTimer(), 0.1, true, function AIR_Tick)
    call Preload("PROBE sides ally=" + AIR_B(GetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE)) + " computer=" + AIR_B(GetPlayerController(Player(1)) == MAP_CONTROL_COMPUTER))
    call AIR_Next()
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function AIR_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function AIR_Run)
endfunction

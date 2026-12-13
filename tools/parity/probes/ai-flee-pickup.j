// Retail 1.29.2 probe (issue #584): when a computer player's unit flees and how far and how soon a Hero takes an item
// (docs/games/warcraft-3/player-ai.md, "Flee and item pickup, measured"). Splice into a copy of (2)PlunderIsle.w3m's
// war3map.j as ai-hero-items.j says (Player(1) a Human computer), pack it with the map's other files (mpqtool pack)
// and run `python3 tools/oww.py retail MAP --result fl1.txt --timeout 560`. fl1.txt is written once, at the end;
// fl1cp.txt, a copy written each minute, can be read in the run's Wine prefix while it plays.
//
// globals
//    timer probe_clock = null
//    string array probe_lines
//    integer probe_n = 0
//    string probe_file = "fl1.txt"
//    integer probe_count = 0
//    unit array probe_u
//    unit array probe_foe
//    string array probe_name
//    real array probe_lvl
//    real array probe_dec
//    real array probe_t0
//    real array probe_end
//    real probe_hx = 0.0
//    real probe_hy = 0.0
//    integer probe_taker = 0
//    item probe_item = null
//    real probe_item_t = 0.0
//    integer probe_item_d = 0
//    integer probe_step = 0
//    integer array probe_dists
// endglobals

//===========================================================================
// PROBE (issue #584): when a computer player's unit flees, how near an enemy must be, and how far and how soon a
// Hero takes an item. Player 2 is a Human computer with the melee AI (SetUnitsFlee, SetHeroesFlee, SetHeroesTakeItems
// on). Phase 1: a Mountain King, a Footman and a Rifleman 1500-2000 from its start, each with a Peasant of Player 1
// with 20000 life at it, their life set lower every 3 s. Phase 2: Footmen held at 10% life, each with a Sheep of
// Player 1 (no attack) 300, 600, 900 or 1200 away and one with none. Phase 3: an idle Mountain King near the start;
// a Potion of Healing is put 1000, 800, 650, 500 and 350 from it for 20 s each. Logs every order of the probe's units
// with their life and the order's distance from the start, and each pickup.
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

function Probe_Index takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= probe_count
        if probe_u[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function Probe_Pct takes unit u returns string
    return I2S(R2I(100.0 * GetWidgetLife(u) / GetUnitState(u, UNIT_STATE_MAX_LIFE) + 0.5)) + "%"
endfunction

function Probe_Home takes real x, real y returns string
    local real dx = x - probe_hx
    local real dy = y - probe_hy
    return I2S(R2I(SquareRoot(dx * dx + dy * dy)))
endfunction

function Probe_Where takes unit u returns string
    return "x=" + I2S(R2I(GetUnitX(u))) + " y=" + I2S(R2I(GetUnitY(u))) + " home=" + Probe_Home(GetUnitX(u), GetUnitY(u))
endfunction

function Probe_Order takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local integer i = Probe_Index(u)
    local string s
    if i < 0 then
        return
    endif
    set s = "order " + probe_name[i] + " " + OrderId2String(GetIssuedOrderId()) + " life=" + Probe_Pct(u) + " " + Probe_Where(u)
    if GetOrderTarget() != null then
        set s = s + " target=" + GetUnitName(GetOrderTargetUnit()) + GetItemName(GetOrderTargetItem()) + " tdist=" + I2S(R2I(SquareRoot((GetWidgetX(GetOrderTarget()) - GetUnitX(u)) * (GetWidgetX(GetOrderTarget()) - GetUnitX(u)) + (GetWidgetY(GetOrderTarget()) - GetUnitY(u)) * (GetWidgetY(GetOrderTarget()) - GetUnitY(u)))))
    elseif GetIssuedOrderId() != 0 and (GetOrderPointX() != 0.0 or GetOrderPointY() != 0.0) then
        set s = s + " to=" + I2S(R2I(GetOrderPointX())) + "," + I2S(R2I(GetOrderPointY())) + " tohome=" + Probe_Home(GetOrderPointX(), GetOrderPointY())
    endif
    call Probe_Log(s)
endfunction

function Probe_Pickup takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local integer i = Probe_Index(u)
    if i >= 0 then
        call Probe_Log("pickup " + probe_name[i] + " " + GetItemName(GetManipulatedItem()) + " made=" + R2S(probe_item_t) + " dist=" + I2S(probe_item_d) + " " + Probe_Where(u))
        set probe_item = null
    endif
endfunction

function Probe_Unit takes string name, integer type_id, real dx, real dy, real lvl, real dec, real stop returns integer
    local integer i = probe_count
    set probe_count = probe_count + 1
    set probe_u[i] = CreateUnit(Player(1), type_id, probe_hx + dx, probe_hy + dy, 270.0)
    set probe_name[i] = name
    set probe_lvl[i] = lvl
    set probe_dec[i] = dec
    set probe_t0[i] = TimerGetElapsed(probe_clock)
    set probe_end[i] = stop
    call Probe_Log("made " + name + " life=" + Probe_Pct(probe_u[i]) + " " + Probe_Where(probe_u[i]))
    return i
endfunction

function Probe_Foe takes integer i, integer type_id, real dist, boolean attack returns nothing
    local unit u = probe_u[i]
    set probe_foe[i] = CreateUnit(Player(0), type_id, GetUnitX(u) + dist, GetUnitY(u), 180.0)
    call BlzSetUnitMaxHP(probe_foe[i], 20000)
    call SetWidgetLife(probe_foe[i], 20000.0)
    if attack then
        call IssueTargetOrder(probe_foe[i], "attack", u)
    else
        call SetUnitAcquireRange(probe_foe[i], 0.0)
        call IssueImmediateOrder(probe_foe[i], "holdposition")
    endif
endfunction

function Probe_Tick takes nothing returns nothing
    local integer i = 0
    local real now = TimerGetElapsed(probe_clock)
    local real lvl
    local unit u
    loop
        exitwhen i >= probe_count
        set u = probe_u[i]
        if u != null and now < probe_end[i] and GetWidgetLife(u) > 0.405 then
            set lvl = probe_lvl[i] - probe_dec[i] * I2R(R2I((now - probe_t0[i]) / 3.0))
            if lvl < 0.05 then
                set lvl = 0.05
            endif
            call SetWidgetLife(u, GetUnitState(u, UNIT_STATE_MAX_LIFE) * lvl)
        elseif u != null and now >= probe_end[i] then
            call Probe_Log("end " + probe_name[i] + " life=" + Probe_Pct(u) + " " + Probe_Where(u) + " ord=" + OrderId2String(GetUnitCurrentOrder(u)))
            call RemoveUnit(u)
            if probe_foe[i] != null then
                call RemoveUnit(probe_foe[i])
            endif
            set probe_u[i] = null
        endif
        set i = i + 1
    endloop
    if now >= 300.0 then
        call Probe_Log("done")
        call Probe_Flush()
        call PauseTimer(GetExpiredTimer())
    elseif R2I(now) == (R2I(now) / 60) * 60 then
        set probe_file = "fl1cp.txt"
        call Probe_Flush()
        set probe_file = "fl1.txt"
    endif
endfunction

function Probe_Sample takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= probe_count
        if probe_u[i] != null then
            call Probe_Log("s " + probe_name[i] + " life=" + Probe_Pct(probe_u[i]) + " " + Probe_Where(probe_u[i]) + " ord=" + OrderId2String(GetUnitCurrentOrder(probe_u[i])))
        endif
        set i = i + 1
    endloop
endfunction

function Probe_Phase1 takes nothing returns nothing
    call Probe_Foe(Probe_Unit("flee-mk", 'Hmkg', -1500.0, 500.0, 0.95, 0.05, 80.0), 'hpea', 120.0, true)
    call Probe_Foe(Probe_Unit("flee-foot", 'hfoo', -1100.0, -350.0, 0.95, 0.05, 80.0), 'hpea', 120.0, true)
    call Probe_Foe(Probe_Unit("flee-rifle", 'hrif', -1900.0, 1100.0, 0.95, 0.05, 80.0), 'hpea', 120.0, true)
endfunction

function Probe_Phase2 takes nothing returns nothing
    call Probe_Foe(Probe_Unit("near-300", 'hfoo', -1500.0, 500.0, 0.10, 0.0, 135.0), 'nshe', 300.0, false)
    call Probe_Foe(Probe_Unit("near-600", 'hfoo', -1100.0, -350.0, 0.10, 0.0, 135.0), 'nshe', 600.0, false)
    call Probe_Foe(Probe_Unit("near-900", 'hfoo', -1900.0, 1100.0, 0.10, 0.0, 135.0), 'nshe', 900.0, false)
    call Probe_Foe(Probe_Unit("near-1200", 'hfoo', -2300.0, -100.0, 0.10, 0.0, 135.0), 'nshe', 1200.0, false)
    call Probe_Unit("near-none", 'hfoo', -700.0, 900.0, 0.10, 0.0, 135.0)
endfunction

function Probe_Phase3 takes nothing returns nothing
    set probe_taker = Probe_Unit("taker", 'Hmkg', 0.0, -400.0, 1.0, 0.0, 295.0)
endfunction

// Puts the next Potion of Healing beside the taker, taking the last one away if it still lies there.
function Probe_Drop takes nothing returns nothing
    local unit u = probe_u[probe_taker]
    if probe_item != null then
        call Probe_Log("item left dist=" + I2S(probe_item_d))
        call RemoveItem(probe_item)
    endif
    if probe_step >= 5 or u == null then
        set probe_item = null
        return
    endif
    set probe_item_d = probe_dists[probe_step]
    set probe_step = probe_step + 1
    set probe_item_t = TimerGetElapsed(probe_clock)
    set probe_item = CreateItem('phea', GetUnitX(u) - I2R(probe_item_d), GetUnitY(u))
    call Probe_Log("item put dist=" + I2S(probe_item_d) + " " + Probe_Where(u))
endfunction

function Probe_Event takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    local location home = GetStartLocationLoc(GetPlayerStartLocation(Player(1)))
    set probe_hx = GetLocationX(home)
    set probe_hy = GetLocationY(home)
    call RemoveLocation(home)
    set probe_dists[0] = 1000
    set probe_dists[1] = 800
    set probe_dists[2] = 650
    set probe_dists[3] = 500
    set probe_dists[4] = 350
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 100000.0, false, null)
    call MeleeStartingVisibility()
    call MeleeStartingHeroLimit()
    call MeleeGrantHeroItems()
    call MeleeStartingResources()
    call MeleeClearExcessUnits()
    call MeleeStartingUnits()
    call MeleeStartingAI()
    call Probe_Log("init home=" + I2S(R2I(probe_hx)) + "," + I2S(R2I(probe_hy)))
    call Probe_Event(Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, function Probe_Order)
    call Probe_Event(Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Probe_Order)
    call Probe_Event(Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Probe_Order)
    call Probe_Event(Player(1), EVENT_PLAYER_UNIT_PICKUP_ITEM, function Probe_Pickup)
    call TimerStart(CreateTimer(), 1.0, true, function Probe_Tick)
    call TimerStart(CreateTimer(), 2.0, true, function Probe_Sample)
    call TimerStart(CreateTimer(), 10.0, false, function Probe_Phase1)
    call TimerStart(CreateTimer(), 90.0, false, function Probe_Phase2)
    call TimerStart(CreateTimer(), 150.0, false, function Probe_Phase3)
    call TimerStart(CreateTimer(), 160.0, false, function Probe_Drop)
    call TimerStart(CreateTimer(), 180.0, false, function Probe_Drop)
    call TimerStart(CreateTimer(), 200.0, false, function Probe_Drop)
    call TimerStart(CreateTimer(), 220.0, false, function Probe_Drop)
    call TimerStart(CreateTimer(), 240.0, false, function Probe_Drop)
    call TimerStart(CreateTimer(), 260.0, false, function Probe_Drop)
endfunction

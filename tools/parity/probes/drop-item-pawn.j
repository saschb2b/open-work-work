// #1715: UnitDropItemTarget onto a shop. Player 0 on Lost Temple, neutral hostiles removed, fog off, 10000 gold.
// Paladins by the north-east Goblin Merchant (5568,3456), each carrying one item: h0 306 south with Circlet of
// Nobility (175 gold), h1 806 south with Claws of Attack +12 (500), h2 306 south-west with a Healing Salve left at
// 1 of 3 charges (100), h3 306 south-east with a Tome of Strength (a powerup, used at once: a control), h4 400 west,
// h5 400 east, h6 400 south-west and h7 900 west, each with a Circlet. At 1 s each hero drops its item onto the
// merchant. Logged: each call's return and the order after it ("r"), every order event of player 0 ("e"), drop and
// pawn item events with the hero's offset from the merchant ("i"), every gold change ("g"), and every 0.05 s tick
// where a case's state changes ("s": distance to the merchant, current order, items carried).
// globals
//     timer probe_clock = null
//     unit probe_shop = null
//     unit array probe_h
//     item array probe_it
//     string array probe_last
//     integer probe_gold = 0
//     integer probe_tick = 0
// endglobals

function Probe_T takes nothing returns string
    return R2SW(TimerGetElapsed(probe_clock), 1, 2)
endfunction

function Probe_N takes unit u returns string
    local integer i = 0
    loop
        exitwhen i > 7
        if u == probe_h[i] then
            return "h" + I2S(i)
        endif
        set i = i + 1
    endloop
    if u == null then
        return "-"
    elseif u == probe_shop then
        return "shop"
    endif
    return UnitId2String(GetUnitTypeId(u))
endfunction

function Probe_Event takes nothing returns nothing
    call Preload("PROBE e " + Probe_T() + " " + Probe_N(GetTriggerUnit()) + " " + OrderId2String(GetIssuedOrderId()) + " id=" + I2S(GetIssuedOrderId()) + " tgt=" + Probe_N(GetOrderTargetUnit()))
endfunction

function Probe_Item takes nothing returns nothing
    local string k = "drop"
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_PAWN_ITEM then
        set k = "pawn"
    endif
    call Preload("PROBE i " + Probe_T() + " " + Probe_N(GetTriggerUnit()) + " " + k + " " + I2S(GetItemTypeId(GetManipulatedItem())) + " dx=" + I2S(R2I(GetUnitX(GetTriggerUnit()) - GetUnitX(probe_shop))) + " dy=" + I2S(R2I(GetUnitY(GetTriggerUnit()) - GetUnitY(probe_shop))))
endfunction

function Probe_State takes integer k returns nothing
    local unit h = probe_h[k]
    local real dx = GetUnitX(h) - GetUnitX(probe_shop)
    local real dy = GetUnitY(h) - GetUnitY(probe_shop)
    local string s = "d=" + I2S(R2I(SquareRoot(dx * dx + dy * dy))) + " o=" + OrderId2String(GetUnitCurrentOrder(h)) + " n=" + I2S(UnitInventoryCount(h))
    if s != probe_last[k] then
        set probe_last[k] = s
        call Preload("PROBE s" + I2S(k) + " " + Probe_T() + " " + s)
    endif
    set h = null
endfunction

function Probe_Drop takes integer k returns nothing
    local boolean ok = UnitDropItemTarget(probe_h[k], probe_it[k], probe_shop)
    local string r = "0"
    if ok then
        set r = "1"
    endif
    call Preload("PROBE r " + Probe_T() + " h" + I2S(k) + " ret=" + r + " o=" + OrderId2String(GetUnitCurrentOrder(probe_h[k])) + " n=" + I2S(UnitInventoryCount(probe_h[k])))
endfunction

function Probe_Tick takes nothing returns nothing
    local integer k = 0
    local integer g = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)
    set probe_tick = probe_tick + 1
    if probe_tick == 20 then
        call Probe_Drop(0)
        call Probe_Drop(1)
        call Probe_Drop(2)
        call Probe_Drop(3)
        call Probe_Drop(4)
        call Probe_Drop(5)
        call Probe_Drop(6)
        call Probe_Drop(7)
    endif
    if g != probe_gold then
        call Preload("PROBE g " + Probe_T() + " dg=" + I2S(g - probe_gold))
        set probe_gold = g
    endif
    loop
        exitwhen k > 7
        call Probe_State(k)
        set k = k + 1
    endloop
    if probe_tick >= 200 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("drop-item-pawn.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Hero takes integer k, real x, real y, integer id returns nothing
    set probe_h[k] = CreateUnit(Player(0), 'Hpal', x, y, 90.0)
    set probe_it[k] = UnitAddItemById(probe_h[k], id)
    set probe_last[k] = ""
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local trigger ti = CreateTrigger()
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_PASSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) == 'ngme' and GetUnitX(u) > 0.0 then
            set probe_shop = u
        endif
    endloop
    call DestroyGroup(g)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 10000)
    set probe_gold = 10000
    call Probe_Hero(0, 5568.0, 3150.0, 'cnob')
    call Probe_Hero(1, 5568.0, 2650.0, 'ratc')
    call Probe_Hero(2, 5352.0, 3240.0, 'hslv')
    call SetItemCharges(probe_it[2], 1)
    call Probe_Hero(3, 5784.0, 3240.0, 'tstr')
    call Probe_Hero(4, 5168.0, 3456.0, 'cnob')
    call Probe_Hero(5, 5968.0, 3456.0, 'cnob')
    call Probe_Hero(6, 5285.0, 3173.0, 'cnob')
    call Probe_Hero(7, 4668.0, 3456.0, 'cnob')
    call Preload("PROBE setup shop=" + Probe_N(probe_shop) + " n3=" + I2S(UnitInventoryCount(probe_h[3])))
    call FogMaskEnable(false)
    call FogEnable(false)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function Probe_Event)
    call TriggerRegisterPlayerUnitEvent(ti, Player(0), EVENT_PLAYER_UNIT_DROP_ITEM, null)
    call TriggerRegisterPlayerUnitEvent(ti, Player(0), EVENT_PLAYER_UNIT_PAWN_ITEM, null)
    call TriggerAddAction(ti, function Probe_Item)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.05, true, function Probe_Tick)
endfunction

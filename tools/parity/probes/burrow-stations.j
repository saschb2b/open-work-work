// #1764: a script's battlestations and standdown orders on an Orc Burrow. Player 0 (Orc) on Lost Temple, neutral
// hostiles removed, fog and black mask off: a finished Burrow and four idle Peons 300 to 600 from it (it holds four).
// Rows: "r t what ret" order returns, "h t hidden=n" when the count of hidden Peons changes, "o t peon order" each
// Peon's current order 0.5 s after each order. battlestations at 1 s, standdown at 8 s, battlestations again at 12 s
// with one Peon given a move order first (does a busy Peon come?). "ev t type event order target" every issued
// order event of player 0.
// globals
//     timer probe_clock = null
//     unit probe_bur = null
//     unit array probe_peon
//     integer probe_tick = 0
//     integer probe_hid = -1
// endglobals

function Probe_T takes nothing returns string
    return R2SW(TimerGetElapsed(probe_clock), 1, 2)
endfunction

function Probe_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Probe_Ev takes nothing returns nothing
    local string tgt = "none"
    if GetOrderTargetUnit() == probe_bur then
        set tgt = "burrow"
    endif
    call Preload("PROBE ev " + Probe_T() + " " + UnitId2String(GetUnitTypeId(GetTriggerUnit())) + " event=" + I2S(GetHandleId(GetTriggerEventId())) + " order=" + I2S(GetIssuedOrderId()) + " target=" + tgt)
endfunction

function Probe_Orders takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 3
        call Preload("PROBE o " + Probe_T() + " peon" + I2S(i) + " ord=" + I2S(GetUnitCurrentOrder(probe_peon[i])) + " hid=" + Probe_B(IsUnitHidden(probe_peon[i])))
        set i = i + 1
    endloop
endfunction

function Probe_Tick takes nothing returns nothing
    local integer i = 0
    local integer n = 0
    set probe_tick = probe_tick + 1
    loop
        exitwhen i > 3
        if IsUnitHidden(probe_peon[i]) then
            set n = n + 1
        endif
        set i = i + 1
    endloop
    if n != probe_hid then
        set probe_hid = n
        call Preload("PROBE h " + Probe_T() + " hidden=" + I2S(n))
    endif
    if probe_tick == 20 then
        call Preload("PROBE r " + Probe_T() + " battlestations " + Probe_B(IssueImmediateOrder(probe_bur, "battlestations")) + " bur-ord=" + I2S(GetUnitCurrentOrder(probe_bur)))
    elseif probe_tick == 30 or probe_tick == 170 or probe_tick == 250 then
        call Probe_Orders()
    elseif probe_tick == 160 then
        call Preload("PROBE r " + Probe_T() + " standdown " + Probe_B(IssueImmediateOrder(probe_bur, "standdown")))
    elseif probe_tick == 239 then
        call IssuePointOrder(probe_peon[0], "move", GetUnitX(probe_bur) + 1200.0, GetUnitY(probe_bur))
    elseif probe_tick == 240 then
        call Preload("PROBE r " + Probe_T() + " battlestations2 " + Probe_B(IssueImmediateOrder(probe_bur, "battlestations")))
    elseif probe_tick == 360 then
        call Probe_Orders()
        call Preload("PROBE done S end")
        call PreloadGenEnd("burrow-stations.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local integer i = 0
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set probe_bur = CreateUnit(Player(0), 'otrb', x, y + 600.0, 270.0)
    loop
        exitwhen i > 3
        set probe_peon[i] = CreateUnit(Player(0), 'opeo', x - 300.0 + 200.0 * i, y + 100.0 - 100.0 * i, 270.0)
        set i = i + 1
    endloop
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function Probe_Ev)
    call FogMaskEnable(false)
    call FogEnable(false)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.05, true, function Probe_Tick)
endfunction

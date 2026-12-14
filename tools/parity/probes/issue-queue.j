// #1988: when 1.29.2 fires the issued point-order event for a Shift-queued order: at the click, when the queued entry
// starts, or never. tools/parity/probes/issue-queue-driver.py gives the input. Phase 1 (iq-ready.txt at 2 s): the
// player's Peasant is selected; the driver presses B, F, clicks one Farm site and Shift-clicks a second. Phase 2: the
// probe selects the Footman at 22 s, and 25 s after the ready file the driver right-clicks a point and Shift-right-
// clicks two more. Rows: "o t who order x y" every issued point order, "e" construct starts, "u t who order x y" every
// second. Neutral hostiles removed, fog and black mask off; Player 0 Human at 5000/5000. The result is written at 90 s,
// after the queued Farm has started.
// globals
//     timer probe_clock = null
//     unit probe_pea = null
//     unit probe_foo = null
//     integer probe_tick = 0
// endglobals

function Probe_T takes nothing returns string
    return R2SW(TimerGetElapsed(probe_clock), 1, 2)
endfunction

function Probe_Who takes unit u returns string
    if u == probe_pea then
        return "pea"
    elseif u == probe_foo then
        return "foo"
    endif
    return UnitId2String(GetUnitTypeId(u))
endfunction

function Probe_Ev takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    if e == EVENT_PLAYER_UNIT_CONSTRUCT_START then
        call Preload("PROBE e " + Probe_T() + " construct-start " + UnitId2String(GetUnitTypeId(GetConstructingStructure())) + " x=" + I2S(R2I(GetUnitX(GetConstructingStructure()))) + " y=" + I2S(R2I(GetUnitY(GetConstructingStructure()))))
    else
        call Preload("PROBE o " + Probe_T() + " " + Probe_Who(GetTriggerUnit()) + " order " + I2S(GetIssuedOrderId()) + " x=" + I2S(R2I(GetOrderPointX())) + " y=" + I2S(R2I(GetOrderPointY())))
    endif
endfunction


function Probe_U takes unit u returns nothing
    call Preload("PROBE u " + Probe_T() + " " + Probe_Who(u) + " ord=" + I2S(GetUnitCurrentOrder(u)) + " x=" + I2S(R2I(GetUnitX(u))) + " y=" + I2S(R2I(GetUnitY(u))))
endfunction

function Probe_Tick takes nothing returns nothing
    set probe_tick = probe_tick + 1
    if probe_tick == 40 then
        call PreloadGenClear()
        call PreloadGenStart()
        call Preload("ready")
        call PreloadGenEnd("iq-ready.txt")
        call PreloadGenClear()
        call PreloadGenStart()
        call Preload("PROBE ready " + Probe_T())
    elseif probe_tick == 440 then
        call ClearSelectionForPlayer(Player(0))
        call SelectUnitForPlayerSingle(probe_foo, Player(0))
        call Preload("PROBE select-foo " + Probe_T())
    endif
    if probe_tick >= 40 and ModuloInteger(probe_tick, 20) == 0 then
        call Probe_U(probe_pea)
        call Probe_U(probe_foo)
    endif
    if probe_tick == 1800 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("issue-queue.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local group g = CreateGroup()
    local unit u
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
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
    call CreateUnit(Player(0), 'htow', x, y, 270.0)
    set probe_pea = CreateUnit(Player(0), 'hpea', x, y - 350.0, 270.0)
    set probe_foo = CreateUnit(Player(0), 'hfoo', x + 300.0, y - 350.0, 270.0)
    call FogMaskEnable(false)
    call FogEnable(false)
    call FogModifierStart(CreateFogModifierRect(Player(0), FOG_OF_WAR_VISIBLE, GetWorldBounds(), true, false))
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetTimeOfDay(12.0)
    call SetCameraPositionForPlayer(Player(0), x, y + 1100.0)
    call ClearSelectionForPlayer(Player(0))
    call SelectUnitForPlayerSingle(probe_pea, Player(0))
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function Probe_Ev)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.05, true, function Probe_Tick)
endfunction

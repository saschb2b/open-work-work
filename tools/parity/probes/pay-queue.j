// #1704 queued case: the player's own Peasant is selected; tools/parity/probes/pay-queue-driver.py presses B, F (Farm)
// and Shift-clicks two sites. Rows: "g t gold lumber" on each purse change (0.05 s), "o t order id" issued point
// orders, "e" construct starts, "u t order" each second. Neutral hostiles removed, fog and black mask off; Player 0
// Human at 5000/5000.
// globals
//     timer probe_clock = null
//     unit probe_pea = null
//     integer probe_tick = 0
//     integer probe_gold = -1
//     integer probe_lum = -1
// endglobals

function Probe_T takes nothing returns string
    return R2SW(TimerGetElapsed(probe_clock), 1, 2)
endfunction

function Probe_Ev takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    if e == EVENT_PLAYER_UNIT_CONSTRUCT_START then
        call Preload("PROBE e " + Probe_T() + " construct-start " + UnitId2String(GetUnitTypeId(GetConstructingStructure())) + " x=" + I2S(R2I(GetUnitX(GetConstructingStructure()))) + " y=" + I2S(R2I(GetUnitY(GetConstructingStructure()))))
    else
        call Preload("PROBE o " + Probe_T() + " order " + I2S(GetIssuedOrderId()) + " x=" + I2S(R2I(GetOrderPointX())) + " y=" + I2S(R2I(GetOrderPointY())) + " gold=" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)))
    endif
endfunction

function Probe_Tick takes nothing returns nothing
    local integer g = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)
    local integer l = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER)
    set probe_tick = probe_tick + 1
    if probe_tick == 40 then
        call PreloadGenClear()
        call PreloadGenStart()
        call Preload("ready")
        call PreloadGenEnd("pay-ready.txt")
        call PreloadGenClear()
        call PreloadGenStart()
        call Preload("PROBE ready " + Probe_T())
    endif
    if probe_tick >= 40 and (g != probe_gold or l != probe_lum) then
        set probe_gold = g
        set probe_lum = l
        call Preload("PROBE g " + Probe_T() + " gold=" + I2S(g) + " lumber=" + I2S(l))
    endif
    if probe_tick >= 40 and ModuloInteger(probe_tick, 20) == 0 then
        call Preload("PROBE u " + Probe_T() + " ord=" + I2S(GetUnitCurrentOrder(probe_pea)) + " x=" + I2S(R2I(GetUnitX(probe_pea))) + " y=" + I2S(R2I(GetUnitY(probe_pea))))
    endif
    if probe_tick == 900 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("pay-queue.txt")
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

// #1972: which unexplored ground refuses a player's own build placement in 1.29.2 ("Must explore there first.").
// tools/parity/probes/explore-place-driver.py presses B, F and clicks the screen centre 5 s apart from the ready file
// (at 2 s); 1 s before each click the probe stops the Peasant (an accepted Farm's cost comes back), puts it home,
// centres the camera on that case's spot and selects it. Black mask and fog on, Player 0 Human at
// 5000/5000 on Lost Temple, neutral hostiles removed. Spots (start + dx, dy) are buildable for IssueBuildOrderById
// (build-explore.j). Cases: 0 masked; 1 explored and fogged (FOGGED radius 400); 2 only the centre explored (FOGGED
// rect 80 x 80 on the spot); 3 the centre masked, the east edge explored (FOGGED rect from 40 to 200 east of it,
// 400 tall); retail's FOGGED circles under ~160 explored nothing.
// "m" rows map the masked cells around each spot.
// Rows: "o t order x y" issued point orders, "g t gold", "c t case dx dy masked fogged" at each camera move.
// globals
//     timer probe_clock = null
//     unit probe_pea = null
//     integer probe_tick = 0
//     integer probe_gold = -1
//     real array probe_dx
//     real array probe_dy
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
    call Preload("PROBE o " + Probe_T() + " order " + I2S(GetIssuedOrderId()) + " x=" + I2S(R2I(GetOrderPointX() - GetStartLocationX(0))) + " y=" + I2S(R2I(GetOrderPointY() - GetStartLocationY(0))))
endfunction

// Which cells around (x, y) are masked: one row per dy from +128 down to -128, 32 apart, "1" masked.
function Probe_Mask takes integer k, real x, real y returns nothing
    local integer j = 4
    local integer i
    local string row
    loop
        exitwhen j < -4
        set row = ""
        set i = -4
        loop
            exitwhen i > 4
            set row = row + Probe_B(IsMaskedToPlayer(x + i * 32.0, y + j * 32.0, Player(0)))
            set i = i + 1
        endloop
        call Preload("PROBE m case" + I2S(k) + " dy=" + I2S(j * 32) + " " + row)
        set j = j - 1
    endloop
endfunction

function Probe_Case takes integer k returns nothing
    local real x = GetStartLocationX(0) + probe_dx[k]
    local real y = GetStartLocationY(0) + probe_dy[k]
    call IssueImmediateOrder(probe_pea, "stop")
    call SetUnitPosition(probe_pea, GetStartLocationX(0), GetStartLocationY(0) - 350.0)
    call SetCameraPositionForPlayer(Player(0), x + 48.0, y + 96.0) // the screen centre lands 48 west, 96 south
    call ClearSelectionForPlayer(Player(0))
    call SelectUnitForPlayerSingle(probe_pea, Player(0))
    call Probe_Mask(k, x, y)
    call Preload("PROBE c " + Probe_T() + " case" + I2S(k) + " " + I2S(R2I(probe_dx[k])) + "," + I2S(R2I(probe_dy[k])) + " masked=" + Probe_B(IsMaskedToPlayer(x, y, Player(0))) + " fogged=" + Probe_B(IsFoggedToPlayer(x, y, Player(0))) + " east-masked=" + Probe_B(IsMaskedToPlayer(x + 64.0, y, Player(0))))
endfunction

function Probe_Tick takes nothing returns nothing
    local integer g = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)
    set probe_tick = probe_tick + 1
    if g != probe_gold then
        set probe_gold = g
        call Preload("PROBE g " + Probe_T() + " gold=" + I2S(g))
    endif
    if probe_tick == 40 then
        call PreloadGenClear()
        call PreloadGenStart()
        call Preload("ready")
        call PreloadGenEnd("ep-ready.txt")
        call PreloadGenClear()
        call PreloadGenStart()
        call Preload("PROBE ready " + Probe_T())
    elseif probe_tick == 80 or probe_tick == 180 or probe_tick == 280 or probe_tick == 380 then
        call Probe_Case((probe_tick - 80) / 100)
    elseif probe_tick == 480 then
        call IssueImmediateOrder(probe_pea, "stop")
        call Preload("PROBE done S end")
        call PreloadGenEnd("explore-place.txt")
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
    set probe_dx[0] = -600.0
    set probe_dy[0] = 2400.0
    set probe_dx[1] = 1200.0
    set probe_dy[1] = 2400.0
    set probe_dx[2] = 0.0
    set probe_dy[2] = 3000.0
    set probe_dx[3] = 1200.0
    set probe_dy[3] = 3000.0
    call FogModifierStart(CreateFogModifierRadius(Player(0), FOG_OF_WAR_FOGGED, x + 1200.0, y + 2400.0, 400.0, true, false))
    call FogModifierStart(CreateFogModifierRect(Player(0), FOG_OF_WAR_FOGGED, Rect(x - 40.0, y + 2960.0, x + 40.0, y + 3040.0), true, false))
    call FogModifierStart(CreateFogModifierRect(Player(0), FOG_OF_WAR_FOGGED, Rect(x + 1240.0, y + 2800.0, x + 1400.0, y + 3200.0), true, false))
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetTimeOfDay(12.0)
    call ClearSelectionForPlayer(Player(0))
    call SelectUnitForPlayerSingle(probe_pea, Player(0))
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function Probe_Ev)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.05, true, function Probe_Tick)
endfunction

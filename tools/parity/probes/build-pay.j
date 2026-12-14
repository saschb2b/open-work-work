// #1704: when a build order takes its cost and what an interrupted build order gives back. Player 0 (Human,
// 5000/5000) on Lost Temple, neutral hostiles removed, fog and black mask off; each case has its own Peasant and its
// own 4 s window so purse changes are attributable.
// A stop, B move, C death, D blocked before the order, E blocked after the order (enemy Footman placed on the spot),
// F a second build order replacing the first, G uninterrupted control. Rows: "g t gold lumber" on each purse change
// (checked every 0.05 s), "r t what ret" order returns, "e" construct events, "u t name order" at each case's end.
// globals
//     timer probe_clock = null
//     unit array probe_bu
//     integer probe_tick = 0
//     integer probe_gold = -1
//     integer probe_lum = -1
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

function Probe_R takes string what, boolean b returns nothing
    call Preload("PROBE r " + Probe_T() + " " + what + " " + Probe_B(b))
endfunction

function Probe_U takes integer k returns nothing
    call Preload("PROBE u " + Probe_T() + " pea" + I2S(k) + " alive=" + Probe_B(GetWidgetLife(probe_bu[k]) > 0.405) + " ord=" + OrderId2String(GetUnitCurrentOrder(probe_bu[k])) + " id=" + I2S(GetUnitCurrentOrder(probe_bu[k])))
endfunction

function Probe_Ev takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "?"
    if e == EVENT_PLAYER_UNIT_CONSTRUCT_START then
        set s = "construct-start " + UnitId2String(GetUnitTypeId(GetConstructingStructure()))
    elseif e == EVENT_PLAYER_UNIT_CONSTRUCT_CANCEL then
        set s = "construct-cancel " + UnitId2String(GetUnitTypeId(GetCancelledStructure()))
    elseif e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "order " + I2S(GetIssuedOrderId()) + " " + UnitId2String(GetUnitTypeId(GetTriggerUnit()))
    endif
    call Preload("PROBE e " + Probe_T() + " " + s + " gold=" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)))
endfunction

function Probe_Build takes integer k, integer id, real dx, real dy returns nothing
    call Probe_R("build pea" + I2S(k) + " " + UnitId2String(id), IssueBuildOrderById(probe_bu[k], id, GetStartLocationX(0) + dx, GetStartLocationY(0) + dy))
endfunction

function Probe_Block takes real dx, real dy returns nothing
    local unit u = CreateUnit(Player(1), 'hfoo', GetStartLocationX(0) + dx, GetStartLocationY(0) + dy, 0.0)
    call PauseUnit(u, true)
    call Preload("PROBE b " + Probe_T() + " x=" + I2S(R2I(GetUnitX(u))) + " y=" + I2S(R2I(GetUnitY(u))))
endfunction

function Probe_Tick takes nothing returns nothing
    local integer g = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)
    local integer l = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER)
    set probe_tick = probe_tick + 1
    if g != probe_gold or l != probe_lum then
        set probe_gold = g
        set probe_lum = l
        call Preload("PROBE g " + Probe_T() + " gold=" + I2S(g) + " lumber=" + I2S(l))
    endif
    // A: stop 1 s after the order
    if probe_tick == 20 then
        call Probe_Build(0, 'hhou', 0.0, 900.0)
    elseif probe_tick == 40 then
        call Probe_R("stop pea0", IssueImmediateOrder(probe_bu[0], "stop"))
    elseif probe_tick == 70 then
        call Probe_U(0)
    // B: move 1 s after the order
    elseif probe_tick == 100 then
        call Probe_Build(1, 'hhou', 192.0, -832.0)
    elseif probe_tick == 120 then
        call Probe_R("move pea1", IssuePointOrder(probe_bu[1], "move", GetStartLocationX(0), GetStartLocationY(0) - 600.0))
    elseif probe_tick == 150 then
        call Probe_U(1)
    // C: death 1 s after the order
    elseif probe_tick == 180 then
        call Probe_Build(2, 'halt', 0.0, 1400.0)
    elseif probe_tick == 200 then
        call KillUnit(probe_bu[2])
        call Preload("PROBE k " + Probe_T() + " pea2")
    elseif probe_tick == 230 then
        call Probe_U(2)
    // D: an enemy Footman on the spot before the order
    elseif probe_tick == 255 then
        call Probe_Block(-500.0, 900.0)
    elseif probe_tick == 260 then
        call Probe_Build(3, 'hhou', -500.0, 900.0)
    elseif probe_tick == 290 then
        call Probe_U(3)
    // E: an enemy Footman on the spot 1 s after the order; the Peasant arrives ~6 s later
    elseif probe_tick == 340 then
        call Probe_Build(4, 'hhou', 640.0, 0.0)
    elseif probe_tick == 360 then
        call Probe_Block(640.0, 0.0)
    elseif probe_tick == 520 then
        call Probe_U(4)
    // F: a second build order 1 s after the first
    elseif probe_tick == 560 then
        call Probe_Build(5, 'hhou', 192.0, -832.0)
    elseif probe_tick == 580 then
        call Probe_Build(5, 'halt', 0.0, 1400.0)
    elseif probe_tick == 610 then
        call Probe_U(5)
    // G: control, the Peasant arrives and builds
    elseif probe_tick == 640 then
        call Probe_Build(6, 'hhou', 0.0, 900.0)
    elseif probe_tick == 900 then
        call Probe_U(4)
        call Probe_U(5)
        call Probe_U(6)
        call Preload("PROBE done S end")
        call PreloadGenEnd("build-pay.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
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
    call DestroyGroup(g)
    call CreateUnit(Player(0), 'htow', GetStartLocationX(0), GetStartLocationY(0), 270.0)
    loop
        exitwhen i > 6
        set probe_bu[i] = CreateUnit(Player(0), 'hpea', GetStartLocationX(0) - 300.0 + 100.0 * i, GetStartLocationY(0) - 350.0, 270.0)
        set i = i + 1
    endloop
    call FogMaskEnable(false)
    call FogEnable(false)
    call FogModifierStart(CreateFogModifierRect(Player(0), FOG_OF_WAR_VISIBLE, GetWorldBounds(), true, false))
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_CANCEL, null)
    call TriggerAddAction(t, function Probe_Ev)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.05, true, function Probe_Tick)
endfunction

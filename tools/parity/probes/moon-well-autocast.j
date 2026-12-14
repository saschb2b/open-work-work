// When does a Moon Well's Replenish autocast fire in 1.29.2? Four Player 0 Moon Wells at full mana, 1800 apart,
// each with a Footman at 100 life and a Banshee at 0 mana 250 away: well 0 left alone, well 1 given "rechargeon"
// (Ambt's Order=recharge) at 0.5 s, well 2 left alone while a far Player 1 Footman hurts its Footman by script for
// 10 every 0.5 s, well 3 left alone while a Player 1 Rifleman shoots its Footman on hold position. Every second for
// 20 s: w<i> <t> well=<mana> foot=<life> bans=<mana>; first the players' controllers and the order's result.
// Measured: 1.29.2 casts only at well 1 (Banshee +50 mana); ours casts at all four (#1793, #1794).
// Splice into (4)LostTemple.w3m and run on both engines.
// globals
//     unit array cma_well
//     unit array cma_foot
//     unit array cma_bans
//     unit cma_enemy = null
//     integer cma_tick = 0
// endglobals

function CMA_B2S takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function CMA_Log takes nothing returns nothing
    local integer i = 0
    set cma_tick = cma_tick + 1
    if cma_tick == 1 then
        call Preload("PROBE order " + CMA_B2S(IssueImmediateOrder(cma_well[1], "rechargeon")) + " " + I2S(OrderId("rechargeon")))
    endif
    call UnitDamageTarget(cma_enemy, cma_foot[2], 10.0, false, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, null)
    if ModuloInteger(cma_tick, 2) == 0 then
        loop
            exitwhen i > 3
            call Preload("PROBE w" + I2S(i) + " " + I2S(cma_tick / 2) + " well=" + R2S(GetUnitState(cma_well[i], UNIT_STATE_MANA)) + " foot=" + R2S(GetUnitState(cma_foot[i], UNIT_STATE_LIFE)) + " bans=" + R2S(GetUnitState(cma_bans[i], UNIT_STATE_MANA)))
            set i = i + 1
        endloop
    endif
    if cma_tick == 40 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("moon-well-autocast.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local integer i = 0
    local real x
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set u = null
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("PROBE ctl p0=" + I2S(GetHandleId(GetPlayerController(Player(0)))) + " p1=" + I2S(GetHandleId(GetPlayerController(Player(1)))))
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    loop
        exitwhen i > 3
        set x = -4400.0 + 1800.0 * i
        set cma_well[i] = CreateUnit(Player(0), 'emow', x, -2850.0, 270.0)
        set cma_foot[i] = CreateUnit(Player(0), 'hfoo', x + 200.0, -3000.0, 90.0)
        call SetUnitState(cma_foot[i], UNIT_STATE_LIFE, 100.0)
        set cma_bans[i] = CreateUnit(Player(0), 'uban', x - 200.0, -3000.0, 90.0)
        call SetUnitState(cma_bans[i], UNIT_STATE_MANA, 0.0)
        set i = i + 1
    endloop
    call IssueImmediateOrder(cma_foot[3], "holdposition")
    set u = CreateUnit(Player(1), 'hrif', 1200.0 + 200.0, -3450.0, 90.0)
    call IssueTargetOrder(u, "attack", cma_foot[3])
    set u = null
    set cma_enemy = CreateUnit(Player(1), 'hfoo', 1800.0, -3800.0, 90.0)
    call PauseUnit(cma_enemy, true)
    call TimerStart(CreateTimer(), 0.5, true, function CMA_Log)
endfunction

// #1989: what GetUnitCurrentOrder reads on a unit killed while it carries out an order. Player 0 (Human) on Lost
// Temple, neutral hostiles removed, fog and black mask off. Each case orders its own unit, kills it 1 s later and
// reads its current order right after KillUnit ("k"), inside the death event ("d") and 1.5 s later ("u").
// 0 move, 1 build (Altar), 2 patrol, 3 hold position, 4 a Footman attacking a paused enemy Footman, 5 an idle
// Peasant (control), 6 a Footman ordered to move twice (Shift-queued second leg is not reachable from JASS, so a
// replaced order).
// globals
//     timer probe_clock = null
//     unit array probe_du
//     integer probe_tick = 0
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

function Probe_O takes string tag, unit u returns nothing
    call Preload("PROBE " + tag + " " + Probe_T() + " " + UnitId2String(GetUnitTypeId(u)) + " alive=" + I2S(R2I(GetWidgetLife(u))) + " ord=" + OrderId2String(GetUnitCurrentOrder(u)) + " id=" + I2S(GetUnitCurrentOrder(u)))
endfunction

function Probe_Death takes nothing returns nothing
    call Probe_O("d", GetDyingUnit())
endfunction

function Probe_Kill takes integer k returns nothing
    call KillUnit(probe_du[k])
    call Probe_O("k" + I2S(k), probe_du[k])
endfunction

function Probe_Tick takes nothing returns nothing
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    set probe_tick = probe_tick + 1
    if probe_tick == 20 then
        call Preload("PROBE r " + Probe_T() + " move " + Probe_B((IssuePointOrder(probe_du[0], "move", x, y - 1500.0))))
        call Preload("PROBE r " + Probe_T() + " build " + Probe_B((IssueBuildOrderById(probe_du[1], 'halt', x, y + 1400.0))))
        call Preload("PROBE r " + Probe_T() + " patrol " + Probe_B((IssuePointOrder(probe_du[2], "patrol", x + 1200.0, y - 600.0))))
        call Preload("PROBE r " + Probe_T() + " hold " + Probe_B((IssueImmediateOrder(probe_du[3], "holdposition"))))
        call Preload("PROBE r " + Probe_T() + " attack " + Probe_B((IssueTargetOrder(probe_du[4], "attack", probe_du[7]))))
        call Preload("PROBE r " + Probe_T() + " move2 " + Probe_B((IssuePointOrder(probe_du[6], "move", x - 1500.0, y))))
    elseif probe_tick == 30 then
        call Preload("PROBE r " + Probe_T() + " move3 " + Probe_B((IssuePointOrder(probe_du[6], "move", x - 1500.0, y - 800.0))))
    elseif probe_tick >= 40 and probe_tick <= 46 then
        call Probe_O("b" + I2S(probe_tick - 40), probe_du[probe_tick - 40])
        call Probe_Kill(probe_tick - 40)
    elseif probe_tick >= 70 and probe_tick <= 76 then
        call Probe_O("u" + I2S(probe_tick - 70), probe_du[probe_tick - 70])
    elseif probe_tick == 100 then
        call Probe_O("v4", probe_du[4])
        call Preload("PROBE done S end")
        call PreloadGenEnd("dead-order.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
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
    loop
        exitwhen i > 3
        set probe_du[i] = CreateUnit(Player(0), 'hpea', x - 300.0 + 100.0 * i, y - 350.0, 270.0)
        set i = i + 1
    endloop
    set probe_du[4] = CreateUnit(Player(0), 'hfoo', x + 400.0, y - 350.0, 270.0)
    set probe_du[5] = CreateUnit(Player(0), 'hpea', x + 100.0, y - 450.0, 270.0)
    set probe_du[6] = CreateUnit(Player(0), 'hfoo', x - 500.0, y - 450.0, 270.0)
    set probe_du[7] = CreateUnit(Player(1), 'hfoo', x + 1400.0, y - 350.0, 90.0)
    call PauseUnit(probe_du[7], true)
    call FogMaskEnable(false)
    call FogEnable(false)
    call FogModifierStart(CreateFogModifierRect(Player(0), FOG_OF_WAR_VISIBLE, GetWorldBounds(), true, false))
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function Probe_Death)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.05, true, function Probe_Tick)
endfunction

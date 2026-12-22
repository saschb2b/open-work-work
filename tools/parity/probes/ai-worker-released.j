// Whether SetProduce sends a computer's only worker to a Farm when it is hidden (ShowUnit), released
// (RemoveGuardPosition) or walking on a script's own order, and whether the unit counts have it (#2139).
// Run with: python3 tools/oww.py parity ai-worker-released --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-worker-released.ai=tools/parity/probes/ai-worker-released.ai
// globals
//     integer wr_scene = -1
//     unit wr_unit = null
//     string wr_seen = ""
//     string wr_name = ""
// endglobals

function WR_Clear takes player p returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, p, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) != 'htow' then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
endfunction

function WR_Order takes nothing returns nothing
    local string s = OrderId2String(GetIssuedOrderId())
    if s == null or s == "" then
        set s = I2S(GetIssuedOrderId())
    endif
    if wr_unit == GetTriggerUnit() then
        set wr_seen = wr_seen + " " + s
    endif
endfunction

function WR_Farm takes nothing returns nothing
    call Preload("PROBE " + wr_name + ", Farm: answered " + I2S(GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)) + "," + wr_seen)
    call WR_Clear(Player(1))
endfunction

function WR_Ask takes nothing returns nothing
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, 1000)
    set wr_seen = ""
    call CommandAI(Player(1), 1, 0)
    call TimerStart(CreateTimer(), 2.5, false, function WR_Farm)
endfunction

function WR_Count takes nothing returns nothing
    call Preload("PROBE " + wr_name + ", counts: " + I2S(GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)) + "," + wr_seen)
    call CommandAI(Player(1), 2, 0)
    call TimerStart(CreateTimer(), 0.5, false, function WR_Ask)
endfunction

function WR_Begin takes nothing returns nothing
    local boolean hide
    local boolean release
    local boolean walk
    local integer k
    local real x = GetStartLocationX(1)
    local real y = GetStartLocationY(1)
    local real len = SquareRoot(x * x + y * y)
    set wr_scene = wr_scene + 1
    if wr_scene > 10 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("ai-worker-released.txt")
        call PauseTimer(GetExpiredTimer())
        return
    endif
    set k = wr_scene
    if k >= 8 then
        set k = 0
    endif
    set hide = ModuloInteger(k, 2) == 1
    set release = ModuloInteger(k / 2, 2) == 1
    set walk = k >= 4
    set wr_name = "Peasant"
    set wr_seen = ""
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 1000)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, 1000)
    set wr_unit = CreateUnit(Player(1), 'hpea', x * (1.0 - 500.0 / len), y * (1.0 - 500.0 / len), 270.0)
    call SetUnitMoveSpeed(wr_unit, 100.0)
    if hide then
        set wr_name = wr_name + " hidden"
        call ShowUnit(wr_unit, false)
    endif
    if release then
        set wr_name = wr_name + " released"
        call RemoveGuardPosition(wr_unit)
    endif
    if walk then
        set wr_name = wr_name + " walking"
        call IssuePointOrder(wr_unit, "move", x * (1.0 - 1500.0 / len), y * (1.0 - 1500.0 / len))
    endif
    if wr_scene == 8 then
        set wr_name = wr_name + " patrolling"
        call IssuePointOrder(wr_unit, "patrol", x * (1.0 - 1500.0 / len), y * (1.0 - 1500.0 / len))
    elseif wr_scene == 9 then
        set wr_name = wr_name + " attacking a point"
        call IssuePointOrder(wr_unit, "attack", x * (1.0 - 1500.0 / len), y * (1.0 - 1500.0 / len))
    elseif wr_scene == 10 then
        set wr_name = wr_name + " holding"
        call IssueImmediateOrder(wr_unit, "holdposition")
    endif
    call CommandAI(Player(1), 3, 'hpea')
    call TimerStart(CreateTimer(), 0.5, false, function WR_Count)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call WR_Clear(Player(1))
    call WR_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', GetStartLocationX(1), GetStartLocationY(1), 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function WR_Order)
    call StartMeleeAI(Player(1), "Scripts\\ai-worker-released.ai")
    call TimerStart(CreateTimer(), 4.0, true, function WR_Begin)
endfunction

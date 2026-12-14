// #1602: what orders a unit without Aatk takes from a script. Lost Temple's centre creeps are removed first. c: a
// Player 0 Footman without Aatk; d: a Player 1 Footman without Aatk 200 east of it; a: an armed Player 0 Footman far
// away, the control. Orders: 0.5 s IssueTargetOrder(c, "attack", d); 1.5 s IssuePointOrder(c, "attack", 200 north);
// 3 s IssueImmediateOrder(c, "holdposition") and (a, "holdposition"); 3.5 s IssueImmediateOrder(c, "stop"); 4 s
// IssueTargetOrder(c, "smart", d). "PROBE api <ms> <order>=<answer> now=<current order>" rows give each answer;
// "PROBE ev <ms> <unit> <i|p|t> <id> <1 when the target is d>" every issued-order event of a Player 0 unit; rows every
// 0.25 s until 5.5 s "PROBE t=<ms> c=<order>/<x>,<y> a=<order>".
// globals
//     unit probe_c = null
//     unit probe_d = null
//     unit probe_a = null
//     integer probe_ms = 0
// endglobals

function Probe_Event takes string kind returns nothing
    local unit u = GetTriggerUnit()
    local string name = "a"
    local string target = "0"
    if u == probe_c then
        set name = "c"
    endif
    if GetOrderTargetUnit() == probe_d then
        set target = "1"
    endif
    call Preload("PROBE ev " + I2S(probe_ms) + " " + name + " " + kind + " " + I2S(GetIssuedOrderId()) + " " + target)
endfunction

function Probe_Immediate takes nothing returns nothing
    call Probe_Event("i")
endfunction

function Probe_Point takes nothing returns nothing
    call Probe_Event("p")
endfunction

function Probe_Target takes nothing returns nothing
    call Probe_Event("t")
endfunction

function Probe_Answer takes string order, boolean ok returns nothing
    local string s = "0"
    if ok then
        set s = "1"
    endif
    call Preload("PROBE api " + I2S(probe_ms) + " " + order + "=" + s + " now=" + I2S(GetUnitCurrentOrder(probe_c)))
endfunction

function Probe_Tick takes nothing returns nothing
    set probe_ms = probe_ms + 250
    if probe_ms == 500 then
        call Probe_Answer("attack-unit", IssueTargetOrder(probe_c, "attack", probe_d))
    elseif probe_ms == 1500 then
        call Probe_Answer("attack-point", IssuePointOrder(probe_c, "attack", GetUnitX(probe_c), GetUnitY(probe_c) + 200.0))
    elseif probe_ms == 3000 then
        call Probe_Answer("hold", IssueImmediateOrder(probe_c, "holdposition"))
        if IssueImmediateOrder(probe_a, "holdposition") then
            call Preload("PROBE api 3000 armed-hold=1 now=" + I2S(GetUnitCurrentOrder(probe_a)))
        else
            call Preload("PROBE api 3000 armed-hold=0 now=" + I2S(GetUnitCurrentOrder(probe_a)))
        endif
    elseif probe_ms == 3500 then
        call Probe_Answer("stop", IssueImmediateOrder(probe_c, "stop"))
    elseif probe_ms == 4000 then
        call Probe_Answer("smart", IssueTargetOrder(probe_c, "smart", probe_d))
    endif
    call Preload("PROBE t=" + I2S(probe_ms) + " c=" + I2S(GetUnitCurrentOrder(probe_c)) + "/" + I2S(R2I(GetUnitX(probe_c))) + "," + I2S(R2I(GetUnitY(probe_c))) + " a=" + I2S(GetUnitCurrentOrder(probe_a)))
    if probe_ms >= 5500 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("disarm-orders.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local trigger ti = CreateTrigger()
    local trigger tp = CreateTrigger()
    local trigger tt = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 2500.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetOwningPlayer(u) == Player(PLAYER_NEUTRAL_AGGRESSIVE) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    set probe_c = CreateUnit(Player(0), 'hfoo', -800.0, 0.0, 0.0)
    call UnitRemoveAbility(probe_c, 'Aatk')
    set probe_d = CreateUnit(Player(1), 'hfoo', -600.0, 0.0, 180.0)
    call UnitRemoveAbility(probe_d, 'Aatk')
    set probe_a = CreateUnit(Player(0), 'hfoo', 1200.0, 0.0, 0.0)
    call TriggerRegisterPlayerUnitEvent(ti, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(ti, function Probe_Immediate)
    call TriggerRegisterPlayerUnitEvent(tp, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(tp, function Probe_Point)
    call TriggerRegisterPlayerUnitEvent(tt, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(tt, function Probe_Target)
    call TimerStart(CreateTimer(), 0.25, true, function Probe_Tick)
endfunction

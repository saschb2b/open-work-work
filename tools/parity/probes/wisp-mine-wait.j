//===========================================================================
// PROBE (issue #2139): Wisps ordered to harvest a Gold Mine that is still being entangled: where they wait and how they
// go in once it is done. Lost Temple without creeps: Player 3 gets a Tree of Life beside its Gold Mine and orders
// "entangle" on it. At 1 s five Wisps are ordered to harvest the unfinished mine, made at these offsets from its centre:
// 0 (0, 500), 1 (0, 140) touching the finished mine's ground, 2 (0, 0) in the middle of it, 3 (400, 0) and
// 4 (-170, 0) in reach of it; Wisp 5 stands at (0, -140) without an order. At 6 s the mine's progress is set to 95 %.
// Rows, each tenth of a second in which a Wisp's row changed:
//   "o <k> <1|0>"  what the order at the unfinished mine returned
//   "w <k> <t> <x> <y> <order> <hidden>"  t seconds, x y offset from the mine's centre, the current order, in the mine
//   "f <t>"  the mine is finished
// Run: tools/oww.py parity tools/parity/probes/wisp-mine-wait.j --record
//
// globals
//         unit wmw_mine = null
//         unit wmw_host = null
//         unit wmw_tree = null
//         unit array wmw_wisp
//         string array wmw_last
//         timer wmw_clock = null
//         integer wmw_ticks = 0
// endglobals
//===========================================================================
function Wmw_Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Wmw_Now takes nothing returns string
    return R2SW(TimerGetElapsed(wmw_clock), 1, 1)
endfunction

function Wmw_Finish takes nothing returns nothing
    call Wmw_Log("f " + Wmw_Now())
endfunction

function Wmw_Make takes integer k, real dx, real dy, boolean go returns nothing
    set wmw_wisp[k] = CreateUnit(Player(3), 'ewsp', GetUnitX(wmw_host) + dx, GetUnitY(wmw_host) + dy, 270.0)
    set wmw_last[k] = ""
    if go then
        if IssueTargetOrder(wmw_wisp[k], "harvest", wmw_host) then
            call Wmw_Log("o " + I2S(k) + " 1")
        else
            call Wmw_Log("o " + I2S(k) + " 0")
        endif
    endif
endfunction

function Wmw_Tick takes nothing returns nothing
    local integer k = 0
    local string s
    set wmw_ticks = wmw_ticks + 1
    if wmw_ticks == 10 then
        call Wmw_Make(0, 0.0, 500.0, true)
        call Wmw_Make(1, 0.0, 140.0, true)
        call Wmw_Make(2, 0.0, 0.0, true)
        call Wmw_Make(3, 400.0, 0.0, true)
        call Wmw_Make(4, -170.0, 0.0, true)
        call Wmw_Make(5, 0.0, -140.0, false)
    endif
    if wmw_ticks == 60 then
        call UnitSetConstructionProgress(wmw_host, 95)
    endif
    loop
        exitwhen k > 5 or wmw_wisp[k] == null
        set s = I2S(R2I(GetUnitX(wmw_wisp[k]) - GetUnitX(wmw_host))) + " " + I2S(R2I(GetUnitY(wmw_wisp[k]) - GetUnitY(wmw_host)))
        set s = s + " " + I2S(GetUnitCurrentOrder(wmw_wisp[k]))
        if IsUnitHidden(wmw_wisp[k]) then
            set s = s + " in"
        endif
        if s != wmw_last[k] then
            set wmw_last[k] = s
            call Wmw_Log("w " + I2S(k) + " " + Wmw_Now() + " " + s)
        endif
        set k = k + 1
    endloop
    if wmw_ticks >= 200 then
        call PauseTimer(GetExpiredTimer())
        call Wmw_Log("done S end")
        call PreloadGenEnd("wispwait2139.txt")
    endif
endfunction

function Wmw_IsMine takes nothing returns boolean
    return GetUnitTypeId(GetFilterUnit()) == 'ngol'
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local real best = 100000.0
    local real d
    local location start = GetStartLocationLoc(3)
    local location at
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
    call GroupEnumUnitsInRangeOfLoc(g, start, 2500.0, Condition(function Wmw_IsMine))
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        set at = GetUnitLoc(u)
        set d = DistanceBetweenPoints(start, at)
        if d < best then
            set best = d
            set wmw_mine = u
        endif
        call RemoveLocation(at)
    endloop
    set at = MeleeGetProjectedLoc(GetUnitLoc(wmw_mine), start, 650.0, 0.0)
    set at = MeleeGetLocWithinRect(at, GetRectFromCircleBJ(GetUnitLoc(wmw_mine), 3.5 * 128.0))
    set wmw_tree = CreateUnitAtLoc(Player(3), 'etol', at, 270.0)
    call IssueTargetOrder(wmw_tree, "entangle", wmw_mine)
    call GroupEnumUnitsOfPlayer(g, Player(3), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) == 'egol' then
            set wmw_host = u
        endif
    endloop
    call DestroyGroup(g)
    call Wmw_Log("m " + I2S(R2I(GetUnitX(wmw_host))) + " " + I2S(R2I(GetUnitY(wmw_host))) + " tree " + I2S(R2I(GetUnitX(wmw_tree) - GetUnitX(wmw_host))) + " " + I2S(R2I(GetUnitY(wmw_tree) - GetUnitY(wmw_host))))
    call TriggerRegisterUnitEvent(t, wmw_host, EVENT_UNIT_CONSTRUCT_FINISH)
    call TriggerAddAction(t, function Wmw_Finish)
    set wmw_clock = CreateTimer()
    call TimerStart(wmw_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.1, true, function Wmw_Tick)
endfunction

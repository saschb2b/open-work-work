// What holds back a computer's AI from gathering its new Footmen at its home with AImove (#2139): another one far from
// the home, paused or hidden, and what frees it. Units are made half a second into a game second and stopped, 700 or
// 1200 from the home, the middle of the hall and the mine. A row holds each order with the seconds since the unit was
// made and its distance to the home then; points are relative to the start.
// Run with: python3 tools/oww.py parity ai-gather-held --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-gather-held.ai=tools/parity/probes/ai-gather-held.ai
// globals
//     integer gr_n = 0
//     integer gr_scene = 0
//     unit array gr_unit
//     string array gr_name
//     string array gr_seen
//     real gr_hx = 0.0
//     real gr_hy = 0.0
//     real gr_dx = 0.0
//     real gr_dy = 0.0
//     real gr_from = 0.0
//     timer gr_clock = null
//     string gr_new = ""
// endglobals

function GR_Clear takes player p returns nothing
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

function GR_Away takes unit u returns integer
    local real x = GetUnitX(u) - gr_hx
    local real y = GetUnitY(u) - gr_hy
    return R2I(SquareRoot(x * x + y * y))
endfunction

function GR_At takes real x, real y returns string
    return "(" + I2S(R2I(x - GetStartLocationX(1))) + " " + I2S(R2I(y - GetStartLocationY(1))) + ")"
endfunction

function GR_Order takes nothing returns nothing
    local integer i = 1
    local string s = OrderId2String(GetIssuedOrderId())
    if s == null or s == "" then
        set s = I2S(GetIssuedOrderId())
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + GR_At(GetOrderPointX(), GetOrderPointY())
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER and GetOrderTarget() != null then
        set s = s + GR_At(GetWidgetX(GetOrderTarget()), GetWidgetY(GetOrderTarget()))
    endif
    set gr_new = gr_new + " " + s
    loop
        exitwhen i > gr_n
        if gr_unit[i] == GetTriggerUnit() then
            set gr_seen[i] = gr_seen[i] + " " + s + "@" + R2SW(TimerGetElapsed(gr_clock) - gr_from, 1, 1) + "/" + I2S(GR_Away(gr_unit[i]))
        endif
        set i = i + 1
    endloop
endfunction

function GR_Make takes string name, integer id, real away returns unit
    local integer n = gr_n - 3
    set gr_n = gr_n + 1
    set gr_name[gr_n] = name
    set gr_seen[gr_n] = ""
    set gr_new = ""
    set gr_unit[gr_n] = CreateUnit(Player(1), id, gr_hx + away * gr_dx - 80.0 * n * gr_dy, gr_hy + away * gr_dy + 80.0 * n * gr_dx, 270.0)
    set gr_seen[gr_n] = gr_new + " from " + I2S(GR_Away(gr_unit[gr_n]))
    return gr_unit[gr_n]
endfunction

function GR_Free takes nothing returns nothing
    if gr_scene == 1 then
        call RemoveGuardPosition(gr_unit[2])
    elseif gr_scene == 2 then
        call PauseUnit(gr_unit[2], false)
    elseif gr_scene == 3 then
        call ShowUnit(gr_unit[2], true)
    elseif gr_scene == 5 then
        call KillUnit(gr_unit[2])
    elseif gr_scene == 6 then
        call SetUnitPosition(gr_unit[2], gr_hx + 600.0 * gr_dx, gr_hy + 600.0 * gr_dy)
    endif
endfunction

function GR_Report takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > gr_n
        call Preload("PROBE scene " + I2S(gr_scene) + " " + gr_name[i] + ":" + gr_seen[i] + " at last " + GR_At(GetUnitX(gr_unit[i]), GetUnitY(gr_unit[i])) + " " + OrderId2String(GetUnitCurrentOrder(gr_unit[i])))
        set i = i + 1
    endloop
    set gr_n = 0
    call GR_Clear(Player(1))
endfunction

function GR_Begin takes nothing returns nothing
    local unit u
    set gr_scene = gr_scene + 1
    set gr_from = TimerGetElapsed(gr_clock)
    if gr_scene < 8 then
        call IssueImmediateOrder(GR_Make("near, stopped", 'hfoo', 700.0), "stop")
        call TimerStart(CreateTimer(), 2.7, false, function GR_Free)
    endif
    if gr_scene == 1 then
        call IssueImmediateOrder(GR_Make("far, stopped, released at 2.7 s", 'hfoo', 1200.0), "stop")
    elseif gr_scene == 2 then
        call PauseUnit(GR_Make("near, paused until 2.7 s", 'hfoo', 700.0), true)
    elseif gr_scene == 3 then
        call ShowUnit(GR_Make("near, hidden until 2.7 s", 'hfoo', 700.0), false)
    elseif gr_scene == 4 then
        call GR_Make("far Peasant", 'hpea', 1200.0)
        call IssueImmediateOrder(GR_Make("far, released, stopped", 'hfoo', 1200.0), "stop")
        call RemoveGuardPosition(gr_unit[gr_n])
    elseif gr_scene == 5 then
        call IssueImmediateOrder(GR_Make("far, stopped, killed at 2.7 s", 'hfoo', 1200.0), "stop")
    elseif gr_scene == 6 then
        call IssueImmediateOrder(GR_Make("far, stopped, brought near at 2.7 s", 'hfoo', 1200.0), "stop")
    elseif gr_scene == 7 then
        call CommandAI(Player(1), 1, 0)
        call GR_Make("far Ghoul, taken to wood", 'ugho', 1200.0)
        call ShowUnit(GR_Make("far Peasant, hidden", 'hpea', 1200.0), false)
    else
        call Preload("PROBE done S end")
        call PreloadGenEnd("ai-gather-held.txt")
        return
    endif
    call TimerStart(CreateTimer(), 6.0, false, function GR_Report)
endfunction

function GR_First takes nothing returns nothing
    call GR_Begin()
    call TimerStart(CreateTimer(), 8.0, true, function GR_Begin)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local real x = GetStartLocationX(1)
    local real y = GetStartLocationY(1)
    local real len = SquareRoot(x * x + y * y)
    set gr_dx = -x / len
    set gr_dy = -y / len
    set gr_hx = x + 256.0
    set gr_hy = y + 288.0
    if x < 0.0 then
        set gr_hx = x - 320.0
        set gr_hy = y - 224.0
    endif
    set gr_clock = CreateTimer()
    call TimerStart(gr_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("PROBE start " + I2S(R2I(x)) + " " + I2S(R2I(y)))
    call GR_Clear(Player(1))
    call GR_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', x, y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function GR_Order)
    call StartMeleeAI(Player(1), "Scripts\\ai-gather-held.ai")
    call TimerStart(CreateTimer(), 3.5, false, function GR_First)
endfunction

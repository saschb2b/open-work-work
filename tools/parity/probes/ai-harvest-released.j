// Which of a computer's workers its script's harvest passes take (#2139). Workers are made one second before a pass,
// some hidden (ShowUnit), some released (RemoveGuardPosition), some walking on a script's own order. A row names what
// the worker was ordered to do in the five seconds after that, and whether it left its place.
// Run with: python3 tools/oww.py parity ai-harvest-released --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-harvest-released.ai=tools/parity/probes/ai-harvest-released.ai
// globals
//     integer hr_n = 0
//     integer hr_scene = 0
//     unit array hr_unit
//     string array hr_name
//     string array hr_seen
//     real array hr_x
//     real array hr_y
//     real hr_gx = 0.0
//     real hr_gy = 0.0
// endglobals

function HR_Clear takes player p returns nothing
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

function HR_Order takes nothing returns nothing
    local integer i = 1
    local string s = OrderId2String(GetIssuedOrderId())
    if s == null or s == "" then
        set s = I2S(GetIssuedOrderId())
    endif
    loop
        exitwhen i > hr_n
        if hr_unit[i] == GetTriggerUnit() then
            set hr_seen[i] = hr_seen[i] + " " + s
        endif
        set i = i + 1
    endloop
endfunction

function HR_Make takes string name, integer id, boolean hide, boolean release, boolean walk returns nothing
    local real x = GetStartLocationX(1) + 500.0 * ((hr_gx - GetStartLocationX(1)) / 1500.0) + 64.0 * (ModuloInteger(hr_n, 6) - 3)
    local real y = GetStartLocationY(1) + 500.0 * ((hr_gy - GetStartLocationY(1)) / 1500.0) + 64.0 * (hr_n / 6)
    local unit u = CreateUnit(Player(1), id, x, y, 270.0)
    set hr_n = hr_n + 1
    set hr_unit[hr_n] = u
    set hr_name[hr_n] = name
    set hr_seen[hr_n] = ""
    set hr_x[hr_n] = GetUnitX(u)
    set hr_y[hr_n] = GetUnitY(u)
    call SetUnitMoveSpeed(u, 100.0)
    if hide then
        call ShowUnit(u, false)
    endif
    if release then
        call RemoveGuardPosition(u)
    endif
    if walk then
        call IssuePointOrder(u, "move", hr_gx, hr_gy)
    endif
endfunction

function HR_Kind takes string name, integer id returns nothing
    call HR_Make(name, id, false, false, false)
    call HR_Make(name + " hidden", id, true, false, false)
    call HR_Make(name + " released", id, false, true, false)
    call HR_Make(name + " hidden released", id, true, true, false)
    call HR_Make(name + " walking", id, false, false, true)
    call HR_Make(name + " hidden walking", id, true, false, true)
    call HR_Make(name + " released walking", id, false, true, true)
    call HR_Make(name + " hidden released walking", id, true, true, true)
endfunction

// One worker per order that a script can give it other than gathering, and what gives it back.
function HR_Orders takes nothing returns nothing
    local real x = hr_gx
    local real y = hr_gy
    call HR_Make("after a short walk", 'hpea', false, false, false)
    call IssuePointOrder(hr_unit[hr_n], "move", hr_x[hr_n] + 0.1 * (x - hr_x[hr_n]), hr_y[hr_n] + 0.1 * (y - hr_y[hr_n]))
    call HR_Make("holding", 'hpea', false, false, false)
    call IssueImmediateOrder(hr_unit[hr_n], "holdposition")
    call HR_Make("stopped", 'hpea', false, false, false)
    call IssueImmediateOrder(hr_unit[hr_n], "stop")
    call HR_Make("patrolling", 'hpea', false, false, false)
    call IssuePointOrder(hr_unit[hr_n], "patrol", x, y)
    call HR_Make("attacking a point", 'hpea', false, false, false)
    call IssuePointOrder(hr_unit[hr_n], "attack", x, y)
    call HR_Make("released and recycled", 'hpea', false, true, false)
    call RecycleGuardPosition(hr_unit[hr_n])
    call HR_Make("Wisp released and recycled", 'ewsp', false, true, false)
    call RecycleGuardPosition(hr_unit[hr_n])
    call HR_Make("hidden and shown", 'hpea', true, false, false)
    call ShowUnit(hr_unit[hr_n], true)
    call HR_Make("released, holding", 'hpea', false, true, false)
    call IssueImmediateOrder(hr_unit[hr_n], "holdposition")
    call HR_Make("hidden, stopped", 'hpea', true, false, false)
    call IssueImmediateOrder(hr_unit[hr_n], "stop")
    call HR_Make("Ghoul patrolling", 'ugho', false, false, false)
    call IssuePointOrder(hr_unit[hr_n], "patrol", x, y)
    call HR_Make("Ghoul attacking a point", 'ugho', false, false, false)
    call IssuePointOrder(hr_unit[hr_n], "attack", x, y)
    call HR_Make("Ghoul hidden, attacking a point", 'ugho', true, false, false)
    call IssuePointOrder(hr_unit[hr_n], "attack", x, y)
endfunction

function HR_Report takes nothing returns nothing
    local integer i = 1
    local string s
    local real dx
    local real dy
    loop
        exitwhen i > hr_n
        set dx = GetUnitX(hr_unit[i]) - hr_x[i]
        set dy = GetUnitY(hr_unit[i]) - hr_y[i]
        set s = " stayed"
        if dx * dx + dy * dy > 10000.0 then
            set s = " went"
        endif
        call Preload("PROBE scene " + I2S(hr_scene) + " " + hr_name[i] + ":" + hr_seen[i] + s)
        set i = i + 1
    endloop
    set hr_n = 0
    call HR_Clear(Player(1))
endfunction

function HR_Begin takes nothing returns nothing
    set hr_scene = hr_scene + 1
    if hr_scene == 1 then
        call HR_Kind("Peasant wood", 'hpea')
    elseif hr_scene == 2 then
        call HR_Kind("Wisp wood", 'ewsp')
    elseif hr_scene == 3 then
        call HR_Kind("Ghoul wood", 'ugho')
    elseif hr_scene == 4 then
        call HR_Orders()
    elseif hr_scene == 5 then
        call CommandAI(Player(1), 1, 0)
        call HR_Kind("Peasant gold", 'hpea')
    else
        call Preload("PROBE done S end")
        call PreloadGenEnd("ai-harvest-released.txt")
        return
    endif
    call TimerStart(CreateTimer(), 5.0, false, function HR_Report)
endfunction

function HR_First takes nothing returns nothing
    call HR_Begin()
    call TimerStart(CreateTimer(), 7.0, true, function HR_Begin)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local real x = GetStartLocationX(1)
    local real y = GetStartLocationY(1)
    local real len = SquareRoot(x * x + y * y)
    set hr_gx = x - 1500.0 * x / len
    set hr_gy = y - 1500.0 * y / len
    call PreloadGenClear()
    call PreloadGenStart()
    call HR_Clear(Player(1))
    call HR_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', x, y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function HR_Order)
    call StartMeleeAI(Player(1), "Scripts\\ai-harvest-released.ai")
    call TimerStart(CreateTimer(), 3.5, false, function HR_First)
endfunction

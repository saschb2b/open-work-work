// Which of a computer's Footmen its script's AddAssault and AddDefenders take (#2139): some hidden (ShowUnit), some
// released (RemoveGuardPosition), some walking on a script's own order. A row names what each was ordered to do in the
// three seconds after the call, and whether it left its place.
// Run with: python3 tools/oww.py parity ai-assault-released --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-assault-released.ai=tools/parity/probes/ai-assault-released.ai
// globals
//     integer ar_n = 0
//     integer ar_scene = 0
//     unit array ar_unit
//     string array ar_name
//     string array ar_seen
//     real array ar_x
//     real array ar_y
//     real ar_gx = 0.0
//     real ar_gy = 0.0
// endglobals

function AR_Clear takes player p returns nothing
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

function AR_Order takes nothing returns nothing
    local integer i = 1
    local string s = OrderId2String(GetIssuedOrderId())
    if s == null or s == "" then
        set s = I2S(GetIssuedOrderId())
    endif
    loop
        exitwhen i > ar_n
        if ar_unit[i] == GetTriggerUnit() then
            set ar_seen[i] = ar_seen[i] + " " + s
        endif
        set i = i + 1
    endloop
endfunction

function AR_Make takes string name, boolean hide, boolean release, boolean walk returns nothing
    local real x = GetStartLocationX(1) + 900.0 * ((ar_gx - GetStartLocationX(1)) / 1500.0) + 96.0 * (ModuloInteger(ar_n, 6) - 3)
    local real y = GetStartLocationY(1) + 900.0 * ((ar_gy - GetStartLocationY(1)) / 1500.0) + 96.0 * (ar_n / 6)
    local unit u = CreateUnit(Player(1), 'hfoo', x, y, 270.0)
    set ar_n = ar_n + 1
    set ar_unit[ar_n] = u
    set ar_name[ar_n] = name
    set ar_seen[ar_n] = ""
    call SetUnitMoveSpeed(u, 100.0)
    if hide then
        call ShowUnit(u, false)
    endif
    if release then
        call RemoveGuardPosition(u)
    endif
    if walk then
        call IssuePointOrder(u, "move", ar_gx, ar_gy)
    endif
endfunction

function AR_Report takes nothing returns nothing
    local integer i = 1
    local string s
    local real dx
    local real dy
    loop
        exitwhen i > ar_n
        set dx = GetUnitX(ar_unit[i]) - ar_x[i]
        set dy = GetUnitY(ar_unit[i]) - ar_y[i]
        set s = " stayed"
        if dx * dx + dy * dy > 10000.0 then
            set s = " went"
        endif
        call Preload("PROBE scene " + I2S(ar_scene) + " " + ar_name[i] + ":" + ar_seen[i] + s)
        set i = i + 1
    endloop
    set ar_n = 0
    call AR_Clear(Player(1))
endfunction

function AR_Go takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > ar_n
        set ar_seen[i] = ar_seen[i] + " |"
        set ar_x[i] = GetUnitX(ar_unit[i])
        set ar_y[i] = GetUnitY(ar_unit[i])
        set i = i + 1
    endloop
    call CommandAI(Player(1), ar_scene, 0)
    call TimerStart(CreateTimer(), 3.0, false, function AR_Report)
endfunction

function AR_Begin takes nothing returns nothing
    set ar_scene = ar_scene + 1
    if ar_scene > 2 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("ai-assault-released.txt")
        return
    endif
    call AR_Make("plain", false, false, false)
    call AR_Make("hidden", true, false, false)
    call AR_Make("released", false, true, false)
    call AR_Make("hidden released", true, true, false)
    call AR_Make("walking", false, false, true)
    call AR_Make("hidden walking", true, false, true)
    call AR_Make("released walking", false, true, true)
    call AR_Make("hidden released walking", true, true, true)
    call AR_Make("released and recycled", false, true, false)
    call RecycleGuardPosition(ar_unit[ar_n])
    call TimerStart(CreateTimer(), 1.0, false, function AR_Go)
endfunction

function AR_First takes nothing returns nothing
    call AR_Begin()
    call TimerStart(CreateTimer(), 7.0, true, function AR_Begin)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local real x = GetStartLocationX(1)
    local real y = GetStartLocationY(1)
    local real len = SquareRoot(x * x + y * y)
    set ar_gx = x - 1500.0 * x / len
    set ar_gy = y - 1500.0 * y / len
    call PreloadGenClear()
    call PreloadGenStart()
    call AR_Clear(Player(1))
    call AR_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', x, y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function AR_Order)
    call StartMeleeAI(Player(1), "Scripts\\ai-assault-released.ai")
    call TimerStart(CreateTimer(), 3.0, false, function AR_First)
endfunction

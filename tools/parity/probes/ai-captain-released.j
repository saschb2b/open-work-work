// What becomes of an attack captain's Footman that a script takes over (#2139): released with RemoveGuardPosition, hidden,
// sent elsewhere, and released units given back with RecycleGuardPosition. The group's size and each unit's orders.
// Run with: python3 tools/oww.py parity ai-captain-released --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-released.ai=tools/parity/probes/ai-captain-released.ai
// globals
//     integer cr_n = 0
//     integer cr_step = 0
//     unit array cr_unit
//     string array cr_name
//     string array cr_seen
//     string cr_new = ""
//     real cr_hx = 0.0
//     real cr_hy = 0.0
//     real cr_len = 0.0
// endglobals

function CR_Clear takes player p returns nothing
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

function CR_Order takes nothing returns nothing
    local integer i = 1
    local string s = OrderId2String(GetIssuedOrderId())
    if s == null or s == "" then
        set s = I2S(GetIssuedOrderId())
    endif
    set cr_new = cr_new + " " + s
    loop
        exitwhen i > cr_n
        if cr_unit[i] == GetTriggerUnit() then
            set cr_seen[i] = cr_seen[i] + " " + s
        endif
        set i = i + 1
    endloop
endfunction

function CR_Make takes string name returns nothing
    local real x = cr_hx * (1.0 - 700.0 / cr_len) + 96.0 * (ModuloInteger(cr_n, 4) - 2)
    local real y = cr_hy * (1.0 - 700.0 / cr_len) + 96.0 * (cr_n / 4)
    set cr_n = cr_n + 1
    set cr_new = ""
    set cr_unit[cr_n] = CreateUnit(Player(1), 'hfoo', x, y, 270.0)
    set cr_name[cr_n] = name
    set cr_seen[cr_n] = cr_new + " |"
endfunction

// The group's size and the orders each one got since the last report.
function CR_Report takes string what returns nothing
    local integer i = 1
    call Preload("PROBE " + what + ": group " + I2S(GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)))
    loop
        exitwhen i > cr_n
        call Preload("PROBE " + what + ", " + cr_name[i] + ":" + cr_seen[i])
        set cr_seen[i] = ""
        set i = i + 1
    endloop
endfunction

function CR_Away takes integer i returns nothing
    call IssuePointOrder(cr_unit[i], "move", cr_hx, cr_hy)
endfunction

function CR_Step takes nothing returns nothing
    set cr_step = cr_step + 1
    if cr_step == 1 then
        call CommandAI(Player(1), 1, 0)
    elseif cr_step == 5 then
        call CR_Report("under way")
        call RemoveGuardPosition(cr_unit[2])
        call RemoveGuardPosition(cr_unit[3])
        call CR_Away(3)
        call ShowUnit(cr_unit[4], false)
        call CR_Away(5)
        call RemoveGuardPosition(cr_unit[6])
        call IssueImmediateOrder(cr_unit[6], "holdposition")
        call RemoveGuardPosition(cr_unit[7])
        call RecycleGuardPosition(cr_unit[7])
    elseif cr_step == 9 then
        call CR_Report("four seconds after")
        call RecycleGuardPosition(cr_unit[2])
        call RecycleGuardPosition(cr_unit[3])
        call RecycleGuardPosition(cr_unit[6])
    elseif cr_step == 13 then
        call CR_Report("four seconds after the recycling")
        call Preload("PROBE done S end")
        call PreloadGenEnd("ai-captain-released.txt")
    endif
endfunction

function CR_First takes nothing returns nothing
    call CR_Make("untouched")
    call CR_Make("released")
    call CR_Make("released, sent home")
    call CR_Make("hidden")
    call CR_Make("sent home")
    call CR_Make("released, holding")
    call CR_Make("released and recycled")
    call CR_Make("untouched too")
    call TimerStart(CreateTimer(), 1.0, true, function CR_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set cr_hx = GetStartLocationX(1)
    set cr_hy = GetStartLocationY(1)
    set cr_len = SquareRoot(cr_hx * cr_hx + cr_hy * cr_hy)
    call PreloadGenClear()
    call PreloadGenStart()
    call CR_Clear(Player(1))
    call CR_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', cr_hx, cr_hy, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CR_Order)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-released.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CR_First)
endfunction

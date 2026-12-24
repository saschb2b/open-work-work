// What a Wisp does when its tree is gone (#3431), and which tree it takes next. Every scene has its own player.
// A at work, its tree falls at 5 s, others 384 and 512 away. B on its way, its tree falls at 1 s, one behind it.
// C at work, its tree falls at 5 s, the next one 1100 away. D autoharvestlumber, the nearest tree behind a long wall of
// pathing blockers, one farther off in the open. E at work, its tree falls at 5 s, the next nearest behind such a wall.
// F two Wisps sent to one tree, another one 384 beside it. Row: seconds, scene, the place, the order and the lumber,
// whenever the order or walking changes, and every order a script hears with its tree.
// Run: tools/oww.py parity wisp-tree-dies --ensure --stock MAP (a flat map)
//
// globals
//     integer wtd_age = 0
//     unit array wtd_u
//     destructable array wtd_d
//     real array wtd_x
//     real array wtd_y
//     boolean array wtd_moved
//     integer array wtd_order
//     string array wtd_name
// endglobals

function WTD_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function WTD_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function WTD_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("wisp-tree-dies.txt")
endfunction

function WTD_Tree takes real x, real y returns destructable
    return CreateDestructable('LTlt', x, y, 270.0, 1.0, 0)
endfunction

function WTD_Wall takes real x, real y returns nothing
    local integer i = -4
    loop
        exitwhen i > 4
        call CreateDestructable('YTpc', x + 128.0 * i, y, 270.0, 1.0, 0)
        set i = i + 1
    endloop
endfunction

function WTD_Say takes integer k, string s returns nothing
    call Preload("PROBE " + R2SW(0.1 * wtd_age, 1, 1) + " " + wtd_name[k] + " " + s)
endfunction

function WTD_Place takes real x, real y returns string
    return "(" + I2S(R2I(x)) + ", " + I2S(R2I(y)) + ")"
endfunction

function WTD_Heard takes nothing returns nothing
    local integer k = GetPlayerId(GetTriggerPlayer())
    local string who = ""
    local string at = ""
    if GetTriggerUnit() != wtd_u[k] then
        set who = "the other "
    endif
    if GetOrderTargetDestructable() != null then
        set at = " at the tree " + WTD_Place(GetDestructableX(GetOrderTargetDestructable()), GetDestructableY(GetOrderTargetDestructable()))
    endif
    call WTD_Say(k, who + "hears " + OrderId2String(GetIssuedOrderId()) + "/" + I2S(GetIssuedOrderId()) + at)
endfunction

function WTD_Step takes nothing returns nothing
    local integer k = 0
    local boolean moved
    set wtd_age = wtd_age + 1
    if wtd_age == 10 then
        call KillDestructable(wtd_d[1])
    elseif wtd_age == 50 then
        call KillDestructable(wtd_d[0])
        call KillDestructable(wtd_d[2])
        call KillDestructable(wtd_d[4])
    endif
    loop
        exitwhen k > 5
        set moved = GetUnitX(wtd_u[k]) != wtd_x[k] or GetUnitY(wtd_u[k]) != wtd_y[k]
        if moved != wtd_moved[k] or GetUnitCurrentOrder(wtd_u[k]) != wtd_order[k] then
            set wtd_moved[k] = moved
            set wtd_order[k] = GetUnitCurrentOrder(wtd_u[k])
            call WTD_Say(k, WTD_Place(GetUnitX(wtd_u[k]), GetUnitY(wtd_u[k])) + " order " + OrderId2String(wtd_order[k]) + " walks " + WTD_B(moved) + " lumber " + I2S(GetPlayerState(Player(k), PLAYER_STATE_RESOURCE_LUMBER)))
        endif
        set wtd_x[k] = GetUnitX(wtd_u[k])
        set wtd_y[k] = GetUnitY(wtd_u[k])
        set k = k + 1
    endloop
    if wtd_age >= 200 then
        call PauseTimer(GetExpiredTimer())
        call WTD_End()
    endif
endfunction

function WTD_Wisp takes integer k, string name, real x, real y returns nothing
    set wtd_name[k] = name
    call SetPlayerState(Player(k), PLAYER_STATE_RESOURCE_LUMBER, 0)
    set wtd_u[k] = CreateUnit(Player(k), 'ewsp', x, y, 0.0)
    set wtd_x[k] = GetUnitX(wtd_u[k])
    set wtd_y[k] = GetUnitY(wtd_u[k])
endfunction

function WTD_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer k = 0
    loop
        exitwhen k > 5
        call TriggerRegisterPlayerUnitEvent(t, Player(k), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(k), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
        set k = k + 1
    endloop
    call TriggerAddAction(t, function WTD_Heard)
    set wtd_d[0] = WTD_Tree(-1984.0, 1984.0)
    call WTD_Tree(-1984.0, 1600.0)
    call WTD_Tree(-1984.0, 2496.0)
    call WTD_Wisp(0, "A", -2240.0, 1984.0)
    call IssueTargetOrder(wtd_u[0], "harvest", wtd_d[0])
    set wtd_d[1] = WTD_Tree(832.0, 1984.0)
    call WTD_Tree(-448.0, 1984.0)
    call WTD_Wisp(1, "B", 0.0, 1984.0)
    call IssueTargetOrder(wtd_u[1], "harvest", wtd_d[1])
    set wtd_d[2] = WTD_Tree(1984.0, 1984.0)
    call WTD_Tree(1984.0, 896.0)
    call WTD_Wisp(2, "C", 1792.0, 1984.0)
    call IssueTargetOrder(wtd_u[2], "harvest", wtd_d[2])
    call WTD_Wall(-1984.0, -192.0)
    call WTD_Tree(-1984.0, -384.0)
    call WTD_Tree(-1984.0, 640.0)
    call WTD_Wisp(3, "D", -1984.0, 0.0)
    call IssueImmediateOrder(wtd_u[3], "autoharvestlumber")
    call WTD_Wall(0.0, -192.0)
    call WTD_Tree(0.0, -384.0)
    call WTD_Tree(0.0, 640.0)
    set wtd_d[4] = WTD_Tree(0.0, 0.0)
    call WTD_Wisp(4, "E", 192.0, 0.0)
    call IssueTargetOrder(wtd_u[4], "harvest", wtd_d[4])
    set wtd_d[5] = WTD_Tree(1984.0, -1984.0)
    call WTD_Tree(1984.0, -1600.0)
    call IssueTargetOrder(CreateUnit(Player(5), 'ewsp', 2240.0, -1984.0, 0.0), "harvest", wtd_d[5])
    call WTD_Wisp(5, "F", 1280.0, -1984.0)
    call IssueTargetOrder(wtd_u[5], "harvest", wtd_d[5])
    call TimerStart(CreateTimer(), 0.1, true, function WTD_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function WTD_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function WTD_Run)
endfunction

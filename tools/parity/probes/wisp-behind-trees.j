// What a Wisp does with a tree it cannot get to (#3431). Every scene has its own player, so its lumber is its own:
// A the middle of a closed block of nine trees, by harvest. B the same by smart. C a tree in a ring of pathing blockers,
// no other tree within 1200. D as C with a free tree 700 away. E a Wisp inside a ring of trees sent to a tree outside.
// F a Peasant with the block, G the back tree of two closed rows. H a tree another Wisp works on, a free one beside it.
// Row: seconds, scene, the place, the order and the player's lumber, whenever the order, the lumber or walking changes.
// Run: tools/oww.py parity wisp-behind-trees --ensure --stock MAP (a flat map)
//
// globals
//     integer wbt_age = 0
//     unit array wbt_u
//     destructable array wbt_d
//     real array wbt_x
//     real array wbt_y
//     boolean array wbt_moved
//     integer array wbt_order
//     integer array wbt_wood
//     string array wbt_name
// endglobals

function WBT_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function WBT_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function WBT_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("wisp-behind-trees.txt")
endfunction

function WBT_Tree takes real x, real y returns destructable
    return CreateDestructable('LTlt', x, y, 270.0, 1.0, 0)
endfunction

function WBT_Ring takes integer id, real x, real y returns nothing
    local integer i = -1
    local integer j
    loop
        exitwhen i > 1
        set j = -1
        loop
            exitwhen j > 1
            if i != 0 or j != 0 then
                call CreateDestructable(id, x + 128.0 * i, y + 128.0 * j, 270.0, 1.0, 0)
            endif
            set j = j + 1
        endloop
        set i = i + 1
    endloop
endfunction

function WBT_Note takes integer k returns nothing
    call Preload("PROBE " + R2SW(0.1 * wbt_age, 1, 1) + " " + wbt_name[k] + " (" + I2S(R2I(GetUnitX(wbt_u[k]))) + ", " + I2S(R2I(GetUnitY(wbt_u[k]))) + ") order " + OrderId2String(wbt_order[k]) + " walks " + WBT_B(wbt_moved[k]) + " lumber " + I2S(wbt_wood[k]))
endfunction

function WBT_Step takes nothing returns nothing
    local integer k = 0
    local boolean moved
    set wbt_age = wbt_age + 1
    loop
        exitwhen k > 7
        set moved = GetUnitX(wbt_u[k]) != wbt_x[k] or GetUnitY(wbt_u[k]) != wbt_y[k]
        if moved != wbt_moved[k] or GetUnitCurrentOrder(wbt_u[k]) != wbt_order[k] or GetPlayerState(Player(k), PLAYER_STATE_RESOURCE_LUMBER) != wbt_wood[k] then
            set wbt_moved[k] = moved
            set wbt_order[k] = GetUnitCurrentOrder(wbt_u[k])
            set wbt_wood[k] = GetPlayerState(Player(k), PLAYER_STATE_RESOURCE_LUMBER)
            call WBT_Note(k)
        endif
        set wbt_x[k] = GetUnitX(wbt_u[k])
        set wbt_y[k] = GetUnitY(wbt_u[k])
        set k = k + 1
    endloop
    if wbt_age >= 600 then
        call PauseTimer(GetExpiredTimer())
        call WBT_End()
    endif
endfunction

function WBT_Scene takes integer k, string name, integer id, real x, real y, string order returns nothing
    set wbt_name[k] = name
    call SetPlayerState(Player(k), PLAYER_STATE_RESOURCE_LUMBER, 0)
    set wbt_u[k] = CreateUnit(Player(k), id, x, y, 0.0)
    set wbt_x[k] = GetUnitX(wbt_u[k])
    set wbt_y[k] = GetUnitY(wbt_u[k])
    call Preload("PROBE " + name + " starts at (" + I2S(R2I(wbt_x[k])) + ", " + I2S(R2I(wbt_y[k])) + ") tree (" + I2S(R2I(GetDestructableX(wbt_d[k]))) + ", " + I2S(R2I(GetDestructableY(wbt_d[k]))) + ") takes the order " + WBT_B(IssueTargetOrder(wbt_u[k], order, wbt_d[k])))
endfunction

function WBT_Run takes nothing returns nothing
    call WBT_Ring('LTlt', -1984.0, 1984.0)
    set wbt_d[0] = WBT_Tree(-1984.0, 1984.0)
    call WBT_Scene(0, "A", 'ewsp', -2496.0, 1984.0, "harvest")
    call WBT_Ring('LTlt', 0.0, 1984.0)
    set wbt_d[1] = WBT_Tree(0.0, 1984.0)
    call WBT_Scene(1, "B", 'ewsp', -512.0, 2048.0, "smart")
    call WBT_Ring('YTpc', 1984.0, 1984.0)
    set wbt_d[2] = WBT_Tree(1984.0, 1984.0)
    call WBT_Scene(2, "C", 'ewsp', 1472.0, 1984.0, "harvest")
    call WBT_Ring('YTpc', -1984.0, 0.0)
    set wbt_d[3] = WBT_Tree(-1984.0, 0.0)
    call WBT_Tree(-1984.0, -704.0)
    call WBT_Scene(3, "D", 'ewsp', -2496.0, 0.0, "harvest")
    call WBT_Ring('LTlt', 0.0, 0.0)
    set wbt_d[4] = WBT_Tree(640.0, 0.0)
    call WBT_Scene(4, "E", 'ewsp', 0.0, 0.0, "harvest")
    call WBT_Ring('LTlt', 1984.0, 0.0)
    set wbt_d[5] = WBT_Tree(1984.0, 0.0)
    call WBT_Scene(5, "F", 'hpea', 1472.0, 0.0, "harvest")
    call WBT_Tree(-1984.0, -2112.0)
    call WBT_Tree(-1984.0, -1984.0)
    call WBT_Tree(-1984.0, -1856.0)
    call WBT_Tree(-1856.0, -2112.0)
    set wbt_d[6] = WBT_Tree(-1856.0, -1984.0)
    call WBT_Tree(-1856.0, -1856.0)
    call WBT_Scene(6, "G", 'ewsp', -2496.0, -1984.0, "harvest")
    set wbt_d[7] = WBT_Tree(0.0, -1984.0)
    call WBT_Tree(0.0, -1600.0)
    call IssueTargetOrder(CreateUnit(Player(8), 'ewsp', 192.0, -1984.0, 0.0), "harvest", wbt_d[7])
    call WBT_Scene(7, "H", 'ewsp', -896.0, -1984.0, "harvest")
    call TimerStart(CreateTimer(), 0.1, true, function WBT_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function WBT_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function WBT_Run)
endfunction

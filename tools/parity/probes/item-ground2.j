// PROBE (#3251): more of where an item goes: a Hero's drop, his death and UnitRemoveItem on closed cells (SetTerrainPathable)
// and on a Farm, a tower with closed cells beside it, an open gate, a dead tree, a burrowed or hidden building's ground, and
// a creep's death drop. Rows: the case and where the item stands from the middle.
// Run: tools/oww.py parity item-ground2 --stock "$PWD/build/flat.w3x" --ensure --timeout 200
//
// globals
//     real ith_x = 0.0
//     real ith_y = 0.0
//     unit array ith_h
//     item array ith_i
//     real array ith_hx
//     real array ith_hy
//     string array ith_hn
//     integer ith_n = 0
//     integer ith_spot = 0
// endglobals

function ITH_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function ITH_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function ITH_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("item-ground2.txt")
endfunction

function ITH_Next takes nothing returns nothing
    set ith_x = -2304.0 + 768.0 * ModuloInteger(ith_spot, 7)
    set ith_y = 1792.0 - 768.0 * (ith_spot / 7)
    set ith_spot = ith_spot + 1
endfunction

function ITH_Close takes integer from, integer to returns nothing
    local integer i = from
    local integer j
    loop
        exitwhen i > to
        set j = -3
        loop
            exitwhen j > 3
            call SetTerrainPathable(ith_x + 32.0 * i + 16.0, ith_y + 32.0 * j + 16.0, PATHING_TYPE_WALKABILITY, false)
            set j = j + 1
        endloop
        set i = i + 1
    endloop
endfunction

function ITH_Item takes string name, item it returns nothing
    set ith_n = ith_n + 1
    set ith_i[ith_n] = it
    set ith_hx[ith_n] = ith_x
    set ith_hy[ith_n] = ith_y
    set ith_hn[ith_n] = name
endfunction

function ITH_Hero takes string name, real dx, integer how returns nothing
    call ITH_Item(name, CreateItem('ratf', ith_x + dx, ith_y - 300.0))
    set ith_h[ith_n] = CreateUnit(Player(0), 'Hpal', ith_x + dx, ith_y, 0.0)
    call UnitAddItem(ith_h[ith_n], ith_i[ith_n])
    if how == 1 then
        call UnitDropItemPoint(ith_h[ith_n], ith_i[ith_n], ith_x, ith_y)
        return
    endif
    call SetUnitX(ith_h[ith_n], ith_x)
    call SetUnitY(ith_h[ith_n], ith_y)
    if how == 2 then
        call UnitRemoveItem(ith_h[ith_n], ith_i[ith_n])
    elseif how == 3 then
        call SetItemDropOnDeath(ith_i[ith_n], true)
        call KillUnit(ith_h[ith_n])
    else
        call UnitRemoveItemFromSlot(ith_h[ith_n], 0)
    endif
endfunction

function ITH_Rows takes nothing returns nothing
    local integer k = 1
    loop
        exitwhen k > ith_n
        call Preload("PROBE " + ith_hn[k] + " item " + R2SW(GetItemX(ith_i[k]) - ith_hx[k], 1, 0) + "," + R2SW(GetItemY(ith_i[k]) - ith_hy[k], 1, 0))
        set k = k + 1
    endloop
    call ITH_End()
endfunction

function ITH_Run takes nothing returns nothing
    local unit u
    local destructable d
    call ITH_Next()
    call ITH_Close(-2, 1)
    call ITH_Hero("closed, dropped", 220.0, 1)
    call ITH_Next()
    call ITH_Close(-2, 1)
    call ITH_Hero("closed, removed", 220.0, 2)
    call ITH_Next()
    call ITH_Close(-2, 1)
    call ITH_Hero("closed, killed", 220.0, 3)
    call ITH_Next()
    call ITH_Close(-2, 1)
    call ITH_Hero("closed, slot", 220.0, 4)
    call ITH_Next()
    set u = CreateUnit(Player(0), 'hgtw', ith_x, ith_y, 270.0)
    call ITH_Close(2, 5)
    call ITH_Item("tower, closed beside", CreateItem('ratf', ith_x, ith_y))
    call ITH_Next()
    set u = CreateUnit(Player(0), 'hgtw', ith_x, ith_y, 270.0)
    call ITH_Hero("tower, killed", 220.0, 3)
    call ITH_Next()
    set u = CreateUnit(Player(0), 'hgtw', ith_x, ith_y, 270.0)
    call ShowUnit(u, false)
    call ITH_Item("hidden tower", CreateItem('ratf', ith_x, ith_y))
    call ITH_Next()
    set d = CreateDestructable('LTlt', ith_x, ith_y, 270.0, 1.0, 0)
    call KillDestructable(d)
    call ITH_Item("dead tree", CreateItem('ratf', ith_x, ith_y))
    call ITH_Next()
    set d = CreateDestructable('LTg1', ith_x, ith_y, 270.0, 1.0, 0)
    call ITH_Item("gate", CreateItem('ratf', ith_x, ith_y))
    call ITH_Next()
    set d = CreateDestructable('LTg1', ith_x, ith_y, 270.0, 1.0, 0)
    call ModifyGateBJ(bj_GATEOPERATION_OPEN, d)
    call ITH_Item("open gate", CreateItem('ratf', ith_x, ith_y))
    call ITH_Next()
    set u = CreateUnit(Player(0), 'hgtw', ith_x, ith_y, 270.0)
    call ITH_Item("placed random", CreateItem('ratf', ith_x + 16.0, ith_y + 16.0))
    call ITH_Next()
    set u = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ncop', ith_x, ith_y, 270.0)
    call ITH_Item("circle of power", CreateItem('ratf', ith_x, ith_y))
    call ITH_Next()
    set u = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', ith_x, ith_y, 270.0)
    call ITH_Item("gold mine", CreateItem('ratf', ith_x, ith_y))
    call ITH_Next()
    set u = CreateUnit(Player(0), 'hgtw', ith_x, ith_y, 270.0)
    call KillUnit(u)
    call ITH_Item("dead tower, same call", CreateItem('ratf', ith_x, ith_y))
    call TimerStart(CreateTimer(), 6.0, false, function ITH_Rows)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function ITH_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function ITH_Run)
endfunction

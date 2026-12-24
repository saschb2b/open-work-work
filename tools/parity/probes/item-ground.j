// PROBE (#3251): where an item goes that is put on closed ground: CreateItem and SetItemPosition on a grid of points round
// the middle of a Guard Tower, a Farm, a Town Hall, a tree and closed cells, a Hero's drop on them, and what a dying unit
// holds. Rows: the place, the way, then for each point its distance from the middle and where the item stands from there.
// A point is left out when the item stays within 1 of it. "stay N" counts those.
// Run: tools/oww.py parity item-ground --stock "$PWD/build/flat.w3x" --ensure --timeout 200
//
// globals
//     real itg_x = 0.0
//     real itg_y = 0.0
//     string itg_log = ""
//     integer itg_stay = 0
//     unit array itg_h
//     item array itg_i
//     real array itg_hx
//     real array itg_hy
//     string array itg_hn
//     integer itg_n = 0
// endglobals

function ITG_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function ITG_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function ITG_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("item-ground.txt")
endfunction

function ITG_At takes item it, real x, real y returns string
    return R2SW(GetItemX(it) - x, 1, 0) + "," + R2SW(GetItemY(it) - y, 1, 0)
endfunction

function ITG_One takes real dx, real dy, boolean set1 returns nothing
    local item it
    if set1 then
        set it = CreateItem('ratf', itg_x + 1500.0, itg_y - 300.0)
        call SetItemPosition(it, itg_x + dx, itg_y + dy)
    else
        set it = CreateItem('ratf', itg_x + dx, itg_y + dy)
    endif
    if RAbsBJ(GetItemX(it) - itg_x - dx) <= 1.0 and RAbsBJ(GetItemY(it) - itg_y - dy) <= 1.0 then
        set itg_stay = itg_stay + 1
    else
        set itg_log = itg_log + " " + R2SW(dx, 1, 0) + "," + R2SW(dy, 1, 0) + ">" + ITG_At(it, itg_x, itg_y)
    endif
    call RemoveItem(it)
    set it = null
endfunction

function ITG_Row takes string name returns nothing
    call Preload("PROBE " + name + " stay " + I2S(itg_stay) + itg_log)
    set itg_log = ""
    set itg_stay = 0
endfunction

function ITG_Grid takes string name, boolean set1, real step, integer half returns nothing
    local integer i = -half
    local integer j
    loop
        exitwhen i > half
        set j = -half
        loop
            exitwhen j > half
            call ITG_One(step * j, -step * i, set1)
            set j = j + 1
        endloop
        call ITG_Row(name + " y " + R2SW(-step * i, 1, 0))
        set i = i + 1
    endloop
endfunction

function ITG_Place takes real x, real y returns nothing
    set itg_x = x
    set itg_y = y
endfunction

function ITG_Hero takes string name, real dx, real dy, real tx, real ty returns nothing
    set itg_n = itg_n + 1
    set itg_h[itg_n] = CreateUnit(Player(0), 'Hpal', itg_x + dx, itg_y + dy, 0.0)
    set itg_i[itg_n] = CreateItem('ratf', itg_x + dx, itg_y + dy)
    call UnitAddItem(itg_h[itg_n], itg_i[itg_n])
    set itg_hx[itg_n] = itg_x
    set itg_hy[itg_n] = itg_y
    set itg_hn[itg_n] = name + " " + R2SW(tx, 1, 0) + "," + R2SW(ty, 1, 0)
    if tx > 9000.0 then
        call KillUnit(itg_h[itg_n])
    elseif tx > 8000.0 then
        call UnitRemoveItem(itg_h[itg_n], itg_i[itg_n])
    else
        set itg_hn[itg_n] = itg_hn[itg_n] + " " + ITG_B(UnitDropItemPoint(itg_h[itg_n], itg_i[itg_n], itg_x + tx, itg_y + ty))
    endif
endfunction

function ITG_Drops takes nothing returns nothing
    local integer k = 1
    loop
        exitwhen k > itg_n
        call Preload("PROBE " + itg_hn[k] + " item " + ITG_At(itg_i[k], itg_hx[k], itg_hy[k]) + " carried " + ITG_B(UnitHasItem(itg_h[k], itg_i[k])) + " hero " + R2SW(GetUnitX(itg_h[k]) - itg_hx[k], 1, 0) + "," + R2SW(GetUnitY(itg_h[k]) - itg_hy[k], 1, 0))
        set k = k + 1
    endloop
    call ITG_End()
endfunction

function ITG_Close takes real x, real y, integer half returns nothing
    local integer i = -half
    local integer j
    loop
        exitwhen i > half
        set j = -half
        loop
            exitwhen j > half
            call SetTerrainPathable(x + 32.0 * i + 16.0, y + 32.0 * j + 16.0, PATHING_TYPE_WALKABILITY, false)
            set j = j + 1
        endloop
        set i = i + 1
    endloop
endfunction

function ITG_Run takes nothing returns nothing
    local unit u
    local item it
    call ITG_Place(-2048.0, 1536.0)
    set u = CreateUnit(Player(0), 'hgtw', itg_x, itg_y, 270.0)
    call ITG_Grid("tower made", false, 32.0, 3)
    call ITG_Grid("tower moved", true, 48.0, 1)
    call ITG_Hero("tower drop", 200.0, 0.0, 0.0, 0.0)
    call ITG_Hero("tower drop", 0.0, 200.0, 16.0, 40.0)
    call ITG_Place(-1024.0, 1536.0)
    set u = CreateUnit(Player(0), 'hhou', itg_x, itg_y, 270.0)
    call ITG_Grid("farm made", false, 32.0, 2)
    call ITG_Place(256.0, 1536.0)
    set u = CreateUnit(Player(0), 'htow', itg_x, itg_y, 270.0)
    call ITG_Grid("hall made", false, 64.0, 4)
    call ITG_Place(1536.0, 1536.0)
    call CreateDestructable('LTlt', itg_x, itg_y, 270.0, 1.0, 0)
    call ITG_Grid("tree made", false, 32.0, 2)
    call ITG_Hero("tree drop", 200.0, 0.0, 0.0, 0.0)
    call ITG_Place(-2048.0, 0.0)
    call ITG_Close(itg_x, itg_y, 1)
    call ITG_Grid("3 closed made", false, 32.0, 2)
    call ITG_Place(-1024.0, 0.0)
    call ITG_Close(itg_x, itg_y, 6)
    call ITG_Grid("13 closed made", false, 64.0, 3)
    call ITG_Place(256.0, 0.0)
    set u = CreateUnit(Player(0), 'hfoo', itg_x, itg_y, 270.0)
    call ITG_Grid("footman made", false, 16.0, 1)
    call ITG_Place(1024.0, 0.0)
    set it = CreateItem('ratf', itg_x, itg_y)
    call ITG_Grid("item made", false, 16.0, 1)
    call ITG_Place(1600.0, 0.0)
    call ITG_Hero("open drop", 200.0, 0.0, 0.0, 0.0)
    call ITG_Hero("open killed", 0.0, 300.0, 9999.0, 0.0)
    call ITG_Hero("open removed", 0.0, -300.0, 8999.0, 0.0)
    call ITG_Place(-2048.0, -1536.0)
    set it = CreateItem('ratf', itg_x, itg_y)
    set u = CreateUnit(Player(0), 'hgtw', itg_x, itg_y, 270.0)
    call Preload("PROBE tower on an item: " + ITG_At(it, itg_x, itg_y))
    call ITG_Place(-1024.0, -1536.0)
    set u = CreateUnit(Player(0), 'hgtw', itg_x, itg_y, 270.0)
    set itg_h[0] = CreateUnit(Player(0), 'Hpal', itg_x + 300.0, itg_y, 0.0)
    set itg_i[0] = CreateItem('ratf', itg_x + 300.0, itg_y)
    call UnitAddItem(itg_h[0], itg_i[0])
    call SetUnitX(itg_h[0], itg_x)
    call SetUnitY(itg_h[0], itg_y)
    call UnitRemoveItem(itg_h[0], itg_i[0])
    call Preload("PROBE hero on a tower removes: hero " + R2SW(GetUnitX(itg_h[0]) - itg_x, 1, 0) + "," + R2SW(GetUnitY(itg_h[0]) - itg_y, 1, 0) + " item " + ITG_At(itg_i[0], itg_x, itg_y))
    call TimerStart(CreateTimer(), 8.0, false, function ITG_Drops)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function ITG_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function ITG_Run)
endfunction

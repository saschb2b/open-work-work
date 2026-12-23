// Third part of blocked-setxy.j (#3126): autocast and toggles, a unit half on closed ground (the number behind its name is
// the offset from the patch's middle), an order in the same call as SetUnitX (its place right after in brackets), a unit
// without pathing, ground closed under a unit, and what a unit that cannot leave still does. A row ends with the life of
// the other unit (none: 0) and the unit's mana.
// globals
//     unit bs_unit = null
//     unit bs_other = null
//     real bs_x = 0.0
//     real bs_y = 0.0
//     integer bs_half = 0
//     integer bs_stage = 0
//     integer bs_tick = 0
//     string bs_row = ""
//     string bs_name = ""
//     string bs_order = ""
//     destructable array bs_tree
//     unit bs_house = null
//     real bs_cliffx = 0.0
//     real bs_cliffy = 0.0
//     boolean bs_cliff = false
//     real bs_waterx = 0.0
//     real bs_watery = 0.0
//     boolean bs_water = false
//     real bs_off = 0.0
//     real bs_far = 400.0
//     string bs_first = ""
// endglobals

function BS_Shut takes real x, real y returns boolean
    return IsTerrainPathable(x, y, PATHING_TYPE_WALKABILITY)
endfunction

// The first 5 by 5 cells of closed ground across a cliff, and the first water, looking from the map's middle outwards.
function BS_Scan takes nothing returns nothing
    local integer i = 0
    local real x
    local real y
    loop
        exitwhen i >= 3600
        set x = -3840.0 + 128.0 * ModuloInteger(i, 60) + 16.0
        set y = -3840.0 + 128.0 * (i / 60) + 16.0
        if not bs_water and BS_Shut(x, y) and not IsTerrainPathable(x, y, PATHING_TYPE_FLOATABILITY) then
            set bs_water = true
            set bs_waterx = x
            set bs_watery = y
        endif
        if not bs_cliff and GetTerrainCliffLevel(x - 96.0, y) != GetTerrainCliffLevel(x + 96.0, y) then
            if BS_Shut(x, y) and BS_Shut(x - 64.0, y) and BS_Shut(x + 64.0, y) and BS_Shut(x, y - 64.0) and BS_Shut(x, y + 64.0) and not BS_Shut(x + 256.0, y) then
                set bs_cliff = true
                set bs_cliffx = x
                set bs_cliffy = y
            endif
        endif
        set i = i + 1
    endloop
endfunction

function BS_Cells takes integer half, boolean open returns nothing
    local integer i = -half
    local integer k
    loop
        exitwhen i > half
        set k = -half
        loop
            exitwhen k > half
            call SetTerrainPathable(bs_x + 32.0 * i, bs_y + 32.0 * k, PATHING_TYPE_WALKABILITY, open)
            set k = k + 1
        endloop
        set i = i + 1
    endloop
endfunction

function BS_Trees takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= 9
        set bs_tree[i] = CreateDestructable('LTlt', bs_x + 64.0 * (ModuloInteger(i, 3) - 1), bs_y + 64.0 * (i / 3 - 1), 270.0, 1.0, 0)
        set i = i + 1
    endloop
endfunction

function BS_Clear takes nothing returns nothing
    local integer i = 0
    if bs_half > 0 then
        call BS_Cells(bs_half, true)
    endif
    loop
        exitwhen i >= 9
        if bs_tree[i] != null then
            call RemoveDestructable(bs_tree[i])
            set bs_tree[i] = null
        endif
        set i = i + 1
    endloop
    if bs_unit != null then
        call RemoveUnit(bs_unit)
    endif
    if bs_other != null then
        call RemoveUnit(bs_other)
    endif
    if bs_house != null then
        call RemoveUnit(bs_house)
    endif
    set bs_unit = null
    set bs_other = null
    set bs_house = null
    set bs_half = 0
    set bs_x = -3184.0
    set bs_y = -2992.0
endfunction

function BS_Put takes string name, integer id, string order returns nothing
    set bs_name = name
    set bs_order = order
    set bs_row = ""
    set bs_tick = 0
    if bs_first == "closed under it" then
        call BS_Cells(bs_half, true)
        set bs_unit = CreateUnit(Player(0), id, bs_x, bs_y, 0.0)
        call BS_Cells(bs_half, false)
        return
    endif
    set bs_unit = CreateUnit(Player(0), id, bs_x - 500.0, bs_y, 0.0)
    if id == 'Hmkg' then
        call SelectHeroSkill(bs_unit, 'AHtc')
    endif
    if bs_first == "ghost" then
        call SetUnitPathing(bs_unit, false)
    elseif bs_first != "" and bs_first != "same call" then
        call IssueImmediateOrder(bs_unit, bs_first)
    endif
    call SetUnitX(bs_unit, bs_x + bs_off)
    call SetUnitY(bs_unit, bs_y)
    if bs_first == "same call" then
        call IssuePointOrder(bs_unit, "move", bs_x + 400.0, bs_y)
        set bs_row = bs_row + " [" + I2S(R2I(GetUnitX(bs_unit) - bs_x)) + "," + I2S(R2I(GetUnitY(bs_unit) - bs_y)) + "]"
    endif
endfunction

function BS_OnCells takes integer half, string name, integer id, string order returns nothing
    set bs_half = half
    call BS_Cells(half, false)
    call BS_Put("cells " + I2S(2 * half + 1) + ", " + name + " " + bs_first + " " + I2S(R2I(bs_off)) + ", " + order, id, order)
endfunction

function BS_InHouse takes integer house, integer id, string order returns nothing
    set bs_x = -3200.0
    set bs_y = -3008.0
    set bs_house = CreateUnit(Player(0), house, bs_x, bs_y, 270.0)
    set bs_x = GetUnitX(bs_house)
    set bs_y = GetUnitY(bs_house)
    call BS_Put(GetUnitName(bs_house) + ", " + order, id, order)
endfunction

function BS_OnTrees takes string order returns nothing
    set bs_x = -3200.0
    set bs_y = -3008.0
    call BS_Trees()
    call BS_Put("trees, " + order, 'hfoo', order)
endfunction

function BS_At takes boolean found, string name, real x, real y, string order returns nothing
    if not found then
        set name = name + " (none found)"
    endif
    set bs_x = x
    set bs_y = y
    call BS_Put(name + " " + I2S(R2I(x)) + " " + I2S(R2I(y)) + ", " + order, 'hfoo', order)
endfunction

function BS_Order takes nothing returns nothing
    if bs_order == "move" or bs_order == "attack" or bs_order == "patrol" then
        call IssuePointOrder(bs_unit, bs_order, bs_x + 400.0, bs_y)
    elseif bs_order == "move west" then
        call IssuePointOrder(bs_unit, "move", bs_x - 400.0, bs_y)
    elseif bs_order == "move 64" then
        call IssuePointOrder(bs_unit, "move", bs_x + 32.0, bs_y)
    elseif bs_order == "stop" or bs_order == "holdposition" then
        call IssueImmediateOrder(bs_unit, bs_order)
    elseif bs_order == "enemy" or bs_order == "smart" then
        set bs_other = CreateUnit(Player(1), 'hfoo', bs_x + bs_far, bs_y, 180.0)
        call PauseUnit(bs_other, true)
        if bs_order == "smart" then
            call IssueTargetOrder(bs_unit, "smart", bs_other)
        endif
    elseif bs_order == "paused" then
        call PauseUnit(bs_unit, false)
    elseif bs_order == "heal" then
        set bs_other = CreateUnit(Player(0), 'hfoo', bs_x + bs_far, bs_y, 180.0)
        call SetWidgetLife(bs_other, 100.0)
        call IssueTargetOrder(bs_unit, "heal", bs_other)
    elseif bs_order == "healoff" then
        call IssueImmediateOrder(bs_unit, "healon")
    elseif bs_order == "build" then
        call IssueBuildOrder(bs_unit, "farm", bs_x + 400.0, bs_y)
    elseif bs_order == "thunderclap" or bs_order == "defend" then
        call IssueImmediateOrder(bs_unit, bs_order)
    elseif bs_order == "face" then
        call SetUnitFacing(bs_unit, 180.0)
    elseif bs_order == "hit" then
        call UnitDamageTarget(bs_unit, bs_unit, 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, null)
    elseif bs_order == "x again" then
        call SetUnitX(bs_unit, bs_x + 10.0)
    endif
endfunction

function BS_Start takes integer n returns boolean
    call BS_Clear()
    set bs_off = 0.0
    set bs_far = 400.0
    set bs_first = ""
    if n == 1 then
        call BS_OnCells(2, "Priest", 'hmpr', "nothing")
    elseif n == 2 then
        set bs_first = "healoff"
        call BS_OnCells(2, "Priest", 'hmpr', "nothing")
    elseif n == 3 then
        set bs_first = "healoff"
        call BS_OnCells(2, "Priest", 'hmpr', "defend")
    elseif n == 4 then
        set bs_far = 200.0
        set bs_first = "healoff"
        call BS_OnCells(2, "Priest", 'hmpr', "heal")
    elseif n == 5 then
        set bs_far = 200.0
        set bs_first = "healoff"
        call BS_OnCells(6, "Priest", 'hmpr', "heal")
    elseif n == 6 then
        call BS_OnCells(2, "Footman", 'hfoo', "defend")
    elseif n == 7 then
        set bs_first = "defend"
        call BS_OnCells(2, "Footman", 'hfoo', "move")
    elseif n == 8 then
        set bs_off = 96.0
        call BS_OnCells(2, "Footman", 'hfoo', "move")
    elseif n == 9 then
        set bs_off = 96.0
        call BS_OnCells(2, "Footman", 'hfoo', "move west")
    elseif n == 10 then
        set bs_off = -96.0
        call BS_OnCells(2, "Footman", 'hfoo', "move west")
    elseif n == 11 then
        set bs_off = 96.0
        call BS_OnCells(2, "Footman", 'hfoo', "stop")
    elseif n == 12 then
        set bs_first = "same call"
        call BS_OnCells(2, "Footman", 'hfoo', "nothing")
    elseif n == 13 then
        set bs_first = "ghost"
        call BS_OnCells(2, "Footman", 'hfoo', "move")
    elseif n == 14 then
        set bs_first = "ghost"
        call BS_OnCells(6, "Footman", 'hfoo', "move")
    elseif n == 15 then
        set bs_first = "closed under it"
        call BS_OnCells(2, "Footman", 'hfoo', "move")
    elseif n == 16 then
        set bs_first = "closed under it"
        call BS_OnCells(6, "Footman", 'hfoo', "move")
    elseif n == 17 then
        set bs_first = "closed under it"
        call BS_OnCells(2, "Footman", 'hfoo', "nothing")
    elseif n == 18 then
        set bs_far = 300.0
        call BS_OnCells(6, "Rifleman", 'hrif', "enemy")
    elseif n == 19 then
        set bs_far = 300.0
        call BS_OnCells(6, "Rifleman", 'hrif', "smart")
    elseif n == 20 then
        set bs_far = 100.0
        call BS_OnCells(6, "Footman", 'hfoo', "smart")
    elseif n == 21 then
        call BS_OnCells(6, "Mountain King", 'Hmkg', "thunderclap")
    elseif n == 22 then
        call BS_OnCells(6, "Footman", 'hfoo', "holdposition")
    elseif n == 23 then
        call BS_OnCells(6, "Footman", 'hfoo', "patrol")
    elseif n == 24 then
        set bs_first = "holdposition"
        call BS_OnCells(2, "Footman", 'hfoo', "nothing")
    elseif n == 25 then
        call BS_OnCells(2, "Peasant", 'hpea', "build")
    else
        return false
    endif
    return true
endfunction

function BS_Tick takes nothing returns nothing
    set bs_tick = bs_tick + 1
    if bs_tick == 2 then
        call BS_Order()
    endif
    if bs_tick <= 12 then
        set bs_row = bs_row + " " + I2S(R2I(GetUnitX(bs_unit) - bs_x)) + "," + I2S(R2I(GetUnitY(bs_unit) - bs_y)) + "/" + I2S(GetUnitCurrentOrder(bs_unit))
        return
    endif
    if bs_tick == 13 then
        if BS_Shut(GetUnitX(bs_unit), GetUnitY(bs_unit)) then
            set bs_row = bs_row + " in"
        else
            set bs_row = bs_row + " out"
        endif
        call Preload("PROBE " + bs_name + " |" + bs_row + " " + I2S(GetUnitCurrentOrder(bs_unit)) + " other " + I2S(R2I(GetWidgetLife(bs_other))) + " mana " + I2S(R2I(GetUnitState(bs_unit, UNIT_STATE_MANA))))
        return
    endif
    set bs_stage = bs_stage + 1
    if not BS_Start(bs_stage) then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("blocked-setxy3.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set g = null
    call SetPlayerTechResearched(Player(0), 'Rhde', 1)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    set bs_tick = 13
    call TimerStart(CreateTimer(), 0.5, true, function BS_Tick)
endfunction

// SCENE for input-probe.py (#3068): what a click on an item or a destructable selects, and what the panel shows.
// Each stage makes the row anew, 150 apart, south of the start location: a chest (Claws of Attack), Healing Wards
// (three charges), a barrel and a tree; a Footman and a Paladin of player 0 stand above it.
//   s1 to s4  nothing happens by itself     s5  2 s later the chest dies      s6  2 s later the Paladin has the chest
//   s7  2 s later the barrel has 5 life, at 4 s it is dead
// globals
//     item array sw_item
//     destructable sw_barrel = null
//     destructable sw_tree = null
//     unit sw_foot = null
//     unit sw_pal = null
// endglobals

function Scene_Stage takes nothing returns nothing
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    if sw_barrel != null then
        call RemoveDestructable(sw_barrel)
        call RemoveDestructable(sw_tree)
    endif
    set sw_foot = IP_Make(Player(0), 'hfoo', x - 250.0, y + 250.0, "footman")
    set sw_pal = IP_Make(Player(0), 'Hpal', x + 250.0, y + 250.0, "paladin")
    set sw_item[1] = IP_Item('ratf', x - 225.0, y - 100.0)
    set sw_item[2] = IP_Item('whwd', x - 75.0, y - 100.0)
    set sw_barrel = CreateDestructable('LTbr', x + 75.0, y - 100.0, 270.0, 1.2, 0)
    set sw_tree = CreateDestructable('LTlt', x + 225.0, y - 100.0, 270.0, 1.0, 0)
    call SetCameraPosition(x, y)
    call ClearTextMessages()
    if ip_stage == 5 then
        call TriggerSleepAction(2.0)
        call SetWidgetLife(sw_item[1], 0.0)
        call IP_Row("DEAD")
    elseif ip_stage == 6 then
        call TriggerSleepAction(2.0)
        call UnitAddItem(sw_pal, sw_item[1])
        call IP_Row("TAKEN")
    elseif ip_stage == 7 then
        call TriggerSleepAction(2.0)
        call SetDestructableLife(sw_barrel, 5.0)
        call IP_Row("HURT")
        call TriggerSleepAction(2.0)
        call KillDestructable(sw_barrel)
        call IP_Row("BROKEN")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call IP_Begin(900.0)
endfunction

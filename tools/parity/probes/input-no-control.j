// SCENE for input-probe.py (#2961): which keys still do something while the script holds the player's control. A
// Paladin with a Potion of Healing, two Footmen and an idle Peasant stand at the start; the Footmen are selected. Stage sN:
//   s1  control stays on (the control run)      s2  EnableUserControl(false) from 3 s to 12 s
//   s3  CinematicModeExBJ from 3 s to 12 s      s4  ShowInterface(false, 0) from 3 s to 12 s, control stays on
// The script gives the Footmen group 1, then presses the same keys in every stage between 3.5 s and 11 s. The lib's
// rows tell what a key did: SEL a selection, ORD an order, CAM the camera. USE is an item, OFF and BACK the control.
// globals
//     unit nc_hero = null
//     unit nc_foot = null
//     unit nc_peon = null
//     real nc_x = 0.0
//     real nc_y = 0.0
// endglobals

function NC_Event takes nothing returns nothing
    call IP_Row("USE " + IP_Name(GetTriggerUnit()) + " " + GetItemName(GetManipulatedItem()))
endfunction

function NC_Set takes boolean on returns nothing
    if ip_stage == 2 then
        call EnableUserControl(on)
    elseif ip_stage == 3 then
        call CinematicModeExBJ(not on, bj_FORCE_ALL_PLAYERS, 0.0)
    elseif ip_stage == 4 then
        call ShowInterface(on, 0.0)
    endif
endfunction

function NC_Back takes nothing returns nothing
    call NC_Set(true)
    call IP_Row("BACK")
endfunction

function NC_Off takes nothing returns nothing
    call NC_Set(false)
    call IP_Row("OFF")
    call TimerStart(CreateTimer(), 9.0, false, function NC_Back)
endfunction

function Scene_Stage takes nothing returns nothing
    set nc_hero = IP_Make(Player(0), 'Hpal', nc_x, nc_y, "paladin")
    set nc_foot = IP_Make(Player(0), 'hfoo', nc_x + 200.0, nc_y, "foot")
    set nc_peon = IP_Make(Player(0), 'hpea', nc_x - 200.0, nc_y, "peasant")
    call UnitAddItemById(nc_hero, 'phea')
    call SetUnitState(nc_hero, UNIT_STATE_LIFE, 100.0)
    call IP_Watch(nc_hero)
    call IP_Watch(nc_foot)
    call IP_Watch(nc_peon)
    call ClearSelection()
    call SelectUnit(nc_foot, true)
    call SetCameraPosition(nc_x, nc_y)
    call TimerStart(CreateTimer(), 3.0, false, function NC_Off)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    set nc_x = GetStartLocationX(0)
    set nc_y = GetStartLocationY(0)
    call TriggerRegisterAnyUnitEventBJ(t, EVENT_PLAYER_UNIT_USE_ITEM)
    call TriggerAddAction(t, function NC_Event)
    call SetCameraPosition(nc_x, nc_y)
    call IP_Begin(62.0)
endfunction

// SCENE for input-probe.py (#2988, #3025): how items look as they die and while the Attack button aims at them.
// Stages, each on fresh items south of the start location: Claws of Attack (chest), Tome of Strength, Rune of Lesser
// Healing and gold coins in a row, 150 apart, and a Footman of player 0 above them.
//   s1  all four die at once (SetWidgetLife 0)      s2  a Paladin picks the last three up by UnitAddItem
//   s3  the Footman is selected, the items live     s4  the chest is dead, the Paladin is selected
//   s5  nothing is selected, the items live
// Rows beside the lib's: "EV <order> item|target|point" for each order given to the Footman or the Paladin and
// "LIFE <x100>" when the chest's life changes.
// globals
//     item array de_item
//     unit de_foot = null
//     unit de_pal = null
//     integer de_life = -1
// endglobals

function De_Order takes nothing returns nothing
    local string s = "point"
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "target"
        if GetOrderTargetItem() != null then
            set s = "item"
        endif
    endif
    call IP_Row("EV " + OrderId2String(GetIssuedOrderId()) + " " + s)
endfunction

function De_Watch takes nothing returns nothing
    local integer now = R2I(GetWidgetLife(de_item[1]) * 100.0 + 0.5)
    if now != de_life then
        set de_life = now
        call IP_Row("LIFE " + I2S(now))
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    local integer i = 1
    set de_foot = IP_Make(Player(0), 'hfoo', x - 250.0, y + 250.0, "footman")
    set de_pal = IP_Make(Player(0), 'Hpal', x + 250.0, y + 250.0, "paladin")
    set de_item[1] = IP_Item('ratf', x - 225.0, y - 100.0)
    set de_item[2] = IP_Item('tstr', x - 75.0, y - 100.0)
    set de_item[3] = IP_Item('rhe1', x + 75.0, y - 100.0)
    set de_item[4] = IP_Item('gold', x + 225.0, y - 100.0)
    call SetCameraPosition(x, y)
    call ClearTextMessages()
    call TriggerSleepAction(2.0)
    call IP_Row("GO")
    if ip_stage == 1 then
        loop
            exitwhen i > 4
            call SetWidgetLife(de_item[i], 0.0)
            set i = i + 1
        endloop
    elseif ip_stage == 2 then
        call UnitAddItem(de_pal, de_item[2])
        call UnitAddItem(de_pal, de_item[3])
        call UnitAddItem(de_pal, de_item[4])
    elseif ip_stage == 3 then
        call SelectUnit(de_foot, true)
    elseif ip_stage == 4 then
        call SetWidgetLife(de_item[1], 0.0)
        call SelectUnit(de_pal, true)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function De_Order)
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call TimerStart(CreateTimer(), 0.05, true, function De_Watch)
    call IP_Begin(900.0)
endfunction

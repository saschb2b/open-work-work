// SCENE for input-probe.py (#3069): which units the runes and the scrolls that heal or give mana play their effect on,
// and what they change. Each stage (chat line sN) makes the row anew and 1 s later gives the Paladin the item; a
// scroll he then uses. From left to right: a Footman at full life, one at 100, a Priest at full mana, one at none, a
// Farm at full life, one at 100, an enemy Footman at 100. The Paladin stands above them.
//   s1 Rune of Lesser Healing  s2 Rune of Mana     s3 Rune of Restoration
//   s4 Scroll of Healing       s5 Scroll of Mana   s6 Scroll of Restoration
//   s7 to s9  the scrolls with nothing to give: the hurt and the empty units are left out
// The Paladin walks to the enemy meanwhile: far enough, the Footman on the left is out of the scrolls' 600.
// Rows beside the lib's: "TAKE <stage>", "USE <returned>" for a scroll, "HELD <charges>" if he keeps it, and
// "AT <name> <life> <mana>" for each unit.
// globals
//     unit array rf_unit
//     string array rf_name
//     integer rf_units = 0
// endglobals

function Rf_Add takes player p, integer id, real dx, real dy, string name returns unit
    set rf_unit[rf_units] = IP_Make(p, id, GetStartLocationX(0) + dx, GetStartLocationY(0) + dy, name)
    set rf_name[rf_units] = name
    set rf_units = rf_units + 1
    return rf_unit[rf_units - 1]
endfunction

function Rf_Item takes integer stage returns integer
    local integer n = stage
    if n > 6 then
        set n = n - 3
    endif
    if n == 1 then
        return 'rhe1'
    elseif n == 2 then
        return 'rman'
    elseif n == 3 then
        return 'rres'
    elseif n == 4 then
        return 'shea'
    elseif n == 5 then
        return 'sman'
    endif
    return 'sres'
endfunction

function Scene_Stage takes nothing returns nothing
    local integer stage = ip_stage
    local unit pal
    local item it
    local integer i = 0
    set rf_units = 0
    set pal = Rf_Add(Player(0), 'Hpal', 0.0, 150.0, "paladin")
    call Rf_Add(Player(0), 'hfoo', -450.0, -50.0, "foot-full")
    call Rf_Add(Player(0), 'hmpr', -150.0, -50.0, "priest-full")
    call Rf_Add(Player(0), 'hhou', 160.0, -50.0, "farm-full")
    if stage < 7 then
        call SetWidgetLife(Rf_Add(Player(0), 'hfoo', -300.0, -50.0, "foot-hurt"), 100.0)
        call SetUnitState(Rf_Add(Player(0), 'hmpr', 0.0, -50.0, "priest-empty"), UNIT_STATE_MANA, 0.0)
        call SetWidgetLife(Rf_Add(Player(0), 'hhou', 320.0, -50.0, "farm-hurt"), 100.0)
        call SetWidgetLife(Rf_Add(Player(2), 'hfoo', 470.0, -50.0, "enemy"), 100.0)
    endif
    set i = 0
    loop
        exitwhen i >= rf_units
        if rf_name[i] != "priest-empty" then
            call SetUnitState(rf_unit[i], UNIT_STATE_MANA, GetUnitState(rf_unit[i], UNIT_STATE_MAX_MANA))
        endif
        set i = i + 1
    endloop
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call ClearTextMessages()
    call TriggerSleepAction(1.0)
    set it = CreateItem(Rf_Item(stage), GetUnitX(pal), GetUnitY(pal))
    call IP_Row("TAKE " + I2S(stage))
    call UnitAddItem(pal, it)
    if stage > 3 then
        if UnitUseItem(pal, it) then
            call IP_Row("USE true")
        else
            call IP_Row("USE false")
        endif
    endif
    call TriggerSleepAction(0.5)
    set i = 0
    loop
        exitwhen i >= rf_units
        call IP_Row("AT " + rf_name[i] + " " + I2S(R2I(GetWidgetLife(rf_unit[i]))) + " " + I2S(R2I(GetUnitState(rf_unit[i], UNIT_STATE_MANA))))
        set i = i + 1
    endloop
    if UnitHasItem(pal, it) then
        call IP_Row("HELD " + I2S(GetItemCharges(it)))
        call RemoveItem(it)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call IP_Begin(900.0)
endfunction

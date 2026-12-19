// SCENE for input-probe.py (#2994): what a script's PauseGame takes from the player. A chat line pauses the game, sleeps
// four times one second and lets it go on. The script (input-pause-orders.txt) clicks and presses keys under the
// pause and again after it. A Footman and a Paladin with a Potion of Healing stand at the start location.
//   s1  nothing is pressed: how long the pause lasts
//   s2  the Footman is selected: a right click, then Stop and Hold Position
//   s3  the Footman is selected: F1 (the Paladin), a drag over both
//   s4  the Paladin is selected: the number pad's 7
//   s5  Escape
// Rows beside the lib's: PAUSED and OPEN around the pause, USE for the item, ESC for the cinematic-skip event.
// globals
//     unit po_foot = null
//     unit po_hero = null
// endglobals

function Po_Use takes nothing returns nothing
    call IP_Row("USE " + GetItemName(GetManipulatedItem()))
endfunction

function Po_Esc takes nothing returns nothing
    call IP_Row("ESC")
endfunction

function Scene_Stage takes nothing returns nothing
    local integer i = 0
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    set po_foot = IP_Make(Player(0), 'hfoo', x, y, "foot")
    set po_hero = IP_Make(Player(0), 'Hpal', x + 150.0, y, "paladin")
    call UnitAddItemById(po_hero, 'phea')
    call SetUnitState(po_hero, UNIT_STATE_LIFE, 100.0)
    call IP_Watch(po_foot)
    call IP_Watch(po_hero)
    call ClearSelection()
    if ip_stage == 4 then
        call SelectUnit(po_hero, true)
    else
        call SelectUnit(po_foot, true)
    endif
    call SetCameraPosition(x, y)
    call TriggerSleepAction(1.0)
    call IP_Row("PAUSED")
    call PauseGame(true)
    loop
        exitwhen i >= 4
        call TriggerSleepAction(1.0)
        set i = i + 1
    endloop
    call PauseGame(false)
    call IP_Row("OPEN")
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    call TriggerRegisterAnyUnitEventBJ(t, EVENT_PLAYER_UNIT_USE_ITEM)
    call TriggerAddAction(t, function Po_Use)
    set t = CreateTrigger()
    call TriggerRegisterPlayerEvent(t, Player(0), EVENT_PLAYER_END_CINEMATIC)
    call TriggerAddAction(t, function Po_Esc)
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call IP_Begin(45.0)
endfunction

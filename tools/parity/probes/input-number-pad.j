// SCENE for input-probe.py (#2961): which number pad key uses which of a Hero's items, and when the key does nothing.
// The Paladin carries six items in slots 1 to 6, each of its own ability and cooldown: a Potion of Healing, a Scroll
// of Protection, a Scroll of Speed, a Potion of Invulnerability, a Scroll of Mana and a Potion of Invisibility. The
// script (input-number-pad.txt) presses the pad's keys in every stage, a chat line sN:
//   s1  the Paladin is selected, each digit 0 to 9 in turn (the script runs it with NumLock off, then on)
//   s2  the Paladin carries a Wand of Negation in slot 1, which asks for a point
//   s3  a Goblin Merchant is selected, the Paladin beside it
//   s4  a Footman is selected, the Paladin is not
//   s5  the Paladin and an Archmage are selected, both with six items
//   s6  the Paladin, with user control off (EnableUserControl)
//   s7  the Paladin, in cinematic mode
//   s8  the Paladin, paused by script (PauseGame) for 4 s
//   s9  an ally's Paladin is selected
//   s10 a Footman that carries the six items but cannot use them (the human Backpack)
// Rows beside the lib's: USE with the Hero and the item, and TARGET for a use that a point ordered.
// globals
//     unit np_hero = null
//     real np_x = 0.0
//     real np_y = 0.0
// endglobals

function NP_Event takes nothing returns nothing
    call IP_Row("USE " + IP_Name(GetTriggerUnit()) + " " + GetItemName(GetManipulatedItem()))
endfunction

function NP_Fill takes unit u returns nothing
    call UnitAddItemById(u, 'phea')
    call UnitAddItemById(u, 'spro')
    call UnitAddItemById(u, 'shas')
    call UnitAddItemById(u, 'pnvu')
    call UnitAddItemById(u, 'sman')
    call UnitAddItemById(u, 'pinv')
    call SetUnitState(u, UNIT_STATE_LIFE, 100.0)
    call SetUnitState(u, UNIT_STATE_MANA, 10.0)
endfunction

function NP_Back takes nothing returns nothing
    call EnableUserControl(true)
    call CinematicModeExBJ(false, bj_FORCE_ALL_PLAYERS, 0.0)
    call IP_Row("BACK")
endfunction

function NP_Pause takes nothing returns nothing
    local integer i = 0
    call PauseGame(true)
    loop
        exitwhen i >= 4
        call TriggerSleepAction(1.0)
        set i = i + 1
    endloop
    call PauseGame(false)
    call IP_Row("UNPAUSED")
endfunction

function Scene_Stage takes nothing returns nothing
    local player owner = Player(0)
    local unit other = null
    local unit foot = null
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_ALLIED_VISION)
    if ip_stage == 9 then
        set owner = Player(1)
    endif
    if ip_stage == 10 then
        call SetPlayerTechResearched(Player(0), 'Rhpm', 1)
        set np_hero = IP_Make(owner, 'hfoo', np_x, np_y, "carrier")
    else
        set np_hero = IP_Make(owner, 'Hpal', np_x, np_y, "paladin")
    endif
    if ip_stage == 2 then
        call UnitAddItemById(np_hero, 'wneg')
    endif
    call NP_Fill(np_hero)
    call IP_Watch(np_hero)
    call ClearSelection()
    if ip_stage == 3 then
        call SelectUnit(IP_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ngme', np_x + 300.0, np_y, "merchant"), true)
    elseif ip_stage == 4 then
        set foot = IP_Make(Player(0), 'hfoo', np_x + 200.0, np_y, "foot")
        call SelectUnit(foot, true)
    else
        call SelectUnit(np_hero, true)
    endif
    if ip_stage == 5 then
        set other = IP_Make(Player(0), 'Hamg', np_x + 200.0, np_y, "archmage")
        call NP_Fill(other)
        call IP_Watch(other)
        call SelectUnit(other, true)
    elseif ip_stage == 6 then
        call EnableUserControl(false)
        call TimerStart(CreateTimer(), 4.0, false, function NP_Back)
    elseif ip_stage == 7 then
        call CinematicModeExBJ(true, bj_FORCE_ALL_PLAYERS, 0.0)
        call TimerStart(CreateTimer(), 4.0, false, function NP_Back)
    elseif ip_stage == 8 then
        call ExecuteFunc("NP_Pause")
    endif
    call SetCameraPosition(np_x, np_y)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    set np_x = GetStartLocationX(0)
    set np_y = GetStartLocationY(0)
    call TriggerRegisterAnyUnitEventBJ(t, EVENT_PLAYER_UNIT_USE_ITEM)
    call TriggerAddAction(t, function NP_Event)
    call SetCameraPosition(np_x, np_y)
    call IP_Begin(130.0)
endfunction

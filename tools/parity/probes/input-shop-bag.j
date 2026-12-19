// SCENE for input-probe.py (#2941): what the mouse does with a Hero's items while the shop, not the Hero, is selected.
// A Paladin stands beside a shop with Claws of Attack (a passive item) in slot 1, a Potion of Healing in 2, Boots of
// Speed in 3 and a Wand of Negation (asks for a point) in 4; 5 and 6 are empty. An Archmage stands on the other side.
// The script (input-shop-bag.txt) clicks the same spots in every stage, a chat line sN:
//   s1  the Paladin is selected (the control: right click on an item, left click on the shop sells it)
//   s2  a Goblin Merchant is selected        s3  the player's own Arcane Vault    s4  an ally's Arcane Vault
// input-shop-wares.txt looks at the same panel and the wares beside it:
//   s5  a Merchant with one Scroll of Town Portal in stock (Requires=TWN2, the player has no hall)
//   s6  the same Merchant with no Hero near  s7  an enemy's Paladin is selected   s8  an ally's Paladin
// input-shop-units.txt looks at unit shops and at locked wares in stock (added 1 s after the shop; at once does nothing):
//   s9  a Mercenary Camp with no Hero near   s10  a Tavern with one Pandaren in stock, the player has no Altar or hall
//   s11  a Merchant with one Scroll of Town Portal (Requires=TWN2) and one Scroll of Healing (Requires=unp2)
//   s12  the player's own Vault with its Potion of Healing (Requires=TWN2) at stock 0
// input-shop-hall.txt waits 445 s in s2, until the Merchant has both scrolls in stock itself, and buys them.
// Rows beside the lib's: BAG with the six slots whenever they change, and SELL, DROP, USE, GET for the item events.
// globals
//     unit sb_hero = null
//     unit sb_other = null
//     unit sb_shop = null
//     string sb_bag = ""
//     real sb_x = 0.0
//     real sb_y = 0.0
// endglobals

function SB_Item takes item it returns string
    if it == null then
        return "-"
    elseif GetItemTypeId(it) == 'rat6' then
        return "claws"
    elseif GetItemTypeId(it) == 'phea' then
        return "potion"
    elseif GetItemTypeId(it) == 'bspd' then
        return "boots"
    elseif GetItemTypeId(it) == 'wneg' then
        return "wand"
    elseif GetItemTypeId(it) == 'stwp' then
        return "portal"
    elseif GetItemTypeId(it) == 'shea' then
        return "healing"
    endif
    return "?"
endfunction

function SB_Poll takes nothing returns nothing
    local integer i = 0
    local string bag = ""
    if sb_hero == null then
        return
    endif
    loop
        exitwhen i > 5
        set bag = bag + SB_Item(UnitItemInSlot(sb_hero, i)) + ","
        set i = i + 1
    endloop
    set bag = bag + " other " + SB_Item(UnitItemInSlot(sb_other, 0))
    if bag != sb_bag then
        set sb_bag = bag
        call IP_Row("BAG " + bag)
    endif
endfunction

function SB_Event takes nothing returns nothing
    local string what = "GET "
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_PAWN_ITEM then
        set what = "SELL "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_DROP_ITEM then
        set what = "DROP "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_USE_ITEM then
        set what = "USE "
    endif
    if ip_stage > 0 and GetTriggerUnit() == sb_hero then
        call IP_Row(what + SB_Item(GetManipulatedItem()))
    endif
endfunction

function SB_Stock takes nothing returns nothing
    if ip_stage == 10 then
        call RemoveUnitFromStock(sb_shop, 'Npbm')
        call AddUnitToStock(sb_shop, 'Npbm', 1, 1)
    elseif ip_stage == 11 then
        call RemoveItemFromStock(sb_shop, 'stwp')
        call RemoveItemFromStock(sb_shop, 'shea')
        call AddItemToStock(sb_shop, 'stwp', 1, 1)
        call AddItemToStock(sb_shop, 'shea', 1, 1)
    elseif ip_stage == 12 then
        call RemoveItemFromStock(sb_shop, 'phea')
        call AddItemToStock(sb_shop, 'phea', 0, 1)
    endif
    call IP_Row("STOCK")
endfunction

function Scene_Stage takes nothing returns nothing
    local player owner = Player(0)
    local real away = 260.0
    set sb_hero = null
    set sb_bag = ""
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 1000)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_ALLIED_VISION)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_ALLIED_VISION)
    if ip_stage == 6 or ip_stage == 9 then
        set away = 1600.0
    elseif ip_stage == 7 then
        call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
        call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    endif
    if ip_stage == 7 or ip_stage == 8 then
        set owner = Player(1)
    endif
    if ip_stage == 3 or ip_stage == 12 then
        set sb_shop = IP_Make(Player(0), 'hvlt', sb_x, sb_y, "vault")
    elseif ip_stage == 4 then
        set sb_shop = IP_Make(Player(1), 'hvlt', sb_x, sb_y, "allyvault")
    elseif ip_stage == 9 then
        set sb_shop = IP_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'nmer', sb_x, sb_y, "camp")
    elseif ip_stage == 10 then
        set sb_shop = IP_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ntav', sb_x, sb_y, "tavern")
    else
        set sb_shop = IP_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ngme', sb_x, sb_y, "merchant")
    endif
    set sb_hero = IP_Make(owner, 'Hpal', sb_x - away, sb_y, "paladin")
    set sb_other = IP_Make(Player(0), 'Hamg', sb_x - away, sb_y - 260.0, "archmage")
    call UnitAddItemById(sb_hero, 'rat6')
    call UnitAddItemById(sb_hero, 'phea')
    call UnitAddItemById(sb_hero, 'bspd')
    call UnitAddItemById(sb_hero, 'wneg')
    call SetUnitState(sb_hero, UNIT_STATE_LIFE, 100.0)
    call IP_Watch(sb_hero)
    call SetCameraPosition(sb_x, sb_y)
    if ip_stage == 5 or ip_stage == 6 then
        call AddItemToStock(sb_shop, 'stwp', 1, 1)
    elseif ip_stage == 7 then
        call PauseUnit(sb_hero, true)
        call PauseUnit(sb_other, true)
    elseif ip_stage >= 10 then
        call TimerStart(CreateTimer(), 1.0, false, function SB_Stock)
    endif
    call ClearSelection()
    if ip_stage == 1 or ip_stage == 7 or ip_stage == 8 then
        call SelectUnit(sb_hero, true)
    else
        call SelectUnit(sb_shop, true)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    set sb_x = GetStartLocationX(0)
    set sb_y = GetStartLocationY(0)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_PAWN_ITEM, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DROP_ITEM, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_USE_ITEM, null)
    call TriggerAddAction(t, function SB_Event)
    call TimerStart(CreateTimer(), 0.05, true, function SB_Poll)
    call SetCameraPosition(sb_x, sb_y)
    call IP_Begin(600.0)
endfunction

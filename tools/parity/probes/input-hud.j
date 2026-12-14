// SCENE for input-probe.py: the in-game HUD in a few states, as whole-frame shots (input-hud.txt takes them; the
// two engines' pictures are read side by side). Each stage (chat line sN) sets one state up and the script shoots it:
//   s1  Town Hall selected        s2  Footman (melee and armor upgrades researched)   s3  Paladin with three items
//   s4  six units selected        s5  Barracks training three Footmen                 s6  Priest, autocast Heal on
//   s7  Paladin just cast Holy Light (cooldown on the card)   s8  Peasant selected     s9  food 51/60  (low upkeep)
//   s10 food 81/90 (high upkeep)  s11 messages shown          s12 six hours later, s13 dusk, s14 midnight (clock)
//   s15 a wounded Footman (red bar) and a Hero with mana low   s16 an enemy Footman selected   s17 an ally Footman
//   s18 a neutral Sheep and a Goblin Merchant   s19 a damaged Town Hall   s20 a Town Hall under construction
// globals
//     unit hu_main = null
//     unit hu_hall = null
//     unit hu_hero = null
//     unit hu_priest = null
//     real hu_x = 0.0
//     real hu_y = 0.0
// endglobals

function HU_Select takes unit u returns nothing
    call ClearSelection()
    call SelectUnit(u, true)
    call SetCameraPosition(GetUnitX(u), GetUnitY(u))
endfunction

function HU_Base takes nothing returns nothing
    set hu_hall = IP_Make(Player(0), 'htow', hu_x, hu_y, "hall")
    call IP_Make(Player(0), 'hbar', hu_x + 600.0, hu_y, "barracks")
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local unit u
    local integer i
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 1234)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 567)
    call SetPlayerState(Player(0), PLAYER_STATE_FOOD_CAP_CEILING, 300)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, true)
    call HU_Base()
    set u = null
    if n == 1 then
        call HU_Select(hu_hall)
    elseif n == 2 then
        call SetPlayerTechResearched(Player(0), 'Rhme', 2)
        call SetPlayerTechResearched(Player(0), 'Rhar', 1)
        set u = IP_Make(Player(0), 'hfoo', hu_x + 300.0, hu_y - 300.0, "foot")
        call HU_Select(u)
    elseif n == 3 then
        set u = IP_Make(Player(0), 'Hpal', hu_x + 300.0, hu_y - 300.0, "hero")
        call SetHeroLevel(u, 4, false)
        call UnitAddItemById(u, 'rat6')
        call UnitAddItemById(u, 'bspd')
        call UnitAddItemById(u, 'ratc')
        call HU_Select(u)
    elseif n == 4 then
        set i = 0
        loop
            exitwhen i > 5
            set u = IP_Make(Player(0), 'hfoo', hu_x + 200.0 + I2R(i) * 70.0, hu_y - 300.0, "m" + I2S(i))
            call SelectUnit(u, true)
            set i = i + 1
        endloop
        call SetCameraPosition(hu_x + 400.0, hu_y - 300.0)
    elseif n == 5 then
        call ClearSelection()
        set u = IP_Make(Player(0), 'hbar', hu_x + 300.0, hu_y - 600.0, "bk")
        call IssueImmediateOrderById(u, 'hfoo')
        call IssueImmediateOrderById(u, 'hrif')
        call IssueImmediateOrderById(u, 'hkni')
        call HU_Select(u)
    elseif n == 6 then
        set hu_priest = IP_Make(Player(0), 'hmpr', hu_x + 300.0, hu_y - 300.0, "priest")
        call IssueImmediateOrder(hu_priest, "healon")
        call HU_Select(hu_priest)
    elseif n == 7 then
        set hu_hero = IP_Make(Player(0), 'Hpal', hu_x + 300.0, hu_y - 300.0, "hero")
        set u = IP_Make(Player(0), 'hfoo', hu_x + 400.0, hu_y - 300.0, "foot")
        call SetWidgetLife(u, 200.0)
        call SelectHeroSkill(hu_hero, 'AHhb')
        call HU_Select(hu_hero)
        call IssueTargetOrder(hu_hero, "holybolt", u)
    elseif n == 8 then
        set u = IP_Make(Player(0), 'hpea', hu_x + 300.0, hu_y - 300.0, "peasant")
        call HU_Select(u)
    elseif n == 9 then
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED, 51)
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 60)
        call HU_Select(hu_hall)
    elseif n == 10 then
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED, 81)
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 90)
        call HU_Select(hu_hall)
    elseif n == 11 then
        call DisplayTextToPlayer(Player(0), 0.0, 0.0, "Plain text, one line")
        call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 4.0, "Timed text, four seconds")
        call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 12.0, "A long timed message that has to wrap past the right edge of the message area because it keeps going and going and going on")
        call HU_Select(hu_hall)
    elseif n == 12 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 6.0)
        call HU_Select(hu_hall)
    elseif n == 13 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 18.0)
        call HU_Select(hu_hall)
    elseif n == 14 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
        call HU_Select(hu_hall)
    elseif n == 15 then
        set u = IP_Make(Player(0), 'Hpal', hu_x + 300.0, hu_y - 300.0, "hero")
        call SetUnitState(u, UNIT_STATE_MANA, 20.0)
        call SetWidgetLife(u, 0.3 * GetUnitState(u, UNIT_STATE_MAX_LIFE))
        call HU_Select(u)
    elseif n == 16 then
        set u = IP_Make(Player(2), 'hfoo', hu_x + 300.0, hu_y - 300.0, "enemy")
        call SetUnitAcquireRange(u, 0.0)
        call HU_Select(u)
    elseif n == 17 then
        set u = IP_Make(Player(1), 'hfoo', hu_x + 300.0, hu_y - 300.0, "ally")
        call HU_Select(u)
    elseif n == 18 then
        set u = CreateUnit(Player(15), 'ngme', hu_x + 300.0, hu_y - 300.0, 270.0)
        set ip_made[ip_mades] = u
        set ip_mades = ip_mades + 1
        call HU_Select(u)
    elseif n == 19 then
        call SetWidgetLife(hu_hall, 0.45 * GetUnitState(hu_hall, UNIT_STATE_MAX_LIFE))
        call HU_Select(hu_hall)
    elseif n == 20 then
        set u = IP_Make(Player(0), 'hbar', hu_x + 300.0, hu_y - 600.0, "newbarracks")
        call UnitRemoveAbility(u, 'Aatk')
        set u = IP_Make(Player(0), 'hpea', hu_x + 100.0, hu_y - 600.0, "builder")
        call IssueBuildOrderById(u, 'hbar', hu_x + 300.0, hu_y - 800.0)
        call HU_Select(u)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set hu_x = GetStartLocationX(0)
    set hu_y = GetStartLocationY(0)
    call SetPlayerTechResearched(Player(0), 'Rhme', 0)
    call SetCameraPosition(hu_x, hu_y)
    call IP_Begin(300.0)
endfunction

// SCENE for input-probe.py (#2948, #3353): where the command card's buttons and the item slots stand, how large their
// pictures are, and how far one shrinks under the held mouse button. Chat lines:
//   s1  a Paladin of level 10 with his four skills and six items: Move, Stop, Hold Position, Attack; Patrol; the skills
//   s2  a Goblin Merchant: eleven wares and Select Hero
//   s3  a Priest whose Heal casts itself, and an idle Peasant for the button at the left edge
//   s4  a Footman with the Backpack's two slots, the other four covered
//   s5  a Goblin Zeppelin with a Rifleman and a Peasant aboard
// input-card-grid.txt takes the pictures at 1024x768, with --size 1600x1200 input-card-grid-1600.txt.
// globals
//     real cg_x = 0.0
//     real cg_y = 0.0
// endglobals

function Scene_Stage takes nothing returns nothing
    local unit u = null
    if ip_stage == 1 then
        set u = IP_Make(Player(0), 'Hpal', cg_x, cg_y, "paladin")
        call SetHeroLevel(u, 10, false)
        call SelectHeroSkill(u, 'AHhb')
        call SelectHeroSkill(u, 'AHds')
        call SelectHeroSkill(u, 'AHad')
        call SelectHeroSkill(u, 'AHre')
        call SetUnitState(u, UNIT_STATE_MANA, 900.0)
        call UnitAddItemById(u, 'ratf')
        call UnitAddItemById(u, 'phea')
        call UnitAddItemById(u, 'bspd')
        call UnitAddItemById(u, 'ciri')
        call UnitAddItemById(u, 'rlif')
        call UnitAddItemById(u, 'pman')
    elseif ip_stage == 2 then
        call IP_Make(Player(0), 'Hpal', cg_x - 200.0, cg_y, "paladin")
        set u = IP_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ngme', cg_x, cg_y, "merchant")
    elseif ip_stage == 3 then
        call IP_Make(Player(0), 'hpea', cg_x - 200.0, cg_y, "peasant")
        set u = IP_Make(Player(0), 'hmpr', cg_x, cg_y, "priest")
        call IssueImmediateOrder(u, "healon")
    elseif ip_stage == 4 then
        call SetPlayerTechResearched(Player(0), 'Rhpm', 1)
        set u = IP_Make(Player(0), 'hfoo', cg_x, cg_y, "footman")
        call UnitAddItemById(u, 'ratf')
        call UnitAddItemById(u, 'phea')
    else
        set u = IP_Make(Player(0), 'nzep', cg_x, cg_y, "zeppelin")
        call IssueTargetOrder(IP_Make(Player(0), 'hrif', cg_x + 100.0, cg_y, "rifleman"), "smart", u)
        call IssueTargetOrder(IP_Make(Player(0), 'hpea', cg_x - 100.0, cg_y, "peasant"), "smart", u)
    endif
    call ClearSelection()
    call SelectUnit(u, true)
    call SetCameraPosition(cg_x, cg_y)
    call IP_Row("stage " + I2S(ip_stage) + " " + GetUnitName(u))
    set u = null
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    set cg_x = GetStartLocationX(0)
    set cg_y = GetStartLocationY(0)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 9000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 9000)
    call SetCameraPosition(cg_x, cg_y)
    call IP_Begin(300.0)
endfunction

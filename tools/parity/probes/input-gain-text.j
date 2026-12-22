// SCENE for input-probe.py (#2139): the "+N" over a gain that Upkeep taxes. Chat line sN gives player 1 as many paused
// Mountain Giants (7 food each) as his Upkeep needs, out of sight, and 2 s later one gain in the middle of the screen.
// The script file takes pictures while the number is up.
// Rows: the gold and lumber that came in, each time they change.
//   s1  an Ogre Lord of the creeps killed at No Upkeep, bounty 55 to 65
//   s2  the same at Low Upkeep, 70 of 100 gold
//   s3  the same at High Upkeep, 40 of 100 gold
//   s4  Transmute at a Gnoll of player 2's at Low Upkeep: 84 gold
//   s5  Boots of Speed sold to a Goblin Merchant at Low Upkeep: 125 gold
//   s6  a Grunt with Pillage at a creep's Farm at Low Upkeep: 80 gold and 20 lumber in all
//   s7  six Grunts with Pillage at a creep's Castle at No Upkeep
//   s8  a Peasant's trip to a Gold Mine at Low Upkeep: 10 gold
//   s9  a Haunted Gold Mine with an Acolyte at Low Upkeep: 10 gold each 5 s
//   s10 Transmute at a creep's Gnoll at No Upkeep: 84 gold and twice a bounty of 4 to 6
// globals
//     real gt_x = 0.0
//     real gt_y = 0.0
//     integer gt_gold = 0
//     integer gt_wood = 0
// endglobals

function GT_Look takes nothing returns nothing
    local integer gold = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)
    local integer wood = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER)
    if gold != gt_gold or wood != gt_wood then
        call IP_Row("gold " + I2S(gold - gt_gold) + " lumber " + I2S(wood - gt_wood))
        set gt_gold = gold
        set gt_wood = wood
    endif
endfunction

function GT_Kill takes nothing returns nothing
    local unit u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nogl', gt_x, gt_y, 180.0)
    local unit foot = CreateUnit(Player(0), 'hfoo', gt_x - 200.0, gt_y, 0.0)
    call UnitDamageTarget(foot, u, 5000.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
    call RemoveUnit(foot)
    set u = null
    set foot = null
endfunction

function GT_Transmute takes player p returns nothing
    local unit u = CreateUnit(p, 'ngno', gt_x, gt_y, 180.0)
    local unit a = CreateUnit(Player(0), 'Nalc', gt_x - 300.0, gt_y, 0.0)
    call PauseUnit(u, true)
    call SetHeroLevel(a, 6, false)
    call SelectHeroSkill(a, 'ANtm')
    call IssueTargetOrder(a, "transmute", u)
    set u = null
    set a = null
endfunction

function GT_Sell takes nothing returns nothing
    local unit a = CreateUnit(Player(0), 'Hpal', gt_x - 200.0, gt_y, 0.0)
    call UnitDropItemTarget(a, UnitAddItemById(a, 'bspd'), CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngme', gt_x, gt_y, 270.0))
    set a = null
endfunction

function GT_Pillage takes integer grunts, integer building returns nothing
    local unit u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), building, gt_x, gt_y, 270.0)
    call SetPlayerTechResearched(Player(0), 'Ropg', 1)
    loop
        exitwhen grunts == 0
        call IssueTargetOrder(CreateUnit(Player(0), 'ogru', gt_x - 300.0, gt_y + 80.0 * grunts - 240.0, 0.0), "attack", u)
        set grunts = grunts - 1
    endloop
    set u = null
endfunction

function GT_Trip takes nothing returns nothing
    local unit mine = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', gt_x + 400.0, gt_y, 270.0)
    call SetResourceAmount(mine, 5000)
    call CreateUnit(Player(0), 'htow', gt_x - 400.0, gt_y, 270.0)
    call IssueTargetOrder(CreateUnit(Player(0), 'hpea', gt_x + 100.0, gt_y, 0.0), "harvest", mine)
    set mine = null
endfunction

function GT_Haunted takes nothing returns nothing
    local unit mine = CreateBlightedGoldmine(Player(0), gt_x, gt_y, 270.0)
    call SetResourceAmount(mine, 5000)
    call IssueTargetOrder(CreateUnit(Player(0), 'uaco', gt_x - 350.0, gt_y, 0.0), "harvest", mine)
    set mine = null
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local integer giants = 8
    call IP_Clean()
    if n == 1 or n == 7 or n == 10 then
        set giants = 0
    elseif n == 3 then
        set giants = 16
    endif
    loop
        exitwhen giants == 0
        call PauseUnit(CreateUnit(Player(0), 'emtg', gt_x, gt_y + 2500.0, 270.0), true)
        set giants = giants - 1
    endloop
    call TriggerSleepAction(2.0)
    if n <= 3 then
        call GT_Kill()
    elseif n == 4 then
        call GT_Transmute(Player(1))
    elseif n == 5 then
        call GT_Sell()
    elseif n == 6 then
        call GT_Pillage(1, 'hhou')
    elseif n == 7 then
        call GT_Pillage(6, 'hcas')
    elseif n == 8 then
        call GT_Trip()
    elseif n == 9 then
        call GT_Haunted()
    else
        call GT_Transmute(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    endif
    call IP_Row("upkeep " + I2S(GetPlayerState(Player(0), PLAYER_STATE_GOLD_UPKEEP_RATE)))
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set gt_x = GetStartLocationX(0)
    set gt_y = GetStartLocationY(0)
    set gt_gold = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)
    set gt_wood = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER)
    call SetPlayerState(Player(PLAYER_NEUTRAL_AGGRESSIVE), PLAYER_STATE_GIVES_BOUNTY, 1)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetCameraPosition(gt_x, gt_y)
    call TimerStart(CreateTimer(), 0.05, true, function GT_Look)
    call IP_Begin(130.0)
endfunction

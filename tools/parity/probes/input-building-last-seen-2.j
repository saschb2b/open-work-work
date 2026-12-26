// SCENE for input-probe.py (#3249): more of what a player remembers of buildings under the fog: a site, an upgrade, an
// Ancient that uproots, and Neutral Passive's. The map is a flat one whose Player 0 starts in the middle (plain.w3x).
//   s1  in sight: Player 1's Ancient of War on the left, a Farm in the works and a Town Hall above, a Goblin Merchant, a
//       Gold Mine and a Tavern of Neutral Passive on the right, a Fountain of Health below
//   s2  the sight goes
//   s3  in the fog: the Ancient uproots, the Farm is finished, the Town Hall begins to become a Keep, the Merchant is
//       removed, the Gold Mine killed, the Tavern given to Player 2
//   s4  the Ancient walks 600 east, the Keep is finished
//   s5  sight at all of it
// globals
//     unit bm_ancient = null
//     unit bm_peasant = null
//     unit bm_hall = null
//     unit bm_shop = null
//     unit bm_mine = null
//     unit bm_tavern = null
//     fogmodifier bm_sight = null
//     real bm_x = 0.0
//     real bm_y = 0.0
// endglobals

function BM_See takes nothing returns nothing
    set bm_sight = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, bm_x, bm_y, 1500.0, true, false)
    call FogModifierStart(bm_sight)
endfunction

function BM_Finish takes nothing returns nothing
    call UnitSetConstructionProgress(GetEnumUnit(), 100)
endfunction

function BM_FinishFarm takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfType(g, "farm", null)
    call ForGroup(g, function BM_Finish)
    call DestroyGroup(g)
    set g = null
endfunction

function BM_Make takes integer player_id, integer id, real x, real y, string name returns unit
    return IP_Make(Player(player_id), id, bm_x + x, bm_y + y, name)
endfunction

function Scene_Stage takes nothing returns nothing
    call SetCameraPosition(bm_x, bm_y)
    set ip_keep = true
    if ip_stage == 1 then
        call FogEnable(true)
        call BM_See()
        call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 5000)
        call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, 5000)
        set bm_ancient = BM_Make(1, 'eaom', -640.0, 0.0, "ancient")
        set bm_peasant = BM_Make(1, 'hpea', -300.0, 260.0, "peasant")
        call IssueBuildOrderById(bm_peasant, 'hhou', bm_x - 256.0, bm_y + 384.0)
        set bm_hall = BM_Make(1, 'htow', 128.0, 320.0, "hall")
        set bm_shop = BM_Make(PLAYER_NEUTRAL_PASSIVE, 'ngme', 576.0, 384.0, "shop")
        set bm_mine = BM_Make(PLAYER_NEUTRAL_PASSIVE, 'ngol', 640.0, 0.0, "mine")
        set bm_tavern = BM_Make(PLAYER_NEUTRAL_PASSIVE, 'ntav', 256.0, -192.0, "tavern")
        call BM_Make(PLAYER_NEUTRAL_PASSIVE, 'nfoh', -192.0, -192.0, "fountain")
    elseif ip_stage == 2 then
        call FogModifierStop(bm_sight)
        call DestroyFogModifier(bm_sight)
    elseif ip_stage == 3 then
        call IssueImmediateOrder(bm_ancient, "unroot")
        call BM_FinishFarm()
        call IssueImmediateOrderById(bm_hall, 'hkee')
        call RemoveUnit(bm_shop)
        call KillUnit(bm_mine)
        call SetUnitOwner(bm_tavern, Player(2), true)
    elseif ip_stage == 4 then
        call IssuePointOrder(bm_ancient, "move", bm_x - 40.0, bm_y)
        call UnitSetUpgradeProgress(bm_hall, 100)
    elseif ip_stage == 5 then
        call BM_See()
    endif
    call IP_Row("ancient " + IP_Round(GetUnitX(bm_ancient) - bm_x) + " hall " + I2S(GetUnitTypeId(bm_hall)))
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set bm_x = GetStartLocationX(0)
    set bm_y = GetStartLocationY(0)
    call SetTimeOfDay(12.0)
    call SetTimeOfDayScale(0.0)
    call SetCameraPosition(bm_x, bm_y)
    call IP_Begin(60.0)
endfunction

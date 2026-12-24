// SCENE for input-probe.py (#2212): what the info panel tells a player of another player's unit.
//   s1 an enemy Footman: two ranks of swords, one of armor, Inner Fire and Slow
//   s2 the same of an ally without shared control
//   s3 the same of the player's own
//   s4 an enemy Priest with both ranks of training
//   s5 the same of the player's own
//   s6 an enemy Paladin of level 3 with three items
//   s7 the same of an ally without shared control
//   s8 the same of an ally with shared control
//   s9 an Ogre Warrior of the creeps with Slow
//   s10 an enemy Farm with two ranks of masonry
//   s11 an enemy Footman without any upgrade
// globals
//     real ep_x = 0.0
//     real ep_y = 0.0
//     player ep_p = null
// endglobals

function EP_Tech takes player p returns nothing
    call SetPlayerTechResearched(p, 'Rhme', 2)
    call SetPlayerTechResearched(p, 'Rhar', 1)
    call SetPlayerTechResearched(p, 'Rhpt', 2)
    call SetPlayerTechResearched(p, 'Rhst', 2)
    call SetPlayerTechResearched(p, 'Rhac', 2)
endfunction

function EP_Ally takes player p, boolean control returns nothing
    call SetPlayerAlliance(Player(0), p, ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(p, Player(0), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(p, Player(0), ALLIANCE_SHARED_VISION, true)
    call SetPlayerAlliance(p, Player(0), ALLIANCE_SHARED_CONTROL, control)
endfunction

function EP_Pick takes unit u returns nothing
    call ClearSelection()
    call SelectUnit(u, true)
endfunction

// The unit with its friend's Inner Fire and its foe's Slow; both casters go once they have cast.
function EP_Buffed takes player friend, player foe, integer id returns nothing
    local unit u = IP_Make(friend, id, ep_x, ep_y, "it")
    local unit a = CreateUnit(friend, 'hmpr', ep_x - 200.0, ep_y + 100.0, 0.0)
    local unit b = CreateUnit(foe, 'hsor', ep_x + 250.0, ep_y + 100.0, 180.0)
    call PauseUnit(u, true)
    call SetUnitState(a, UNIT_STATE_MANA, 200.0)
    call SetUnitState(b, UNIT_STATE_MANA, 200.0)
    call IssueTargetOrder(a, "innerfire", u)
    call IssueTargetOrder(b, "slow", u)
    call TriggerSleepAction(1.6)
    call RemoveUnit(a)
    call RemoveUnit(b)
    call EP_Pick(u)
endfunction

function EP_Hero takes player p returns nothing
    local unit u = IP_Make(p, 'Hpal', ep_x, ep_y, "hero")
    call SetHeroLevel(u, 3, false)
    call AddHeroXP(u, 60, false)
    call UnitAddItemById(u, 'ratf')
    call UnitAddItemById(u, 'phea')
    call UnitAddItemById(u, 'stwp')
    call PauseUnit(u, true)
    call EP_Pick(u)
endfunction

function Scene_Stage takes nothing returns nothing
    call EP_Tech(Player(0))
    call EP_Tech(Player(1))
    call EP_Tech(Player(2))
    if ip_stage == 1 then
        call EP_Buffed(Player(1), Player(0), 'hfoo')
    elseif ip_stage == 2 then
        call EP_Ally(Player(2), false)
        call EP_Buffed(Player(2), Player(1), 'hfoo')
    elseif ip_stage == 3 then
        call EP_Buffed(Player(0), Player(1), 'hfoo')
    elseif ip_stage == 4 then
        call EP_Pick(IP_Make(Player(1), 'hmpr', ep_x, ep_y, "priest"))
    elseif ip_stage == 5 then
        call EP_Pick(IP_Make(Player(0), 'hmpr', ep_x, ep_y, "priest"))
    elseif ip_stage == 6 then
        call EP_Hero(Player(1))
    elseif ip_stage == 7 then
        call EP_Ally(Player(2), false)
        call EP_Hero(Player(2))
    elseif ip_stage == 8 then
        call EP_Ally(Player(2), true)
        call EP_Hero(Player(2))
    elseif ip_stage == 9 then
        call EP_Buffed(Player(PLAYER_NEUTRAL_AGGRESSIVE), Player(0), 'nogr')
    elseif ip_stage == 10 then
        call EP_Pick(IP_Make(Player(1), 'hhou', ep_x, ep_y, "farm"))
    elseif ip_stage == 11 then
        call EP_Pick(IP_Make(Player(3), 'hfoo', ep_x, ep_y, "plain"))
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ep_x = 128.0 * R2I(GetStartLocationX(0) / 128.0)
    set ep_y = 128.0 * R2I(GetStartLocationY(0) / 128.0)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(ep_x, ep_y)
    call IP_Begin(80.0)
endfunction

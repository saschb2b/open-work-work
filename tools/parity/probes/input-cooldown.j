// SCENE for input-probe.py: ability cooldown sweeps, disabled-by-mana buttons and autocast frames on the command card.
// Stage s1: a level 3 Paladin casts Holy Light (cooldown 5 s) on a wounded Footman; the script shoots the card at
// intervals. Stage s2: the same Paladin with no mana. Stage s3: a Priest with Heal on autocast (frame) and Inner Fire.
// Stage s4: a Sorceress casts Slow on an enemy (cooldown 1 s) and Invisibility. Read the pictures (card region
// x 780 to 1024, y 585 to 768).
// globals
//     unit cd_hero = null
//     real cd_x = 0.0
//     real cd_y = 0.0
// endglobals

function Scene_Stage takes nothing returns nothing
    local unit u
    local unit f
    call SetPlayerState(Player(0), PLAYER_STATE_FOOD_CAP_CEILING, 300)
    call SetCameraPosition(cd_x, cd_y)
    if ip_stage == 1 or ip_stage == 2 then
        set cd_hero = IP_Make(Player(0), 'Hpal', cd_x, cd_y, "hero")
        call SetHeroLevel(cd_hero, 3, false)
        call SelectHeroSkill(cd_hero, 'AHhb')
        set f = IP_Make(Player(0), 'hfoo', cd_x + 150.0, cd_y, "foot")
        call SetWidgetLife(f, 100.0)
        call SelectUnit(cd_hero, true)
        if ip_stage == 1 then
            call IssueTargetOrder(cd_hero, "holybolt", f)
        else
            call SetUnitState(cd_hero, UNIT_STATE_MANA, 0.0)
        endif
    elseif ip_stage == 3 then
        set u = IP_Make(Player(0), 'hmpr', cd_x, cd_y, "priest")
        call IssueImmediateOrder(u, "healon")
        call SelectUnit(u, true)
    elseif ip_stage == 4 then
        set u = IP_Make(Player(0), 'hsor', cd_x, cd_y, "sorc")
        set f = IP_Make(Player(2), 'hfoo', cd_x + 200.0, cd_y, "enemy")
        call SetUnitAcquireRange(f, 0.0)
        call SelectUnit(u, true)
        call IssueTargetOrder(u, "slow", f)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set cd_x = GetStartLocationX(0)
    set cd_y = GetStartLocationY(0)
    call SetCameraPosition(cd_x, cd_y)
    call IP_Begin(900.0)
endfunction

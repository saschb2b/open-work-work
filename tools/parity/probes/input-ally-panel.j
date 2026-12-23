// SCENE for input-probe.py: what the panel of another player's unit says (#2947), and which group of a selection is the
// active one (#3330). Chat line sN makes and selects the units of a stage; the script input-ally-panel.txt takes the
// pictures. Player 1 has 1234 gold and 567 lumber, a Town Hall and three Footmen away from the camera.
//   s1 his Footman, s2 his level 3 Paladin with half a level's experience, s3 his Town Hall, s4 his Farm,
//   s5 his Guard Tower, s6 his Barracks that trains a Footman: all as an ally with shared vision
//   s7 the Farm of an ally without shared vision, s8 of one who shares control, s9 of a player neither ally nor enemy,
//   s10 of an enemy; s11 the Paladin of one who shares control, s12 of an enemy; s13 the player's own Farm
//   s14 his Ogre Warrior (level 3), s15 his Peasant
// For the active group: a Paladin at 350,312 of the screen, Footmen at 500,322 and 578,322, a Peasant at 692,312
//   s20 nothing selected: the script clicks the Footman and Shift-clicks the Paladin and the Peasant
//   s21 the same with the Peasant, then both Footmen, then the Peasant away; and the Peasant, then a box with Shift
//   s22 a box round all; s23 SelectUnit for Footman, Paladin, Peasant
//   s24 the Footman, then SelectGroupBJ of the Paladin and the Peasant; s25 one Footman holds, the other stands idle
// globals
//     unit ap_hero = null
//     unit ap_foot = null
//     unit ap_two = null
//     unit ap_pea = null
//     real ap_x = 0.0
//     real ap_y = 0.0
// endglobals

function AP_Ally takes integer how returns nothing
    call SetPlayerAllianceStateBJ(Player(1), Player(0), how)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), how)
endfunction

function AP_Look takes player p, integer id returns unit
    local unit u = IP_Make(p, id, ap_x, ap_y, "it")
    call UnitRemoveAbility(u, 'Aatk')
    call SelectUnit(u, true)
    return u
endfunction

function AP_Relation takes integer n returns nothing
    if n == 7 then
        call AP_Ally(bj_ALLIANCE_ALLIED)
    elseif n == 8 or n == 11 then
        call AP_Ally(bj_ALLIANCE_ALLIED_ADVUNITS)
    elseif n == 9 then
        call AP_Ally(bj_ALLIANCE_NEUTRAL)
    elseif n == 10 or n == 12 then
        call AP_Ally(bj_ALLIANCE_UNALLIED)
    else
        call AP_Ally(bj_ALLIANCE_ALLIED_VISION)
    endif
endfunction

function AP_Theirs takes integer n returns nothing
    local unit u = null
    local integer i = 0
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 1234)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, 567)
    call IP_Make(Player(1), 'htow', ap_x + 1800.0, ap_y, "hall")
    loop
        exitwhen i == 3
        call IP_Make(Player(1), 'hfoo', ap_x + 1500.0, ap_y - 400.0 + 100.0 * i, "army")
        set i = i + 1
    endloop
    if n == 1 then
        call AP_Look(Player(1), 'hfoo')
    elseif n == 2 or n == 11 or n == 12 then
        set u = AP_Look(Player(1), 'Hpal')
        call SetHeroLevel(u, 3, false)
        call AddHeroXP(u, 200, false)
    elseif n == 3 then
        call AP_Look(Player(1), 'htow')
    elseif n == 4 or n == 7 or n == 8 or n == 9 or n == 10 then
        call AP_Look(Player(1), 'hhou')
    elseif n == 5 then
        set u = IP_Make(Player(1), 'hgtw', ap_x, ap_y, "it")
        call SelectUnit(u, true)
    elseif n == 6 then
        set u = AP_Look(Player(1), 'hbar')
        call IssueTrainOrderByIdBJ(u, 'hfoo')
    elseif n == 13 then
        call AP_Look(Player(0), 'hhou')
    elseif n == 14 then
        call AP_Look(Player(1), 'nogr')
    elseif n == 15 then
        call AP_Look(Player(1), 'hpea')
    endif
endfunction

function AP_Group takes integer n returns nothing
    local group g = null
    set ap_hero = IP_Make(Player(0), 'Hpal', ap_x - 280.0, ap_y, "paladin")
    set ap_foot = IP_Make(Player(0), 'hfoo', ap_x, ap_y, "foot")
    set ap_two = IP_Make(Player(0), 'hfoo', ap_x + 130.0, ap_y, "two")
    set ap_pea = IP_Make(Player(0), 'hpea', ap_x + 330.0, ap_y, "peasant")
    if n == 23 then
        call SelectUnit(ap_foot, true)
        call SelectUnit(ap_hero, true)
        call SelectUnit(ap_pea, true)
    elseif n == 24 then
        call SelectUnit(ap_foot, true)
        set g = CreateGroup()
        call GroupAddUnit(g, ap_hero)
        call GroupAddUnit(g, ap_pea)
        call SelectGroupBJ(g)
        call DestroyGroup(g)
    elseif n == 25 then
        call SelectUnit(ap_foot, true)
        call SelectUnit(ap_two, true)
        call IssueImmediateOrder(ap_two, "holdposition")
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    call ClearSelection()
    call AP_Relation(ip_stage)
    if ip_stage < 20 then
        call AP_Theirs(ip_stage)
    else
        call AP_Group(ip_stage)
    endif
    call SetCameraPosition(ap_x, ap_y)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ap_x = GetStartLocationX(0)
    set ap_y = GetStartLocationY(0)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(ap_x, ap_y)
    call IP_Begin(200.0)
endfunction

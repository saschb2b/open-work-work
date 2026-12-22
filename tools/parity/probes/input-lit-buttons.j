// SCENE for input-probe.py (#3310): which button of an ability that is on has the green frame. Chat line sN makes one
// unit, gives it its order at once and selects it; the script takes the picture 5 s later.
// Rows: order and what the order call returned, then "now" with the unit's name and its order id after 4 s.
//   forms:    s1 Crypt Fiend burrow, s2 Druid of the Claw bearform, s3 Druid of the Talon ravenform, s4 Gargoyle
//             stoneform, s5 Myrmidon submerge, s6 Tinker robogoblin, s7 Archer ambush at night, s8 Spirit Walker
//             uncorporealform, s9 the same with corporealform, s10 Ancient Protector unroot
//   switches: s11 Footman defend, s12 Naga Sea Witch manashieldon, s13 Demon Hunter immolation, s14 Faerie Dragon
//             manaflareon, s15 Blademaster windwalk
//   s16 a Peasant that has fetched gold and has no hall to bring it to
//   autocasts: s17 Priest healon, s18 Priestess of the Moon flamingarrowson, s19 Peasant repairon
//   orders:   s20 Footman holdposition, s21 move, s22 patrol, s23 attack to a point 2000 away, s24 Archmage blizzard
//   s25 the Faerie Dragon's manaflareon with a stop 1 s later, s26 Berserker berserk
//   on the way: s27 Archmage blizzard at a point 2000 away, s28 Footman smart to it
//   at work:  s29 Footman that fights a creep without an order, s30 Peasant repair, s31 Peasant that builds a Farm
// globals
//     integer array lb_id
//     string array lb_order
//     integer array lb_skill
//     integer lb_n = 0
//     unit lb_u = null
//     timer lb_wait = null
//     real lb_x = 0.0
//     real lb_y = 0.0
// endglobals

function LB_Add takes integer id, string order, integer skill returns nothing
    set lb_n = lb_n + 1
    set lb_id[lb_n] = id
    set lb_order[lb_n] = order
    set lb_skill[lb_n] = skill
endfunction

function LB_Now takes nothing returns nothing
    call IP_Row("now " + GetUnitName(lb_u) + " " + I2S(GetUnitCurrentOrder(lb_u)))
endfunction

function LB_Said takes boolean b returns nothing
    if b then
        call IP_Row("order " + lb_order[ip_stage] + " true")
    else
        call IP_Row("order " + lb_order[ip_stage] + " false")
    endif
endfunction

function LB_Stop takes nothing returns nothing
    if IssueImmediateOrder(lb_u, "stop") then
        call IP_Row("stop true")
    else
        call IP_Row("stop false")
    endif
    call TimerStart(lb_wait, 3.0, false, function LB_Now)
endfunction

function Scene_Stage takes nothing returns nothing
    local unit mine = null
    set lb_u = IP_Make(Player(0), lb_id[ip_stage], lb_x, lb_y, "u" + I2S(ip_stage))
    call SetUnitState(lb_u, UNIT_STATE_MANA, 200.0)
    if lb_skill[ip_stage] != 0 then
        call SetHeroLevel(lb_u, 6, false)
        call SelectHeroSkill(lb_u, lb_skill[ip_stage])
        call SetUnitState(lb_u, UNIT_STATE_MANA, 400.0)
    endif
    if lb_order[ip_stage] == "ambush" then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
    else
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    endif
    if lb_order[ip_stage] == "harvest" then
        set mine = IP_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', lb_x - 320.0, lb_y, "mine")
        call SetResourceAmount(mine, 5000)
        call LB_Said(IssueTargetOrder(lb_u, "harvest", mine))
    elseif ip_stage == 24 then
        call LB_Said(IssuePointOrder(lb_u, "blizzard", lb_x + 400.0, lb_y))
    elseif ip_stage >= 21 and ip_stage <= 23 or ip_stage == 27 or ip_stage == 28 then
        call LB_Said(IssuePointOrder(lb_u, lb_order[ip_stage], lb_x * 0.6, lb_y * 0.6))
    elseif ip_stage == 29 then
        call IP_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nogm', lb_x + 200.0, lb_y, "foe")
    elseif ip_stage == 30 then
        set mine = IP_Make(Player(0), 'hhou', lb_x + 200.0, lb_y, "farm")
        call SetUnitState(mine, UNIT_STATE_LIFE, 100.0)
        call LB_Said(IssueTargetOrder(lb_u, "repair", mine))
    elseif ip_stage == 31 then
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 500)
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 500)
        call LB_Said(IssueBuildOrder(lb_u, "farm", lb_x + 256.0, lb_y))
    else
        call LB_Said(IssueImmediateOrder(lb_u, lb_order[ip_stage]))
    endif
    call SelectUnit(lb_u, true)
    call SetCameraPosition(lb_x, lb_y)
    if ip_stage == 25 then
        call TimerStart(lb_wait, 1.0, false, function LB_Stop)
    else
        call TimerStart(lb_wait, 4.0, false, function LB_Now)
    endif
    set mine = null
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set lb_wait = CreateTimer()
    set lb_x = GetStartLocationX(0)
    set lb_y = GetStartLocationY(0)
    call SetPlayerTechResearched(Player(0), 'Rubu', 1)
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call SetPlayerTechResearched(Player(0), 'Redt', 2)
    call SetPlayerTechResearched(Player(0), 'Rusf', 1)
    call SetPlayerTechResearched(Player(0), 'Rnsb', 1)
    call SetPlayerTechResearched(Player(0), 'Rhde', 1)
    call SetPlayerTechResearched(Player(0), 'Robk', 1)
    call LB_Add('ucry', "burrow", 0)
    call LB_Add('edoc', "bearform", 0)
    call LB_Add('edot', "ravenform", 0)
    call LB_Add('ugar', "stoneform", 0)
    call LB_Add('nmyr', "submerge", 0)
    call LB_Add('Ntin', "robogoblin", 'ANrg')
    call LB_Add('earc', "ambush", 0)
    call LB_Add('ospw', "uncorporealform", 0)
    call LB_Add('ospw', "corporealform", 0)
    call LB_Add('etrp', "unroot", 0)
    call LB_Add('hfoo', "defend", 0)
    call LB_Add('Nngs', "manashieldon", 'ANms')
    call LB_Add('Edem', "immolation", 'AEim')
    call LB_Add('efdr', "manaflareon", 0)
    call LB_Add('Obla', "windwalk", 'AOwk')
    call LB_Add('hpea', "harvest", 0)
    call LB_Add('hmpr', "healon", 0)
    call LB_Add('Emoo', "flamingarrowson", 'AHfa')
    call LB_Add('hpea', "repairon", 0)
    call LB_Add('hfoo', "holdposition", 0)
    call LB_Add('hfoo', "move", 0)
    call LB_Add('hfoo', "patrol", 0)
    call LB_Add('hfoo', "attack", 0)
    call LB_Add('Hamg', "blizzard", 'AHbz')
    call LB_Add('efdr', "manaflareon", 0)
    call LB_Add('otbk', "berserk", 0)
    call LB_Add('Hamg', "blizzard", 'AHbz')
    call LB_Add('hfoo', "smart", 0)
    call LB_Add('hfoo', "none", 0)
    call LB_Add('hpea', "repair", 0)
    call LB_Add('hpea', "farm", 0)
    call SetCameraPosition(lb_x, lb_y)
    call IP_Begin(900.0)
endfunction

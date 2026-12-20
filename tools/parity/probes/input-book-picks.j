// SCENE for input-probe.py (#3238): how many of its listed abilities a Spell Book holds, and how a custom Hero map
// fills a Hero's slots with them. Chat line sN.
//   s1, s2  each Spell Book is given to 60 Footmen; a row BOOK says how many of them got which of the listed abilities
//           (a mask: 1 = the first of the list, 2 = the second, 4, 8)
//   s3  the flow of Custom Hero Line War: a level 10 Paladin gets a Spell Book (0 to 5 abilities) that holds one
//       Engineering Upgrade, the upgrade is set to the slot's level and the book is forbidden, twice; s4: he learns both
//   s5  SetUnitAbilityLevel for abilities the unit does not have; s6: s3 without forbidding the books
//   s7  the whole flow: four picks fill the Paladin's four slots in order; s8: he learns each new skill twice and the
//       last one once; s9: his Hero Skills page (the script clicks the button)
//   s10 a Paladin with an allowed book of War Stomp, Thunder Clap and Devotion Aura, the first two set to level 2, and
//       the orders of the two given by the script
//   s11 a Footman with Devotion Aura added and set to level 3, whose info panel shows the armor
// The custom abilities are in a copy of the stock map (--stock), made by maptool -objects with
//   -new Aspb (eleven times) -new ANeg -new Aspb -new ANeg -new Aspb, -obj A0xx.aite=0 for every book and
//   A000 AHad 0 5 | A001 AHad,AHab,AOae 0 5 | A002..A00A AHad,AHab,AOae,AUau with 1 2 | 0 2 | 2 2 | 5 1 | 0 0 | 2 4 |
//   3 11 | 0 4 | 0 1 (spb1:1 spb3:1 spb4:1); A00B.alev=4 Neg3:1..4 AHhb,AHtb AHds,AHtb AHad,AHtb AHre,AHtb;
//   A00D the same with ANcs; A00C holds A00B and A00E holds A00D, both 0 5, aher=1
// and, after four more -new ANeg -new Aspb and one -new Aspb: A00F, A00H, A00J, A00L like A00B with AHtb, AOws, AOcl,
//   AHav (no stock pair of ANeg's other columns names these), each in the book after it (0 5, aher=1); A00N AOws,AHtc,AHad 3 3
// globals
//     integer bp_book = 0
//     real bp_x = 0.0
//     real bp_y = 0.0
//     unit bp_hero = null
// endglobals

function BP_Book takes nothing returns nothing
    local integer i = 0
    local integer m
    local integer array n
    local string s = ""
    local unit u
    loop
        exitwhen i == 60
        set u = CreateUnit(Player(0), 'hfoo', bp_x, bp_y, 270.0)
        call UnitAddAbility(u, bp_book)
        set m = 0
        if GetUnitAbilityLevel(u, 'AHad') > 0 then
            set m = m + 1
        endif
        if GetUnitAbilityLevel(u, 'AHab') > 0 then
            set m = m + 2
        endif
        if GetUnitAbilityLevel(u, 'AOae') > 0 then
            set m = m + 4
        endif
        if GetUnitAbilityLevel(u, 'AUau') > 0 then
            set m = m + 8
        endif
        set n[m] = n[m] + 1
        call RemoveUnit(u)
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i == 16
        if n[i] > 0 then
            set s = s + " " + I2S(i) + ":" + I2S(n[i])
        endif
        set i = i + 1
    endloop
    call IP_Row("BOOK " + I2S(bp_book - 'A000') + s)
endfunction

function BP_Levels takes string what returns nothing
    local unit u = bp_hero
    call IP_Row(what + " books " + I2S(GetUnitAbilityLevel(u, 'A00C')) + I2S(GetUnitAbilityLevel(u, 'A00E')) + " upgrades " + I2S(GetUnitAbilityLevel(u, 'A00B')) + I2S(GetUnitAbilityLevel(u, 'A00D')) + " old " + I2S(GetUnitAbilityLevel(u, 'AHhb')) + I2S(GetUnitAbilityLevel(u, 'AHds')) + I2S(GetUnitAbilityLevel(u, 'AHad')) + I2S(GetUnitAbilityLevel(u, 'AHre')) + " new " + I2S(GetUnitAbilityLevel(u, 'AHtb')) + I2S(GetUnitAbilityLevel(u, 'ANcs')) + " points " + I2S(GetHeroSkillPoints(u)))
endfunction

function BP_Pick takes integer book, integer upgrade, integer slot, boolean hide returns nothing
    local boolean added = UnitAddAbility(bp_hero, book)
    local integer level = SetUnitAbilityLevel(bp_hero, upgrade, slot)
    if hide then
        call SetPlayerAbilityAvailable(Player(0), book, false)
    endif
    call IP_Row("PICK " + I2S(slot) + " set " + I2S(level))
    if not added then
        call IP_Row("PICK refused")
    endif
endfunction

function BP_Four takes nothing returns nothing
    call BP_Pick('A00G', 'A00F', 1, true)
    call BP_Pick('A00I', 'A00H', 2, true)
    call BP_Pick('A00K', 'A00J', 3, true)
    call BP_Pick('A00M', 'A00L', 4, true)
endfunction

function BP_Skills takes string what returns nothing
    local unit u = bp_hero
    call IP_Row(what + " upgrades " + I2S(GetUnitAbilityLevel(u, 'A00F')) + I2S(GetUnitAbilityLevel(u, 'A00H')) + I2S(GetUnitAbilityLevel(u, 'A00J')) + I2S(GetUnitAbilityLevel(u, 'A00L')) + " old " + I2S(GetUnitAbilityLevel(u, 'AHhb')) + I2S(GetUnitAbilityLevel(u, 'AHds')) + I2S(GetUnitAbilityLevel(u, 'AHad')) + I2S(GetUnitAbilityLevel(u, 'AHre')) + " new " + I2S(GetUnitAbilityLevel(u, 'AHtb')) + I2S(GetUnitAbilityLevel(u, 'AOws')) + I2S(GetUnitAbilityLevel(u, 'AOcl')) + I2S(GetUnitAbilityLevel(u, 'AHav')) + " points " + I2S(GetHeroSkillPoints(u)))
endfunction

function BP_Order takes string order returns nothing
    if IssueImmediateOrder(bp_hero, order) then
        call IP_Row("ORDER " + order + " taken")
    else
        call IP_Row("ORDER " + order + " refused")
    endif
endfunction

function BP_Hero takes nothing returns nothing
    set bp_hero = IP_Make(Player(0), 'Hpal', bp_x, bp_y, "hero")
    call SetHeroLevel(bp_hero, 10, false)
    call SelectUnit(bp_hero, true)
    call SetCameraPosition(bp_x, bp_y)
endfunction

function Scene_Stage takes nothing returns nothing
    local integer i = 0
    local unit u
    if ip_stage <= 2 then
        loop
            exitwhen i == 6 or (ip_stage == 2 and i == 5)
            set bp_book = 'A000' + (ip_stage - 1) * 6 + i
            if bp_book == 'A000' + 10 then
                set bp_book = 'A00A'
            endif
            call ExecuteFunc("BP_Book")
            set i = i + 1
        endloop
    elseif ip_stage == 3 or ip_stage == 6 then
        call BP_Hero()
        call SetPlayerAbilityAvailable(Player(0), 'A00C', true)
        call SetPlayerAbilityAvailable(Player(0), 'A00E', true)
        call BP_Pick('A00C', 'A00B', 2, ip_stage == 3)
        call BP_Pick('A00E', 'A00D', 4, ip_stage == 3)
        call BP_Levels("PICKED")
    elseif ip_stage == 4 then
        call BP_Hero()
        call BP_Pick('A00C', 'A00B', 2, true)
        call BP_Pick('A00E', 'A00D', 4, true)
        call SelectHeroSkill(bp_hero, 'AHtb')
        call SelectHeroSkill(bp_hero, 'AHtb')
        call SelectHeroSkill(bp_hero, 'ANcs')
        call SelectHeroSkill(bp_hero, 'AHhb')
        call BP_Levels("LEARNED")
    elseif ip_stage == 5 then
        call BP_Hero()
        call IP_Row("SET upgrade " + I2S(SetUnitAbilityLevel(bp_hero, 'A00B', 3)) + " unlearned " + I2S(SetUnitAbilityLevel(bp_hero, 'AHhb', 2)) + " foreign " + I2S(SetUnitAbilityLevel(bp_hero, 'AHtb', 2)) + " level " + I2S(GetUnitAbilityLevel(bp_hero, 'AHtb')))
        call BP_Levels("UNOWNED")
        set u = IP_Make(Player(0), 'hfoo', bp_x + 300.0, bp_y, "foot")
        call IP_Row("SET foot " + I2S(SetUnitAbilityLevel(u, 'AHad', 2)) + " level " + I2S(GetUnitAbilityLevel(u, 'AHad')))
    elseif ip_stage >= 7 and ip_stage <= 9 then
        call BP_Hero()
        call BP_Four()
        call BP_Skills("SLOTS")
        if ip_stage == 8 then
            call SelectHeroSkill(bp_hero, 'AHtb')
            call SelectHeroSkill(bp_hero, 'AHtb')
            call SelectHeroSkill(bp_hero, 'AOws')
            call SelectHeroSkill(bp_hero, 'AOws')
            call SelectHeroSkill(bp_hero, 'AOcl')
            call SelectHeroSkill(bp_hero, 'AOcl')
            call SelectHeroSkill(bp_hero, 'AHav')
            call BP_Skills("SKILLS")
        endif
    elseif ip_stage == 10 then
        call BP_Hero()
        call UnitAddAbility(bp_hero, 'A00N')
        call SetUnitState(bp_hero, UNIT_STATE_MANA, 900.0)
        call IP_Row("BOOKED " + I2S(SetUnitAbilityLevel(bp_hero, 'AOws', 2)) + I2S(SetUnitAbilityLevel(bp_hero, 'AHtc', 2)))
        call BP_Order("stomp")
        call BP_Order("thunderclap")
    elseif ip_stage == 11 then
        set u = IP_Make(Player(0), 'hfoo', bp_x, bp_y, "foot")
        call UnitAddAbility(u, 'AHad')
        call IP_Row("AURA " + I2S(SetUnitAbilityLevel(u, 'AHad', 3)))
        call SelectUnit(u, true)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set bp_x = GetStartLocationX(0)
    set bp_y = GetStartLocationY(0)
    call IP_Begin(60.0)
endfunction

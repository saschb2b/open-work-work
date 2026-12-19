// SCENE for input-probe.py (#3024): which model a carrier of Disease Cloud or of another aura wears, and when it goes.
// Rows of units of Player 0 (Player 1, an ally, has Disease Cloud researched) stand before the camera; chat line sN.
//   s1  Plaguebearer, Plague Treant, Plague Ward, Abomination / Player 1's Abomination, Footman + Aap3, + Aap4, + Aapl
//   s2  Footman + Aap1, Player 1's + Aap1, + Aap2, + Apts / + A000 (Aap3, other art), + A001 (Aap1), Player 1's
//       + A001, + A002 (Aap2 with art)
//   s3  Footman + A003 (Aap3, research needed), Player 1's + A003, + A004 (Aap1, no research needed), Farm + Aap3 /
//       Paladin + Aap3, flying Gryphon + Aap3, Plaguebearer twice as large, half see-through Plaguebearer
//   s4  eight Plaguebearers; s5: they turn invisible, belong to an enemy and turn invisible, are paused, hidden, lose
//       the ability / die, are hexed, get an illusion, get the ability forbidden (SetPlayerAbilityAvailable)
//   s6  2.5 seconds later: the hidden one is shown, the ability is given back and allowed
//   s7  Kodo Beast, Gnoll Overseer (ACac), Footman + Aabr, Ogre Lord (SCae) / Footman + ACat, + ACba, + ACav, + ACua
//   s8  Footman + ACvp, + ACah, + Aoar, + ACac / + Aakb, + AOae, + Aasl, + ANre
//   s9  Footman + Aap3, Player 1's Abomination, Plague Treant, Paladin + Aap3 / Farm + Aap3, Footman + ACav,
//       Plaguebearer, Plague Ward; s10: all die
//   s11 five enemy Plaguebearers; s12: they are stunned, put to sleep, banished, cycloned and made invisible; after
//       two seconds each gets a Footman of Player 0 beside it, and a row INFECTED says whether he caught the disease
//   s13 Neutral Hostile Plaguebearer, Plague Treant, Footman + Aap3, Neutral Passive Plaguebearer / a Plaguebearer and
//       its illusion, a Farm + Aap3 being built, Footman + ACav; s14: the Footman is paused, the rest die
//   s15 at midnight a Neutral Hostile Plaguebearer, asleep, and Plague Treant
// The custom abilities are in a copy of the stock map (--stock), made by
//   maptool -objects "(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -new Aap3 -new Aap1 -new Aap2 -new Aap3 -new Aap1
//     -obj "A000.atat=Abilities\\Spells\\Human\\Brilliance\\Brilliance.mdl" -obj "A001.anam=Own Cloud"
//     -obj "A002.atat=Abilities\\Spells\\Human\\Brilliance\\Brilliance.mdl" -obj A003.achd=1 -obj A004.achd=0 -save stock.w3m
// globals
//     real ca_x = 0.0
//     real ca_y = 0.0
//     unit array ca_u
//     unit ca_hero = null
//     unit array ca_v
// endglobals

function CA_Put takes integer slot, player p, integer id, integer abil returns unit
    local real x = ca_x - 690.0 + 460.0 * ModuloInteger(slot, 4)
    local real y = ca_y + 330.0 - 560.0 * (slot / 4)
    local unit u = IP_Make(p, id, x, y, "u" + I2S(slot))
    call UnitRemoveAbility(u, 'Aatk')
    if abil != 0 then
        call UnitAddAbility(u, abil)
    endif
    set ca_u[slot] = u
    return u
endfunction

function CA_Cast takes integer id, integer skill, string order, integer target returns nothing
    local unit u = IP_Make(Player(0), id, GetUnitX(ca_u[target]) + 150.0, GetUnitY(ca_u[target]) + 190.0, "caster")
    call UnitRemoveAbility(u, 'Aatk')
    call SelectHeroSkill(u, skill)
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call SetUnitState(u, UNIT_STATE_MANA, 500.0)
    call IP_Row("CAST " + order + " " + I2S(GetUnitAbilityLevel(u, skill)))
    call IssueTargetOrder(u, order, ca_u[target])
endfunction

function CA_Infected takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 5
        call IP_Row("INFECTED " + I2S(i) + " " + I2S(GetUnitAbilityLevel(ca_v[i], 'Bapl')))
        set i = i + 1
    endloop
endfunction

function CA_Victims takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 5
        set ca_v[i] = IP_Make(Player(0), 'hfoo', GetUnitX(ca_u[i]) - 110.0, GetUnitY(ca_u[i]) - 60.0, "victim")
        call UnitRemoveAbility(ca_v[i], 'Aatk')
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 1.5, false, function CA_Infected)
endfunction

function CA_SiteUnit takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) == 'hhou' then
        call UnitAddAbility(GetEnumUnit(), 'Aap3')
        set ip_made[ip_mades] = GetEnumUnit()
        set ip_mades = ip_mades + 1
        call IP_Row("SITE")
    endif
endfunction

function CA_Site takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(0), null)
    call ForGroup(g, function CA_SiteUnit)
    call DestroyGroup(g)
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local integer i = 0
    local player me = Player(0)
    local player ally = Player(1)
    set ip_keep = n == 4 or n == 5 or n == 9 or n == 11 or n == 13
    if n == 1 then
        call CA_Put(0, me, 'nmpg', 0)
        call CA_Put(1, me, 'nepl', 0)
        call CA_Put(2, me, 'uplg', 0)
        call CA_Put(3, me, 'uabo', 0)
        call CA_Put(4, ally, 'uabo', 0)
        call CA_Put(5, me, 'hfoo', 'Aap3')
        call CA_Put(6, me, 'hfoo', 'Aap4')
        call CA_Put(7, me, 'hfoo', 'Aapl')
    elseif n == 2 then
        call CA_Put(0, me, 'hfoo', 'Aap1')
        call CA_Put(1, ally, 'hfoo', 'Aap1')
        call CA_Put(2, me, 'hfoo', 'Aap2')
        call CA_Put(3, me, 'hfoo', 'Apts')
        call CA_Put(4, me, 'hfoo', 'A000')
        call CA_Put(5, me, 'hfoo', 'A001')
        call CA_Put(6, ally, 'hfoo', 'A001')
        call CA_Put(7, me, 'hfoo', 'A002')
    elseif n == 3 then
        call CA_Put(0, me, 'hfoo', 'A003')
        call CA_Put(1, ally, 'hfoo', 'A003')
        call CA_Put(2, me, 'hfoo', 'A004')
        call CA_Put(3, me, 'hhou', 'Aap3')
        call CA_Put(4, me, 'Hpal', 'Aap3')
        call CA_Put(5, me, 'hgry', 'Aap3')
        call SetUnitScale(CA_Put(6, me, 'nmpg', 0), 2.0, 2.0, 2.0)
        call SetUnitVertexColor(CA_Put(7, me, 'nmpg', 0), 255, 255, 255, 100)
    elseif n == 4 then
        loop
            exitwhen i == 8
            call CA_Put(i, me, 'nmpg', 0)
            set i = i + 1
        endloop
        call SetUnitOwner(ca_u[1], Player(2), true)
        call SetUnitOwner(ca_u[5], Player(2), true)
        call SetUnitOwner(ca_u[7], ally, true)
        set ca_hero = IP_Make(me, 'Oshd', ca_x - 230.0, ca_y - 480.0, "hexer")
        call SelectHeroSkill(ca_hero, 'AOhx')
        call SetUnitState(ca_hero, UNIT_STATE_MANA, 500.0)
        call UnitRemoveAbility(ca_hero, 'Aatk')
    elseif n == 5 then
        call UnitAddAbility(ca_u[0], 'Apiv')
        call UnitAddAbility(ca_u[1], 'Apiv')
        call PauseUnit(ca_u[2], true)
        call ShowUnit(ca_u[3], false)
        call UnitRemoveAbility(ca_u[6], 'Aap3')
        call KillUnit(ca_u[4])
        call IssueTargetOrder(ca_hero, "hex", ca_u[5])
        call SetPlayerAbilityAvailable(ally, 'Aap3', false)
    elseif n == 6 then
        call ShowUnit(ca_u[3], true)
        call UnitAddAbility(ca_u[6], 'Aap3')
        call SetPlayerAbilityAvailable(ally, 'Aap3', true)
    elseif n == 7 then
        call CA_Put(0, me, 'okod', 0)
        call CA_Put(1, me, 'ngnv', 0)
        call CA_Put(2, me, 'hfoo', 'Aabr')
        call CA_Put(3, me, 'noga', 0)
        call CA_Put(4, me, 'hfoo', 'ACat')
        call CA_Put(5, me, 'hfoo', 'ACba')
        call CA_Put(6, me, 'hfoo', 'ACav')
        call CA_Put(7, me, 'hfoo', 'ACua')
    elseif n == 8 then
        call CA_Put(0, me, 'hfoo', 'ACvp')
        call CA_Put(1, me, 'hfoo', 'ACah')
        call CA_Put(2, me, 'hfoo', 'Aoar')
        call CA_Put(3, me, 'hfoo', 'ACac')
        call CA_Put(4, me, 'hfoo', 'Aakb')
        call CA_Put(5, me, 'hfoo', 'AOae')
        call CA_Put(6, me, 'hfoo', 'Aasl')
        call CA_Put(7, me, 'hfoo', 'ANre')
    elseif n == 9 then
        call CA_Put(0, me, 'hfoo', 'Aap3')
        call CA_Put(1, ally, 'uabo', 0)
        call CA_Put(2, me, 'nepl', 0)
        call CA_Put(3, me, 'Hpal', 'Aap3')
        call CA_Put(4, me, 'hhou', 'Aap3')
        call CA_Put(5, me, 'hfoo', 'ACav')
        call CA_Put(6, me, 'nmpg', 0)
        call CA_Put(7, me, 'uplg', 0)
    elseif n == 10 then
        loop
            exitwhen i == 8
            call KillUnit(ca_u[i])
            set i = i + 1
        endloop
    elseif n == 11 then
        loop
            exitwhen i == 5
            call CA_Put(i, Player(2), 'nmpg', 0)
            set i = i + 1
        endloop
    elseif n == 13 then
        call CA_Put(0, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nmpg', 0)
        call CA_Put(1, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nepl', 0)
        call CA_Put(2, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', 'Aap3')
        call CA_Put(3, Player(PLAYER_NEUTRAL_PASSIVE), 'nmpg', 0)
        call CA_Put(4, me, 'nmpg', 0)
        call CA_Put(5, me, 'Hpal', 0)
        call CA_Put(7, me, 'hfoo', 'ACav')
        call UnitUseItemTarget(ca_u[5], UnitAddItemById(ca_u[5], 'will'), ca_u[4])
        call SetPlayerState(me, PLAYER_STATE_RESOURCE_GOLD, 500)
        call SetPlayerState(me, PLAYER_STATE_RESOURCE_LUMBER, 500)
        call IssueBuildOrderById(IP_Make(me, 'hpea', ca_x + 230.0, ca_y - 80.0, "builder"), 'hhou', ca_x + 230.0, ca_y - 230.0)
        call TimerStart(CreateTimer(), 1.5, false, function CA_Site)
    elseif n == 15 then
        call SetTimeOfDay(0.0)
        call CA_Put(0, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nmpg', 0)
        call CA_Put(1, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nepl', 0)
    elseif n == 14 then
        call PauseUnit(ca_u[7], true)
        loop
            exitwhen i == 5
            call KillUnit(ca_u[i])
            set i = i + 1
        endloop
    elseif n == 12 then
        call CA_Cast('Hmkg', 'AHtb', "thunderbolt", 0)
        call CA_Cast('Udre', 'AUsl', "sleep", 1)
        call CA_Cast('Hblm', 'AHbn', "banish", 2)
        call CA_Cast('edot', 'Acyc', "cyclone", 3)
        call UnitAddAbility(ca_u[4], 'Apiv')
        call TimerStart(CreateTimer(), 2.0, false, function CA_Victims)
    endif
    call SetCameraPosition(ca_x, ca_y)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ca_x = GetStartLocationX(0)
    set ca_y = GetStartLocationY(0)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_ALLIED)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_ALLIED)
    call SetPlayerTechResearched(Player(1), 'Rupc', 1)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(ca_x, ca_y)
    call IP_Begin(102.0)
endfunction

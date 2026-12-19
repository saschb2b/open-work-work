// SCENE for input-probe.py (#3046, #3047): allied Heroes at the left edge, the places kept free for one's own Heroes,
// and what the buttons and F1 to F7 select. Chat line sN. All players are passive to each other.
//   s1   Player 2's Dark Ranger, Player 1's Death Knight, Player 2's Firelord, Player 1's Lich, then Player 0's
//        Paladin and Archmage; both allies share advanced control
//   s2   SetReservedLocalHeroButtons(0)     s3   (1)     s4   (5)     s5   (3)
//   s6   Player 0 gets a Mountain King and a Blood Mage     s7   ShowUnit(false) on the Death Knight     s8   he dies
//   s9   Player 0's Paladin dies            s10  Player 1's Lich is given to Player 0
//   s20  Player 2 takes its control back. Player 1's Death Knight   s21  Player 0's Paladin and Archmage, Player 2's
//        Dark Ranger   s22  Player 1's Lich   s23  Player 0's Mountain King   s24  Player 0 gets the Death Knight
//   s25  and the Lich   s26  Player 2 shares advanced control again   s27  Player 0's Blood Mage
//   s28  Player 0 gets the Dark Ranger
//   s30  Player 0's Pandaren Brewmaster casts Storm, Earth, and Fire; s31 Storm and Earth die; s32 Fire dies too
//   s40  Player 0's Paladin, Archmage, Mountain King, Blood Mage, Blademaster, Far Seer and Tauren Chieftain
// globals
//     unit array hs_hero
//     real hs_x = 0.0
//     real hs_y = 0.0
// endglobals

function HS_Make takes integer slot, player p, integer id returns nothing
    set hs_hero[slot] = IP_Make(p, id, hs_x - 500.0 + 220.0 * ModuloInteger(slot, 5), hs_y + 200.0 - 220.0 * (slot / 5), UnitId2String(id))
endfunction

function HS_Kill takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) == 'npn1' or GetUnitTypeId(GetEnumUnit()) == 'npn2' then
        if ip_stage == 31 then
            call KillUnit(GetEnumUnit())
        endif
    elseif GetUnitTypeId(GetEnumUnit()) == 'npn3' and ip_stage == 32 then
        call KillUnit(GetEnumUnit())
    endif
endfunction

function HS_Pandas takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(0), null)
    call ForGroup(g, function HS_Kill)
    call DestroyGroup(g)
endfunction

function HS_Where takes nothing returns nothing
    if GetUnitName(GetEnumUnit()) != "" then
        call IP_Row("AT " + UnitId2String(GetUnitTypeId(GetEnumUnit())) + " " + IP_Round(GetUnitX(GetEnumUnit())) + " " + IP_Round(GetUnitY(GetEnumUnit())))
    endif
endfunction

function HS_Share takes integer p, boolean on returns nothing
    call SetPlayerAlliance(Player(p), Player(0), ALLIANCE_SHARED_CONTROL, on)
    call SetPlayerAlliance(Player(p), Player(0), ALLIANCE_SHARED_ADVANCED_CONTROL, on)
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local group g = CreateGroup()
    set ip_keep = true
    if n == 1 then
        call HS_Make(0, Player(2), 'Nbrn')
        call HS_Make(1, Player(1), 'Udea')
        call HS_Make(2, Player(2), 'Nfir')
        call HS_Make(3, Player(1), 'Ulic')
        call HS_Make(4, Player(0), 'Hpal')
        call HS_Make(5, Player(0), 'Hamg')
    elseif n == 2 then
        call SetReservedLocalHeroButtons(0)
    elseif n == 3 then
        call SetReservedLocalHeroButtons(1)
    elseif n == 4 then
        call SetReservedLocalHeroButtons(5)
    elseif n == 5 then
        call SetReservedLocalHeroButtons(3)
    elseif n == 6 then
        call HS_Make(6, Player(0), 'Hmkg')
        call HS_Make(7, Player(0), 'Hblm')
    elseif n == 7 then
        call ShowUnit(hs_hero[1], false)
    elseif n == 8 then
        call KillUnit(hs_hero[1])
    elseif n == 9 then
        call KillUnit(hs_hero[4])
    elseif n == 10 then
        call SetUnitOwner(hs_hero[3], Player(0), true)
        set ip_keep = false
    elseif n == 20 then
        call HS_Share(2, false)
        call HS_Make(0, Player(1), 'Udea')
    elseif n == 21 then
        call HS_Make(1, Player(0), 'Hpal')
        call HS_Make(2, Player(0), 'Hamg')
        call HS_Make(3, Player(2), 'Nbrn')
    elseif n == 22 then
        call HS_Make(4, Player(1), 'Ulic')
    elseif n == 23 then
        call HS_Make(5, Player(0), 'Hmkg')
    elseif n == 24 then
        call SetUnitOwner(hs_hero[0], Player(0), true)
    elseif n == 25 then
        call SetUnitOwner(hs_hero[4], Player(0), true)
    elseif n == 26 then
        call HS_Share(2, true)
    elseif n == 27 then
        call HS_Make(6, Player(0), 'Hblm')
    elseif n == 28 then
        call SetUnitOwner(hs_hero[3], Player(0), true)
        set ip_keep = false
    elseif n == 30 then
        call HS_Make(0, Player(0), 'Hpal')
        call HS_Make(1, Player(0), 'Npbm')
        call SetHeroLevel(hs_hero[1], 6, false)
        call SelectHeroSkill(hs_hero[1], 'ANef')
        call IssueImmediateOrder(hs_hero[1], "elementalfury")
    elseif n == 31 or n == 32 then
        call HS_Pandas()
        if n == 32 then
            set ip_keep = false
        endif
    elseif n == 33 then
        call GroupEnumUnitsOfPlayer(g, Player(0), null)
        call ForGroup(g, function HS_Where)
    elseif n == 40 then
        call HS_Make(0, Player(0), 'Hpal')
        call HS_Make(1, Player(0), 'Hamg')
        call HS_Make(2, Player(0), 'Hmkg')
        call HS_Make(3, Player(0), 'Hblm')
        call HS_Make(4, Player(0), 'Obla')
        call HS_Make(5, Player(0), 'Ofar')
        call HS_Make(6, Player(0), 'Otch')
    endif
    call DestroyGroup(g)
endfunction

function HS_Allow takes integer a, integer b returns nothing
    call SetPlayerAlliance(Player(a), Player(b), ALLIANCE_PASSIVE, true)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set hs_x = GetStartLocationX(0)
    set hs_y = GetStartLocationY(0)
    call HS_Allow(0, 1)
    call HS_Allow(1, 0)
    call HS_Allow(0, 2)
    call HS_Allow(2, 0)
    call HS_Allow(1, 2)
    call HS_Allow(2, 1)
    call HS_Share(1, true)
    call HS_Share(2, true)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(hs_x, hs_y)
    call IP_Begin(86.0)
endfunction

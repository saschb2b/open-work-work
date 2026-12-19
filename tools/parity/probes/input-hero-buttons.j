// SCENE for input-probe.py (#3046, #3047): which Heroes have a button at the left edge, and in which order.
// Chat line sN. Players 0 and 1 are passive to each other, so nobody fights.
//   s1   Player 0 gets ten Heroes in this order: Paladin, Archmage, Mountain King, Blood Mage, Blademaster, Far Seer,
//        Tauren Chieftain, Shadow Hunter, Demon Hunter, Keeper of the Grove
//   s2   the Mountain King is removed            s3   the Blademaster is given to Player 1
//   s4   ShowUnit(false) on the Archmage         s5   ShowUnit(true) on him
//   s6   the Blademaster comes back              s7   the Paladin dies
//   s8   the Far Seer is removed                 s9   the Paladin is revived
//   s11  Player 1's Death Knight and Lich, then Player 0's Paladin and Archmage; Player 1 shares control
//   s12  and advanced control                    s13  Player 0 gets five more Heroes
//   s14  Player 0's Paladin is removed           s15  Player 1 takes the control back
//   s20  Player 0's Paladin, Archmage, Blademaster, Pandaren Brewmaster, Mountain King and a Zeppelin
//   s21  ShowUnit(false) on the Paladin          s22  ShowUnit(true) on him
//   s23  Storm, Earth, and Fire                  s24  the Archmage boards the Zeppelin
//   s25  he is unloaded                          s26  Mirror Image
//   s27  ShowUnit(false) on the Mountain King, who then dies
// globals
//     unit array hb_hero
//     integer array hb_type
//     real hb_x = 0.0
//     real hb_y = 0.0
//     unit hb_zep = null
// endglobals

function HB_Make takes integer slot, player p, integer id returns nothing
    set hb_hero[slot] = IP_Make(p, id, hb_x - 500.0 + 220.0 * ModuloInteger(slot, 5), hb_y + 200.0 - 220.0 * (slot / 5), UnitId2String(id))
endfunction

function HB_Control takes boolean basic, boolean advanced returns nothing
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_SHARED_CONTROL, basic)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_SHARED_ADVANCED_CONTROL, advanced)
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local integer i = 0
    set ip_keep = true
    if n == 1 then
        loop
            exitwhen i == 10
            call HB_Make(i, Player(0), hb_type[i])
            set i = i + 1
        endloop
    elseif n == 2 then
        call RemoveUnit(hb_hero[2])
    elseif n == 3 then
        call SetUnitOwner(hb_hero[4], Player(1), true)
    elseif n == 4 then
        call ShowUnit(hb_hero[1], false)
    elseif n == 5 then
        call ShowUnit(hb_hero[1], true)
    elseif n == 6 then
        call SetUnitOwner(hb_hero[4], Player(0), true)
    elseif n == 7 then
        call KillUnit(hb_hero[0])
    elseif n == 8 then
        call RemoveUnit(hb_hero[5])
    elseif n == 9 then
        call ReviveHero(hb_hero[0], hb_x, hb_y, false)
        set ip_keep = false
    elseif n == 11 then
        call HB_Make(0, Player(1), 'Udea')
        call HB_Make(1, Player(1), 'Ulic')
        call HB_Make(2, Player(0), 'Hpal')
        call HB_Make(3, Player(0), 'Hamg')
        call HB_Control(true, false)
    elseif n == 12 then
        call HB_Control(true, true)
    elseif n == 13 then
        loop
            exitwhen i == 5
            call HB_Make(i + 4, Player(0), hb_type[i + 2])
            set i = i + 1
        endloop
    elseif n == 14 then
        call RemoveUnit(hb_hero[2])
    elseif n == 15 then
        call HB_Control(false, false)
        set ip_keep = false
    elseif n == 20 then
        call HB_Make(0, Player(0), 'Hpal')
        call HB_Make(1, Player(0), 'Hamg')
        call HB_Make(2, Player(0), 'Obla')
        call HB_Make(3, Player(0), 'Npbm')
        call HB_Make(4, Player(0), 'Hmkg')
        call SelectHeroSkill(hb_hero[2], 'AOmi')
        call SetHeroLevel(hb_hero[3], 6, false)
        call SelectHeroSkill(hb_hero[3], 'ANef')
        set hb_zep = IP_Make(Player(0), 'nzep', hb_x - 280.0, hb_y - 50.0, "zep")
    elseif n == 21 then
        call ShowUnit(hb_hero[0], false)
    elseif n == 22 then
        call ShowUnit(hb_hero[0], true)
    elseif n == 23 then
        if IssueImmediateOrder(hb_hero[3], "elementalfury") then
            call IP_Row("elementalfury taken")
        endif
    elseif n == 24 then
        if IssueTargetOrder(hb_hero[1], "smart", hb_zep) then
            call IP_Row("boarding taken")
        endif
    elseif n == 25 then
        call IP_Row("aboard " + I2S(GetUnitCurrentOrder(hb_hero[1])))
        call IssuePointOrder(hb_zep, "unloadall", GetUnitX(hb_zep), GetUnitY(hb_zep))
    elseif n == 26 then
        if IssueImmediateOrder(hb_hero[2], "mirrorimage") then
            call IP_Row("mirrorimage taken")
        endif
    elseif n == 27 then
        call ShowUnit(hb_hero[4], false)
        call KillUnit(hb_hero[4])
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set hb_x = GetStartLocationX(0)
    set hb_y = GetStartLocationY(0)
    set hb_type[0] = 'Hpal'
    set hb_type[1] = 'Hamg'
    set hb_type[2] = 'Hmkg'
    set hb_type[3] = 'Hblm'
    set hb_type[4] = 'Obla'
    set hb_type[5] = 'Ofar'
    set hb_type[6] = 'Otch'
    set hb_type[7] = 'Oshd'
    set hb_type[8] = 'Edem'
    set hb_type[9] = 'Ekee'
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, true)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(hb_x, hb_y)
    call IP_Begin(78.0)
endfunction

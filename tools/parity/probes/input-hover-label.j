// SCENE for input-probe.py (#3011): what the label over the thing under the cursor says, in which colour and where.
// One thing stands at the camera's target in every stage, a chat line sN; the script (input-hover-label.txt) rests the
// cursor on it and takes a picture, once free and once with the Move button armed. A Footman of Player 1 beside it is
// selected, so that Move can be armed.
//   s1  own Footman       s2  own Paladin       s3  own Farm
//   s4  ally's Footman    s5  ally's Paladin    s6  ally's Farm
//   s7  enemy Footman     s8  enemy Paladin     s9  enemy Farm
//   s10 hostile Ogre Warrior                    s11 neutral Goblin Merchant   s12 neutral Villager
//   s13 gold mine         s14 item              s15 gate                      s16 tree
//   s17 Footman of an ally who shares control   s18 Footman of a player neither ally nor enemy
//   s19 enemy Footman, his player renamed "Grubby" and coloured yellow        s20 own Footman, the player renamed
//   s21 Footman of neutral hostile              s22 own gold mine (Haunted)   s23 ally's Footman, renamed, yellow
//   s24 neutral hostile Paladin                 s25 neutral passive Paladin   s26 neutral passive Farm
//   s27 Fountain of Health                      s28 Tavern                    s29 neutral hostile Farm
//   s30 Way Gate                                s31 enemy's Haunted Gold Mine s32 own Arcane Vault
//   s33 ally's Arcane Vault                     s34 Paladin of an ally who shares control
//   s35 Sheep                                   s36 neutral victim's Footman  s37 neutral extra's Footman
//   s38 enemy Footman, a long name              s39 enemy Footman, a name with colour codes
//   s40 invulnerable enemy Footman              s41 own invulnerable Footman  s42 enemy Paladin, a long name
//   s43 Footman of an empty slot                s44 the same, the slot named by the script
//   s45 neutral passive Footman with Avul       s46 the same, made invulnerable by SetUnitInvulnerable
//   s47 neutral passive Farm with Avul          s48 Goblin Merchant without Avul
//   s49 Mercenary Camp                          s50 City Building             s51 Sheep
//   s52 neutral hostile Sheep                   s53 neutral passive Ogre Warrior
//   s54 neutral hostile Goblin Merchant         s55 enemy's Goblin Merchant   s56 own Goblin Merchant
//   s57 Villager, neutral passive named by the script                         s58 Ogre Warrior, neutral hostile named
//   s59 Paladin of an empty slot                s60 neutral passive Goblin Shipyard
//   s61 neutral passive Obelisk (nico), a building without nbmmIcon
//   s62 own Farm made invulnerable; beside it, for a picture with Alt held: an own and an enemy Footman made
//       invulnerable, a Goblin Merchant and a neutral passive Farm with Avul
//   s63 neutral hostile Healing Ward, level 0   s64 neutral victim's Paladin  s65 neutral victim's Goblin Merchant
//   s66 enemy Footman, the player's name ""     s67 Footman of an empty slot that the script names "Player 3"
//   s68 neutral hostile gold mine               s69 neutral extra's gold mine s70 hostile Guard Tower, level 1
// Of input-hover-mines.txt, for the cursor's colour (#3091):
//   s71 own Entangled Gold Mine                 s72 ally's Haunted Gold Mine  s73 own Farm with the mine's ability
//   s74 item, the Footman beside it with his Attack button
// globals
//     real hl_x = 0.0
//     real hl_y = 0.0
//     unit hl_foot = null
//     unit hl_it = null
//     destructable hl_gate = null
// endglobals

function HL_Ally takes integer how returns nothing
    call SetPlayerAllianceStateBJ(Player(1), Player(0), how)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), how)
endfunction

function HL_Make takes player p, integer id returns nothing
    set hl_it = IP_Make(p, id, hl_x, hl_y, "it")
    call UnitRemoveAbility(hl_it, 'Aatk')
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    if hl_gate != null then
        call RemoveDestructable(hl_gate)
        set hl_gate = null
    endif
    call SetPlayerName(Player(0), "Alpha")
    call SetPlayerName(Player(1), "Bravo")
    call SetPlayerColorBJ(Player(1), PLAYER_COLOR_BLUE, true)
    call HL_Ally(bj_ALLIANCE_UNALLIED)
    if (n >= 4 and n <= 6) or n == 23 then
        call HL_Ally(bj_ALLIANCE_ALLIED_VISION)
    elseif n == 33 or n == 72 then
        call HL_Ally(bj_ALLIANCE_ALLIED_VISION)
    elseif n == 17 or n == 34 then
        call HL_Ally(bj_ALLIANCE_ALLIED_ADVUNITS)
    elseif n == 18 then
        call HL_Ally(bj_ALLIANCE_NEUTRAL)
    endif
    if n == 19 or n == 23 then
        call SetPlayerName(Player(1), "Grubby")
        call SetPlayerColorBJ(Player(1), PLAYER_COLOR_YELLOW, true)
    elseif n == 20 then
        call SetPlayerName(Player(0), "Moon")
    elseif n == 38 or n == 42 then
        call SetPlayerName(Player(1), "The Kingdom of Stormwind and all its Allies")
    elseif n == 39 then
        call SetPlayerName(Player(1), "|cff00ffffCyan|r and plain")
    elseif n == 44 then
        call SetPlayerName(Player(2), "Charlie")
    elseif n == 57 then
        call SetPlayerName(Player(PLAYER_NEUTRAL_PASSIVE), "Town")
    elseif n == 58 then
        call SetPlayerName(Player(PLAYER_NEUTRAL_AGGRESSIVE), "Wilds")
    endif
    if n == 1 or n == 20 then
        call HL_Make(Player(0), 'hfoo')
    elseif n == 2 then
        call HL_Make(Player(0), 'Hpal')
    elseif n == 3 then
        call HL_Make(Player(0), 'hhou')
    elseif n == 4 or n == 7 or n == 17 or n == 18 or n == 19 or n == 23 then
        call HL_Make(Player(1), 'hfoo')
    elseif n == 5 or n == 8 then
        call HL_Make(Player(1), 'Hpal')
    elseif n == 6 or n == 9 then
        call HL_Make(Player(1), 'hhou')
    elseif n == 10 then
        call HL_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nogr')
    elseif n == 11 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ngme')
    elseif n == 12 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'nvil')
    elseif n == 13 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol')
    elseif n == 14 or n == 74 then
        call IP_Item('phea', hl_x, hl_y)
    elseif n == 15 then
        set hl_gate = CreateDestructable('LTg1', hl_x, hl_y, 270.0, 1.0, 0)
    elseif n == 16 then
        call IP_Tree(hl_x, hl_y)
    elseif n == 21 then
        call HL_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo')
    elseif n == 22 then
        call HL_Make(Player(0), 'ugol')
    elseif n == 24 then
        call HL_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'Hpal')
    elseif n == 25 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'Hpal')
    elseif n == 26 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'hhou')
    elseif n == 27 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'nfoh')
    elseif n == 28 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ntav')
    elseif n == 29 then
        call HL_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hhou')
    elseif n == 30 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'nwgt')
    elseif n == 31 then
        call HL_Make(Player(1), 'ugol')
    elseif n == 32 then
        call HL_Make(Player(0), 'hvlt')
    elseif n == 33 then
        call HL_Make(Player(1), 'hvlt')
    elseif n == 34 or n == 42 then
        call HL_Make(Player(1), 'Hpal')
    elseif n == 35 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'nshe')
    elseif n == 36 then
        call HL_Make(Player(bj_PLAYER_NEUTRAL_VICTIM), 'hfoo')
    elseif n == 37 then
        call HL_Make(Player(bj_PLAYER_NEUTRAL_EXTRA), 'hfoo')
    elseif n == 38 or n == 39 then
        call HL_Make(Player(1), 'hfoo')
    elseif n == 40 then
        call HL_Make(Player(1), 'hfoo')
        call SetUnitInvulnerable(hl_it, true)
    elseif n == 41 then
        call HL_Make(Player(0), 'hfoo')
        call SetUnitInvulnerable(hl_it, true)
    elseif n == 43 or n == 44 then
        call HL_Make(Player(2), 'hfoo')
    elseif n == 45 or n == 46 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'hfoo')
        if n == 45 then
            call UnitAddAbility(hl_it, 'Avul')
        else
            call SetUnitInvulnerable(hl_it, true)
        endif
    elseif n == 47 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'hhou')
        call UnitAddAbility(hl_it, 'Avul')
    elseif n == 48 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ngme')
        call UnitRemoveAbility(hl_it, 'Avul')
    elseif n == 49 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'nmer')
    elseif n == 50 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ncb0')
    elseif n == 51 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'nshe')
        call PauseUnit(hl_it, true)
    elseif n == 52 then
        call HL_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nshe')
        call PauseUnit(hl_it, true)
    elseif n == 53 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'nogr')
    elseif n == 54 then
        call HL_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngme')
    elseif n == 55 then
        call HL_Make(Player(1), 'ngme')
    elseif n == 56 then
        call HL_Make(Player(0), 'ngme')
    elseif n == 57 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'nvil')
    elseif n == 58 then
        call HL_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nogr')
    elseif n == 59 then
        call HL_Make(Player(2), 'Hpal')
    elseif n == 60 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'nshp')
    elseif n == 61 then
        call HL_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'nico')
    elseif n == 63 then
        call HL_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ohwd')
    elseif n == 64 then
        call HL_Make(Player(bj_PLAYER_NEUTRAL_VICTIM), 'Hpal')
    elseif n == 65 then
        call HL_Make(Player(bj_PLAYER_NEUTRAL_VICTIM), 'ngme')
    elseif n == 66 then
        call SetPlayerName(Player(1), "")
        call HL_Make(Player(1), 'hfoo')
    elseif n == 67 then
        call SetPlayerName(Player(2), "Player 3")
        call HL_Make(Player(2), 'hfoo')
    elseif n == 68 then
        call HL_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngol')
    elseif n == 69 then
        call HL_Make(Player(bj_PLAYER_NEUTRAL_EXTRA), 'ngol')
    elseif n == 70 then
        call HL_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hgtw')
    elseif n == 71 then
        call HL_Make(Player(0), 'egol')
    elseif n == 72 then
        call HL_Make(Player(1), 'ugol')
    elseif n == 73 then
        call HL_Make(Player(0), 'hhou')
        call UnitAddAbility(hl_it, 'Agld')
    elseif n == 62 then
        call HL_Make(Player(0), 'hhou')
        call SetUnitInvulnerable(hl_it, true)
        call SetUnitInvulnerable(IP_Make(Player(0), 'hfoo', hl_x + 250.0, hl_y, "own"), true)
        call SetUnitInvulnerable(IP_Make(Player(1), 'hfoo', hl_x + 400.0, hl_y, "enemy"), true)
        call IP_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ngme', hl_x + 300.0, hl_y + 350.0, "shop")
        call UnitAddAbility(IP_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'hhou', hl_x - 250.0, hl_y + 300.0, "farm"), 'Avul')
    endif
    set hl_foot = IP_Make(Player(0), 'hfoo', hl_x - 450.0, hl_y - 100.0, "foot")
    if n != 74 then
        call UnitRemoveAbility(hl_foot, 'Aatk')
    endif
    call SelectUnit(hl_foot, true)
    call SetCameraPosition(hl_x, hl_y)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set hl_x = GetStartLocationX(0)
    set hl_y = GetStartLocationY(0)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(hl_x, hl_y)
    call IP_Begin(340.0)
endfunction

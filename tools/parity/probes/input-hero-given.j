// SCENE for input-probe.py (#3046): where a Hero that SetUnitOwner gives to Player 0 goes among his buttons.
// Chat line sN. Ten cases of two to four stages. "own" are Player 0's, "his" Player 1's; `shared` is whether Player 1
// shares advanced control with Player 0 (his Heroes have buttons then).
//   s1 to s4    shared: his Lich, Death Knight; own Paladin, Archmage, Mountain King; gives the Death Knight, the Lich
//   s5 to s8    the same, not shared
//   s9 to s12   shared: own three first, then his two; gives the second, then the first
//   s13 to s16  the same, not shared
//   s17 to s20  shared: his three; own two; gives them in the order they were made
//   s21 to s23  shared: own five, his one; gives it; takes one of the own five and gives it back
// globals
//     unit array hg_hero
//     real hg_x = 0.0
//     real hg_y = 0.0
// endglobals

function HG_Make takes integer slot, player p, integer id returns nothing
    set hg_hero[slot] = IP_Make(p, id, hg_x - 500.0 + 220.0 * ModuloInteger(slot, 5), hg_y + 200.0 - 220.0 * (slot / 5), UnitId2String(id))
endfunction

function HG_Share takes boolean on returns nothing
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_SHARED_CONTROL, on)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_SHARED_ADVANCED_CONTROL, on)
endfunction

function HG_Give takes integer slot returns nothing
    call SetUnitOwner(hg_hero[slot], Player(0), true)
endfunction

function HG_Own takes integer first returns nothing
    call HG_Make(first, Player(0), 'Hpal')
    call HG_Make(first + 1, Player(0), 'Hamg')
    call HG_Make(first + 2, Player(0), 'Hmkg')
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    set ip_keep = not (n == 4 or n == 8 or n == 12 or n == 16 or n == 20)
    if n == 1 or n == 5 then
        call HG_Share(n == 1)
        call HG_Make(0, Player(1), 'Ulic')
        call HG_Make(1, Player(1), 'Udea')
    elseif n == 2 or n == 6 then
        call HG_Own(2)
    elseif n == 3 or n == 7 then
        call HG_Give(1)
    elseif n == 4 or n == 8 then
        call HG_Give(0)
    elseif n == 9 or n == 13 then
        call HG_Share(n == 9)
        call HG_Own(2)
    elseif n == 10 or n == 14 then
        call HG_Make(0, Player(1), 'Ulic')
        call HG_Make(1, Player(1), 'Udea')
    elseif n == 11 or n == 15 then
        call HG_Give(1)
    elseif n == 12 or n == 16 then
        call HG_Give(0)
    elseif n == 17 then
        call HG_Share(true)
        call HG_Make(0, Player(1), 'Ulic')
        call HG_Make(1, Player(1), 'Udea')
        call HG_Make(2, Player(1), 'Nbrn')
        call HG_Make(3, Player(0), 'Hpal')
        call HG_Make(4, Player(0), 'Hamg')
    elseif n == 18 then
        call HG_Give(0)
    elseif n == 19 then
        call HG_Give(1)
    elseif n == 20 then
        call HG_Give(2)
    elseif n == 21 then
        call HG_Own(0)
        call HG_Make(3, Player(0), 'Hblm')
        call HG_Make(4, Player(0), 'Obla')
        call HG_Make(5, Player(1), 'Ulic')
    elseif n == 22 then
        call HG_Give(5)
    elseif n == 23 then
        call SetUnitOwner(hg_hero[1], Player(1), true)
    elseif n == 24 then
        call HG_Give(1)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set hg_x = GetStartLocationX(0)
    set hg_y = GetStartLocationY(0)
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, true)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(hg_x, hg_y)
    call IP_Begin(60.0)
endfunction

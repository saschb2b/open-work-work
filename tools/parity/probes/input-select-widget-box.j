// SCENE for input-probe.py (#3068): which one a box takes when it holds only items and destructables, and how a long
// description is laid out. Read the panel's name in the pictures: Claws of Attack (ratf), Healing Wards (whwd), Wand
// of Illusion (will) and Ring of Protection (rde2) stand in a row from the left, 150 apart.
//   s1  the items are made left to right        s2  right to left       s3  in the order 3, 1, 4, 2
//   s4  a barrel left of the items, made first  s5  a barrel right of the items, made last
//   s6  four items with long descriptions: dtsb, dthb, shdt, dkfw
// globals
//     destructable sb_barrel = null
//     destructable sb_crate = null
// endglobals

function Sb_Item takes integer n returns nothing
    local real x = GetStartLocationX(0) - 225.0 + (n - 1) * 150.0
    local real y = GetStartLocationY(0) - 100.0
    if ip_stage == 6 then
        if n == 1 then
            call IP_Item('dtsb', x, y)
        elseif n == 2 then
            call IP_Item('dthb', x, y)
        elseif n == 3 then
            call IP_Item('shdt', x, y)
        else
            call IP_Item('dkfw', x, y)
        endif
    elseif n == 1 then
        call IP_Item('ratf', x, y)
    elseif n == 2 then
        call IP_Item('whwd', x, y)
    elseif n == 3 then
        call IP_Item('will', x, y)
    else
        call IP_Item('rde2', x, y)
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    if sb_barrel != null then
        call RemoveDestructable(sb_barrel)
        call RemoveDestructable(sb_crate)
        set sb_barrel = null
    endif
    call SetCameraPosition(x, y)
    call ClearTextMessages()
    if ip_stage == 1 or ip_stage == 6 then
        call Sb_Item(1)
        call Sb_Item(2)
        call Sb_Item(3)
        call Sb_Item(4)
    elseif ip_stage == 2 then
        call Sb_Item(4)
        call Sb_Item(3)
        call Sb_Item(2)
        call Sb_Item(1)
    elseif ip_stage == 3 then
        call Sb_Item(3)
        call Sb_Item(1)
        call Sb_Item(4)
        call Sb_Item(2)
    elseif ip_stage == 4 then
        set sb_barrel = CreateDestructable('LTbr', x - 225.0, y - 100.0, 270.0, 1.2, 0)
        set sb_crate = CreateDestructable('LTcr', x - 75.0, y - 100.0, 270.0, 1.0, 0)
        call Sb_Item(3)
        call Sb_Item(4)
    elseif ip_stage == 5 then
        call Sb_Item(1)
        call Sb_Item(2)
        set sb_barrel = CreateDestructable('LTbr', x + 75.0, y - 100.0, 270.0, 1.2, 0)
        set sb_crate = CreateDestructable('LTcr', x + 225.0, y - 100.0, 270.0, 1.0, 0)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call IP_Begin(900.0)
endfunction

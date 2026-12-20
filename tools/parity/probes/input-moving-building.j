// SCENE for input-probe.py (#3245): what the player can do with a unit type marked as a building (ubdg=1) that has a
// speed. The map, with M for the folder of War3.mpq and War3x.mpq and B standing for "-obj":
//   maptool -objects ss-plain.w3x -data M/War3.mpq -data M/War3x.mpq
//     -new ebal -new hfoo -new hfoo -new hgtw -new hbar -new hbar
//     e000, a custom map's walking graveyard: B e000.ubdg=1 B e000.umvs=100 B e000.umvt=hover B e000.umvr=0.1 B e000.ucol=24
//       B e000.uaen=0 B e000.uabi=ACrd B e000.utar=structure
//     h000, a Footman marked as a building: B h000.ubdg=1      h001, the same without speed: B h001.ubdg=1 B h001.umvs=0
//     h002, a Guard Tower with speed: B h002.umvs=100 B h002.umvr=0.3
//     h003, a Barracks with speed and no footprint: B h003.umvs=100 B h003.umvr=0.5 B h003.umvt=hover B h003.upat=
//     h004, a Barracks with speed and its footprint: B h004.umvs=100 B h004.umvr=0.5 B h004.umvt=foot
//     -save moving-building.w3x
//   s1 - s8    one type each, selected: e000, h000 - h004, the stock Guard Tower and Footman, for their cards
//   s11 - s14  e000, h000, h002, h003 alone in the middle: the script clicks it, right-clicks the ground, then uses the
//              Move, Patrol and Attack keys with a click, Stop and Hold Position
//   s21        e000 and a Guard Tower on the left, e000 and two Footmen on the right, for boxes, Shift and group keys
// input-moving-building-ground.txt plays the stages on what a walking building leaves on the ground:
//   s31 - s34  h002 walks 300 east, is put 300 north with SetUnitPosition, another one walks and is killed
//   s35 - s37  an enemy h002 and Guard Tower beside a Footman, the Footman removed (fog), then h002 walks 400 east
// globals
//     unit mb_tower = null
//     unit mb_eye = null
//     integer array mb_id
//     real mb_x = 0.0
//     real mb_y = 0.0
// endglobals

function MB_One takes integer id, string name, real x, real y returns unit
    local unit u = IP_Make(Player(0), id, mb_x + x, mb_y + y, name)
    call IP_Watch(u)
    return u
endfunction

function Scene_Stage takes nothing returns nothing
    call SetCameraPosition(mb_x, mb_y)
    // The stages after s31, s33, s35 and s36 go on with the units of the one before.
    set ip_keep = ip_stage == 31 or ip_stage == 33 or ip_stage == 35 or ip_stage == 36
    if ip_stage <= 8 then
        call SelectUnit(MB_One(mb_id[ip_stage], "t" + I2S(ip_stage), 0.0, 0.0), true)
    elseif ip_stage <= 14 then
        call MB_One(mb_id[ip_stage], "walker", 0.0, 0.0)
    elseif ip_stage == 31 or ip_stage == 33 then
        set mb_tower = MB_One('h002', "tower", -256.0, 0.0)
        call IssuePointOrder(mb_tower, "move", mb_x + 64.0, mb_y)
    elseif ip_stage == 32 then
        call SetUnitPosition(mb_tower, mb_x - 256.0, mb_y + 256.0)
    elseif ip_stage == 34 then
        call KillUnit(mb_tower)
    elseif ip_stage == 35 then
        call FogEnable(true)
        set mb_tower = IP_Make(Player(1), 'h002', mb_x - 256.0, mb_y, "tower")
        call IP_Make(Player(1), 'hgtw', mb_x, mb_y + 256.0, "stock")
        set mb_eye = MB_One('hfoo', "eye", 0.0, -256.0)
    elseif ip_stage == 36 then
        call RemoveUnit(mb_eye)
    elseif ip_stage == 37 then
        call IssuePointOrder(mb_tower, "move", mb_x + 320.0, mb_y)
    elseif ip_stage == 21 then
        call MB_One('e000', "grave1", -256.0, 128.0)
        call MB_One('hgtw', "tower", -256.0, -192.0)
        call MB_One('e000', "grave2", 256.0, 192.0)
        call MB_One('hfoo', "foot1", 256.0, 0.0)
        call MB_One('hfoo', "foot2", 384.0, 0.0)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set mb_x = GetStartLocationX(0)
    set mb_y = GetStartLocationY(0)
    set mb_id[1] = 'e000'
    set mb_id[2] = 'h000'
    set mb_id[3] = 'h001'
    set mb_id[4] = 'h002'
    set mb_id[5] = 'h003'
    set mb_id[6] = 'h004'
    set mb_id[7] = 'hgtw'
    set mb_id[8] = 'hfoo'
    set mb_id[11] = 'e000'
    set mb_id[12] = 'h000'
    set mb_id[13] = 'h002'
    set mb_id[14] = 'h003'
    call SetCameraPosition(mb_x, mb_y)
    call IP_Begin(150.0)
endfunction

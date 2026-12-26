// SCENE for input-probe.py (#3249): what a player sees of an enemy's buildings that change while the fog lies on them.
// The map is a flat one whose Player 0 starts in the middle, with h000, a Guard Tower that has a speed:
//   maptool -objects plain.w3x -data M/War3.mpq -data M/War3x.mpq -new hgtw -obj h000.umvs=100 -obj h000.umvr=0.3 -save last-seen.w3x
//   s1  Player 1's buildings in sight: h000 on the left, a Farm and a Barracks above, a Guard Tower below, a Farm on the right
//   s2  the sight goes
//   s3  in the fog: h000 walks 640 east, the Farm above is killed, the Barracks removed, the Guard Tower put 512 east
//       with SetUnitPosition, the right Farm given to Player 2
//   s4  sight where h000 stands now, and nowhere else
//   s5  that sight goes
//   s6  sight at the places of both Farms, the Barracks and the Guard Tower
//   s7  that sight goes, h000 walks back
//   s8  sight where h000 stood before
// globals
//     unit bl_walker = null
//     unit bl_killed = null
//     unit bl_removed = null
//     unit bl_put = null
//     unit bl_given = null
//     fogmodifier array bl_sight
//     integer bl_sights = 0
//     real bl_x = 0.0
//     real bl_y = 0.0
// endglobals

function BL_See takes real x, real y, real radius returns nothing
    set bl_sight[bl_sights] = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, bl_x + x, bl_y + y, radius, true, false)
    call FogModifierStart(bl_sight[bl_sights])
    set bl_sights = bl_sights + 1
endfunction

function BL_Blind takes nothing returns nothing
    loop
        exitwhen bl_sights == 0
        set bl_sights = bl_sights - 1
        call DestroyFogModifier(bl_sight[bl_sights])
    endloop
endfunction

function BL_Make takes integer id, real x, real y, string name returns unit
    return IP_Make(Player(1), id, bl_x + x, bl_y + y, name)
endfunction

function Scene_Stage takes nothing returns nothing
    call SetCameraPosition(bl_x, bl_y)
    set ip_keep = true
    call BL_Blind()
    if ip_stage == 1 then
        call FogEnable(true)
        call BL_See(0.0, 0.0, 1500.0)
        set bl_walker = BL_Make('h000', -512.0, 0.0, "walker")
        set bl_killed = BL_Make('hhou', -256.0, 320.0, "killed")
        set bl_removed = BL_Make('hbar', 192.0, 384.0, "removed")
        set bl_put = BL_Make('hgtw', -384.0, -256.0, "put")
        set bl_given = BL_Make('hhou', 576.0, 64.0, "given")
    elseif ip_stage == 3 then
        call IssuePointOrder(bl_walker, "move", bl_x + 128.0, bl_y)
        call KillUnit(bl_killed)
        call RemoveUnit(bl_removed)
        call SetUnitPosition(bl_put, bl_x + 128.0, bl_y - 256.0)
        call SetUnitOwner(bl_given, Player(2), true)
    elseif ip_stage == 4 then
        call BL_See(128.0, 0.0, 224.0)
    elseif ip_stage == 6 then
        call BL_See(-256.0, 320.0, 224.0)
        call BL_See(192.0, 384.0, 224.0)
        call BL_See(-384.0, -256.0, 224.0)
        call BL_See(576.0, 64.0, 224.0)
    elseif ip_stage == 7 then
        call IssuePointOrder(bl_walker, "move", bl_x - 512.0, bl_y)
    elseif ip_stage == 8 then
        call BL_See(128.0, 0.0, 224.0)
    endif
    call IP_Row("walker " + IP_Round(GetUnitX(bl_walker) - bl_x) + " " + IP_Round(GetUnitY(bl_walker) - bl_y))
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set bl_x = GetStartLocationX(0)
    set bl_y = GetStartLocationY(0)
    call SetTimeOfDay(12.0)
    call SetTimeOfDayScale(0.0)
    call SetCameraPosition(bl_x, bl_y)
    call IP_Begin(60.0)
endfunction
